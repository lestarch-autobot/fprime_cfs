"""cfs_syslog_integration_test.py:

Integration tests for CfsSysLog against a cFS build hosting an F Prime application that
includes the CfsCore subtopology (the fprime_cfs_reference deployment).

A failed FW_ASSERT cannot be commanded from the ground, so the test starts cFS under gdb
and calls Fw::SwAssert on an F Prime task of the running application. It then dumps the ES
system log with the ES WRITE_SYSLOG command, sent through CI_LAB, and reads the dump file.
The assertion becomes a FATAL event, and the FPrimeCfs.CfsFatalHandler of CfsCore stops the
F Prime application only: the log is dumped after ES reports the end of that exit, so the
dump also shows that cFS and ES keep running. The tests need a deployment whose CfsCore
uses FPrimeCfs.CfsFatalHandler (the default of CfsCoreConfig).

gdb interrupts the asserting task while it waits on its queue, a point no FW_ASSERT of
flight code can be at. When ES deletes the application that task leaves the wait and gives
the queue mutex, which ES has already deleted: Os::Mutex asserts (TEARDOWN_ASSERT). That
second assertion is a product of the injection, not of the FATAL path; it is absent after a
commanded FATAL (test/int/test_fatal_handler.py of the reference). The tests allow exactly
that assertion, after the exit request, with one FATAL trace and one returned-exit line of
the handler, and nothing else.

Run with:

    CFS_EXE_DIR=<cFS install>/exe/cpu1 pytest cfs_syslog_integration_test.py

Environment:
    CFS_EXE_DIR  directory holding the cFS executable; without it the tests are skipped, or fail when CI is set
    CFS_EXE      executable name, default core-cpu1
    CFS_RAM_DIR  host directory of the cFS /ram volume, default /dev/shm/osal:RAM
    CFS_CMD_PORT CI_LAB UDP command port, default 1234
"""

import os
import re
import shutil
import socket
import struct
import subprocess
import time
from pathlib import Path

import pytest

ASSERT_FILE = "CfsSysLogIntTest"
# cFS keeps the system log across restarts of the executable on one host, so each run
# asserts with its own line number to tell its entry from those of earlier runs
ASSERT_LINE = 100000 + (int(time.time()) % 900000)
ASSERT_TEXT = f'Assert: "{ASSERT_FILE}:{ASSERT_LINE}"'
ASSERT_TASK = "CfsCore.cmdDisp"
APP = "FPRIME_APP"
# Lines FPrimeCfs.CfsFatalHandler writes to the system log; the first names the FATAL event
FATAL_TRACE = r"CfsFatalHandler: FATAL 0x[0-9a-f]+ handled; requesting ES exit"
FATAL_RETURNED = r"CfsFatalHandler: FATAL 0x[0-9a-f]+: CFE_ES_ExitApp returned"
# Console line of the one assertion the injection itself may cause during the exit (module docstring)
TEARDOWN_ASSERT = r'Assert: "[^"]*Os/Mutex\.hpp:\d+"'
# ES messages of an application that ends through CFE_ES_ExitApp
EXIT_REQUESTED = f"CFE_ES_ExitApp: Application {APP} called CFE_ES_ExitApp"
EXIT_COMPLETED = f"Exit Application {APP} Completed."
# Console lines of a cFS process that ended or restarted
PROCESS_ENDED = (r"\[Inferior 1 \(process \d+\) exited", "Program terminated with signal", "CFE_PSP: Exiting cFE")

CFE_ES_CMD_MID = 0x1806
CFE_ES_WRITE_SYSLOG_CC = 11
CFE_MISSION_MAX_PATH_LEN = 64
DUMP_NAME = "cfs_syslog_int.log"
# cFE prefixes each system log entry with a time stamp of this form
ENTRY_TIME = r"\d{4}-\d{3}-\d{2}:\d{2}:\d{2}\.\d{5} "

STARTUP_TIMEOUT_S = 60
STEP_TIMEOUT_S = 15


def es_command(function_code, payload):
    """Build a cFS command packet for ES: CCSDS primary header, function code, checksum"""
    length = 8 + len(payload)
    packet = bytearray(struct.pack(">HHHBB", CFE_ES_CMD_MID, 0xC000, length - 7, function_code, 0) + payload)
    checksum = 0xFF
    for byte in packet:
        checksum ^= byte
    packet[7] = checksum
    return bytes(packet)


class CfsUnderGdb:
    """cFS started as a child of gdb in non-stop mode, with the console captured to a file"""

    def __init__(self, exe_dir, exe, console_path):
        self.console_path = console_path
        self.console = open(console_path, "w")
        self.process = subprocess.Popen(
            ["gdb", "-q", "-nx", "--args", f"./{exe}"],
            cwd=exe_dir,
            stdin=subprocess.PIPE,
            stdout=self.console,
            stderr=subprocess.STDOUT,
            text=True,
        )
        for command in ("set pagination off", "set confirm off", "set non-stop on", "set breakpoint pending off"):
            self.gdb(command)
        self.gdb("run &")

    def gdb(self, command):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()

    def text(self):
        self.console.flush()
        return Path(self.console_path).read_text(errors="replace")

    def wait_for(self, pattern, timeout, start=0):
        """Wait for a regular expression in the console text after offset start; return the match"""
        deadline = time.time() + timeout
        while time.time() < deadline:
            match = re.search(pattern, self.text()[start:])
            if match:
                return match
            time.sleep(0.2)
        raise AssertionError(f"'{pattern}' not seen within {timeout} s; console:\n{self.text()[-3000:]}")

    def stop(self):
        try:
            self.gdb("kill")
            self.gdb("quit")
            self.process.wait(timeout=STEP_TIMEOUT_S)
        except (BrokenPipeError, subprocess.TimeoutExpired):
            self.process.kill()
        self.console.close()


@pytest.fixture(scope="module")
def assertion_run(tmp_path_factory):
    """Raise one assertion on an F Prime task, dump the system log; yield what was observed"""
    exe_dir = os.environ.get("CFS_EXE_DIR")
    # In CI a missing prerequisite is a failure, not a skip
    missing = pytest.fail if os.environ.get("CI") else pytest.skip
    if not exe_dir:
        missing("CFS_EXE_DIR is not set")
    if shutil.which("gdb") is None:
        missing("gdb is not installed")
    exe = os.environ.get("CFS_EXE", "core-cpu1")
    ram_dir = Path(os.environ.get("CFS_RAM_DIR", "/dev/shm/osal:RAM"))
    port = int(os.environ.get("CFS_CMD_PORT", "1234"))
    dump = ram_dir / DUMP_NAME
    if dump.exists():
        dump.unlink()

    cfs = CfsUnderGdb(exe_dir, exe, tmp_path_factory.mktemp("cfs") / "console.log")
    try:
        cfs.wait_for("CFE_ES_Main entering OPERATIONAL state", STARTUP_TIMEOUT_S)
        cfs.wait_for("CI_LAB listening on UDP port", STARTUP_TIMEOUT_S)

        # Which hook is registered, and which one it forwards to
        start = len(cfs.text())
        cfs.gdb("info symbol (long)'Fw::AssertHook::s_assertHook'")
        registered = cfs.wait_for(r"(\S+) in section \S+ of \S+", STEP_TIMEOUT_S, start=start).group(1)
        start = len(cfs.text())
        cfs.gdb("info symbol (long)'FPrimeCfs::CfsSysLogAssertHook::s_hook'.m_earlier")
        earlier = cfs.wait_for(r"(\S*fatalAdapter\S*|No symbol matches \S+)", STEP_TIMEOUT_S, start=start).group(1)

        cfs.gdb(f"thread find {ASSERT_TASK}")
        thread = cfs.wait_for(rf"Thread (\d+) has target name '{re.escape(ASSERT_TASK)}'", STEP_TIMEOUT_S).group(1)
        cfs.gdb(f"thread {thread}")
        cfs.gdb("interrupt")
        cfs.wait_for(rf'Thread {thread} "[^"]*" stopped', STEP_TIMEOUT_S)
        before = len(cfs.text())
        cfs.gdb(f"call (void)'Fw::SwAssert(char const*, unsigned long)'(\"{ASSERT_FILE}\", {ASSERT_LINE})")
        cfs.wait_for(ENTRY_TIME + re.escape(ASSERT_TEXT), STEP_TIMEOUT_S, start=before)
        # The FATAL handler requests the exit after one second; ES deletes the application at
        # its next scan, one second later at most
        exited = True
        try:
            cfs.wait_for(re.escape(EXIT_COMPLETED), STEP_TIMEOUT_S, start=before)
        except AssertionError:
            # Checked by test_assert_stops_only_application; the dump is still taken
            exited = False

        name = f"/ram/{DUMP_NAME}".encode().ljust(CFE_MISSION_MAX_PATH_LEN, b"\0")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.sendto(es_command(CFE_ES_WRITE_SYSLOG_CC, name), ("127.0.0.1", port))
        deadline = time.time() + STEP_TIMEOUT_S
        while not dump.exists() and time.time() < deadline:
            time.sleep(0.2)
        time.sleep(1)
        assert dump.exists(), f"ES did not write {dump}; console:\n{cfs.text()[-3000:]}"
        yield {
            "registered": registered,
            "earlier": earlier,
            "exited": exited,
            "console": cfs.text()[before:],
            "dump": dump.read_bytes().decode(errors="replace"),
        }
    finally:
        cfs.stop()
        if dump.exists():
            dump.unlink()


def test_assert_text_in_system_log_dump(assertion_run):
    """REQ-CFSSYSLOG-016: the assertion's text is one entry of the ES system log dump"""
    entries = re.findall(ENTRY_TIME + re.escape(ASSERT_TEXT), assertion_run["dump"])
    assert len(entries) == 1, f"Expected one entry '{ASSERT_TEXT}' in the dump:\n{assertion_run['dump']}"


def test_hook_registered_after_assert_fatal_adapter(assertion_run):
    """REQ-CFSSYSLOG-017: the hook is the registered one and forwards to Svc::AssertFatalAdapter"""
    assert "CfsSysLogAssertHook::s_hook" in assertion_run["registered"]
    assert "fatalAdapter" in assertion_run["earlier"]
    # The adapter still handled the assertion: its Fw::Logger line reached the console
    assert re.search(r"^" + re.escape(ASSERT_TEXT) + r"\s*$", assertion_run["console"], re.MULTILINE)


def test_logger_output_not_in_system_log(assertion_run):
    """Fw::Logger output stays on the console: the adapter's line adds no system log entry"""
    assert assertion_run["dump"].count(ASSERT_TEXT) == 1
    # The only FATAL text of the system log is what FPrimeCfs.CfsFatalHandler writes: no other
    # text of the FATAL adds an entry
    fatal_lines = [line for line in assertion_run["dump"].splitlines() if "FATAL" in line]
    for line in fatal_lines:
        assert re.fullmatch(ENTRY_TIME + f"({FATAL_TRACE}|{FATAL_RETURNED})", line), f"Unexpected system log entry: {line}"


def test_assert_stops_only_application(assertion_run):
    """The assertion ends as a FATAL that stops the F Prime application and leaves cFS running

    Path: CfsSysLog hook -> Svc::AssertFatalAdapter -> FATAL event -> FPrimeCfs::CfsFatalHandler
    -> CFE_ES_ExitApp.
    """
    console = assertion_run["console"]
    dump = assertion_run["dump"]
    assert assertion_run["exited"], f"ES did not complete the exit of {APP}; console:\n{console[-3000:]}"
    # In the system log the assertion text comes first, then the trace of the FATAL handler,
    # then the exit request ES records
    text = re.search(ENTRY_TIME + re.escape(ASSERT_TEXT), dump)
    assert text, f"Expected the assertion in:\n{dump}"
    after = dump[text.end() :]
    request = re.search(ENTRY_TIME + re.escape(EXIT_REQUESTED), after)
    assert request, f"Expected the exit request after the assertion in:\n{dump}"
    # Exactly one FATAL is handled between the assertion and the exit request, and no exit returned
    traces = re.findall(FATAL_TRACE, after[: request.start()])
    assert len(traces) == 1, f"Expected one FATAL trace between the assertion and the exit request in:\n{dump}"
    assert not re.search(FATAL_RETURNED, after[: request.start()])
    # After the exit request: nothing from the handler, or the one assertion the injection
    # causes (module docstring), whose FATAL the handler traces once and whose exit returns once
    late = after[request.end() :]
    late_traces = re.findall(FATAL_TRACE, late)
    late_returns = re.findall(FATAL_RETURNED, late)
    teardown_asserts = re.findall(TEARDOWN_ASSERT, console)
    assert len(teardown_asserts) <= 1, f"More than one assertion during the exit:\n{console[-3000:]}"
    assert len(late_traces) == len(teardown_asserts), f"Unexpected FATAL trace after the exit request in:\n{dump}"
    assert len(late_returns) == len(teardown_asserts), f"Unexpected returned exit after the exit request in:\n{dump}"
    # No assertion other than the injected one and that one
    others = [a for a in re.findall(r'^Assert: .*$', console, re.MULTILINE) if ASSERT_TEXT not in a and not re.match(TEARDOWN_ASSERT, a)]
    assert not others, f"Unexpected assertion: {others}"
    # ES wrote the dump after the exit completed, so ES still runs commands; the process did
    # not end or restart
    for pattern in PROCESS_ENDED:
        assert not re.search(pattern, console), f"cFS ended: '{pattern}' in the console:\n{console[-3000:]}"
    assert "CFE_ES_Main" not in console
