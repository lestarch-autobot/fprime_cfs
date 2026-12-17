# F Prime Os Services on the cFS OSAL

## 1. Introduction

This module provides F Prime `Os` interface implementations backed by the cFS
Operating System Abstraction Layer (OSAL). With them selected, F Prime files,
directories and file system calls resolve through the OSAL virtual file
systems (for example `/cf` and `/ram`), and F Prime mutexes, condition
variables and counting semaphores are OSAL objects that OSAL creates, names
and tracks. Raw time comes from the OSAL monotonic clock, console output goes
through the OSAL console. Each implementation is registered and selected at
compile time in the same way as the existing cFE ES task implementation
(section 4.1).

Exclusions:

| Item | Reason |
|---|---|
| `Os::Queue` on `OS_Queue*` | `OS_QueuePut` has no message priority and never blocks; OSAL reports no message count or high-water mark. The F Prime queue contract needs all four. F Prime queues keep the generic priority queue, whose mutex and condition variable are OSAL objects under this module. |
| `Os::Cpu` | OSAL has no CPU usage call. |
| `Os::Memory` | `OS_HeapGetInfo` supplies free bytes only (and is not implemented on the POSIX OSAL); `Os::Memory::getUsage` must return used and total bytes. An OSAL-backed implementation could only ever return `ERROR`. |
| Calls on a closed file or directory; `pend` with a different mutex | Handled by the F Prime common `Os` layer before the implementation is called. |

Idiosyncrasies (behavior that differs from other F Prime `Os` implementations):

| Item | Behavior | Reason |
|---|---|---|
| `Os::File::open` with `OPEN_SYNC_WRITE` | Returns `NOT_SUPPORTED`; no file is opened or created (REQ-OSCFS-059). | OSAL has no synchronous-write flag. |
| `Os::File::flush` | Returns `OP_OK` without forcing data to the device (REQ-OSCFS-005). | OSAL has no file sync call. |
| Failed path call whose cause OSAL does not report | The implementation probes the path with `OS_stat`. A probe result that matches a probe row of Tables 1 to 3 selects that status; otherwise the generic error is returned. | The POSIX OSAL returns plain `OS_ERROR` for most path failures. |
| `Os::FileSystem` working-directory calls | Return `NOT_SUPPORTED` (REQ-OSCFS-011). | OSAL has no working directory. |
| `pend` when the caller does not hold the mutex | Not reported as `ERROR_MUTEX_NOT_HELD`; the failed OSAL release is reported under REQ-OSCFS-048. | OSAL does not expose mutex ownership. |
| `pend` and the OSAL condition variable's own lock | An OSAL condition variable waits on a lock private to it, not on the caller's mutex. `pend` bridges the two (section 4.4). A `pend` that returns `ERROR_OTHER` may return without holding the caller's mutex. | `OS_CondVarWait` takes no mutex argument. |
| Copies of an open `Os::File` | Share one OSAL file handle and one position; closing one copy closes the handle for all, and the others then report `NOT_OPENED`. | OSAL cannot duplicate a file handle. |
| `Os::File` read and write sizes | One call transfers at most `0x7FFFFFFF` bytes; larger sizes return `BAD_SIZE`. | OSAL returns the byte count in an `int32`. |
| `removeDirectory` on a directory that is not empty | Returns `OTHER_ERROR`, not `NOT_EMPTY`. | The POSIX OSAL returns plain `OS_ERROR`, and `OS_stat` cannot tell whether a directory is empty. |
| `Os::File::open` failures other than a missing file | Return `OTHER_ERROR`, never `NO_PERMISSION` or `NO_SPACE`. | The POSIX OSAL returns plain `OS_ERROR` and the probe cannot tell them apart. |
| `Os::RawTime` | Monotonic time since an arbitrary epoch, stored as U32 seconds and U32 nanoseconds; the `RawTimeSource` argument is ignored. `now` returns `OP_OVERFLOW` beyond U32 seconds (REQ-OSCFS-055). | OSAL has one monotonic clock. |
| `Os::Console` output | Written through `OS_printf`: asynchronous, dropped when the OSAL console buffer is full, and absent when OSAL printf is disabled. Long messages are split into pieces of `OS_BUFFER_SIZE - 1` characters, which other tasks' output may interleave. | `OS_printf` behavior. |
| Mutex, condition variable or counting semaphore constructed before OSAL initialization | Not supported; construction asserts under REQ-OSCFS-021, 027 and 050. A cFS application loaded by cFE ES is constructed after OSAL initialization. An application linked statically into the cFE core (`STATIC_APPLIST`) constructs its global objects before `OS_API_Init` and is therefore not supported. The same holds for a unit-test executable, which must initialize OSAL before any such object is constructed. Provisional, pending testing. | The OSAL object is created in the constructor. |
| OSAL object limits | The deployment's OSAL configuration must allow the objects of Table 5; a shortfall asserts under REQ-OSCFS-021, 027 and 050. | OSAL object tables are fixed size. |

"F Prime contract" below means the behavior documented in the named `Os`
header at the F Prime revision of section 3.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-OSCFS-001 | `Os::File::open` shall open or create the file at an OSAL virtual path through OSAL. | Unit Test |
| REQ-OSCFS-002 | `Os::File::open` shall produce the Table 4 outcome for each mode, overwrite type and prior file state. | Unit Test |
| REQ-OSCFS-003 | `Os::File` read, write, seek, position and size shall meet the `Os/File.hpp` F Prime contract on an OSAL file. | Unit Test |
| REQ-OSCFS-004 | `Os::File::preallocate` shall reserve the requested range through OSAL. | Unit Test |
| REQ-OSCFS-005 | `Os::File::flush` shall return `OP_OK`. | Unit Test |
| REQ-OSCFS-006 | `Os::File::close` shall release the OSAL file handle. | Unit Test |
| REQ-OSCFS-007 | Each failed OSAL file call shall return the `Os::File::Status` listed in Table 1. | Unit Test |
| REQ-OSCFS-008 | `Os::FileSystem::removeFile` shall remove the file through OSAL. | Unit Test |
| REQ-OSCFS-009 | `Os::FileSystem::getFreeSpace` shall report total and free bytes of the OSAL volume holding the path. | Unit Test |
| REQ-OSCFS-010 | `Os::FileSystem::getPathType` shall report file, directory or not existing through OSAL. | Unit Test |
| REQ-OSCFS-011 | `Os::FileSystem` working-directory calls shall return `NOT_SUPPORTED`. | Unit Test |
| REQ-OSCFS-012 | Each failed OSAL file system call shall return the `Os::FileSystem::Status` listed in Table 2. | Unit Test |
| REQ-OSCFS-013 | `Os::Directory::open` shall open the directory through OSAL, creating it when the mode requests. | Unit Test |
| REQ-OSCFS-014 | `Os::Directory::read` shall return the next entry name, excluding `.` and `..`. | Unit Test |
| REQ-OSCFS-015 | `Os::Directory::rewind` shall restart reading at the first entry. | Unit Test |
| REQ-OSCFS-016 | `Os::Directory::close` shall release the OSAL directory handle. | Unit Test |
| REQ-OSCFS-017 | Each failed OSAL directory call shall return the `Os::Directory::Status` listed in Table 3. | Unit Test |
| REQ-OSCFS-019 | Each `Os::Mutex` shall own one OSAL mutex with a name unique among OSAL mutexes. | Unit Test |
| REQ-OSCFS-020 | `Os::Mutex::take` and `release` shall lock and unlock the OSAL mutex. | Unit Test |
| REQ-OSCFS-021 | `Os::Mutex` shall assert when OSAL cannot create the mutex. | Unit Test |
| REQ-OSCFS-022 | `Os::Mutex` take and release shall return `ERROR_OTHER` when the OSAL call fails. | Unit Test |
| REQ-OSCFS-023 | Each `Os::ConditionVariable` shall own one OSAL condition variable with a name unique among OSAL condition variables. | Unit Test |
| REQ-OSCFS-024 | `pend` shall release the mutex, block until notified, and return holding the mutex. | Unit Test |
| REQ-OSCFS-025 | A task that takes the mutex after `pend` released it and then notifies shall wake the pending task. | Unit Test |
| REQ-OSCFS-026 | `notify` shall wake exactly one of several pending tasks. | Unit Test |
| REQ-OSCFS-027 | `Os::ConditionVariable` shall assert when OSAL cannot create the condition variable. | Unit Test |
| REQ-OSCFS-028 | Each `Os::CountingSemaphore` shall own one OSAL counting semaphore with a name unique among OSAL counting semaphores and the requested initial count. | Unit Test |
| REQ-OSCFS-029 | `Os::CountingSemaphore` wait, timed wait, try-wait and post shall meet the `Os/CountingSemaphore.hpp` F Prime contract on the OSAL semaphore count. | Unit Test |
| REQ-OSCFS-030 | An expired timed wait and a try-wait at count zero shall each return `ERROR_TIMEOUT`. | Unit Test |
| REQ-OSCFS-031 | Destroying a mutex, condition variable or counting semaphore shall delete its OSAL object. | Unit Test |
| REQ-OSCFS-032 | `Os::RawTime::now` shall capture the current time from the OSAL monotonic clock. | Unit Test |
| REQ-OSCFS-033 | `Os::RawTime::getTimeInterval` shall return the absolute difference between two captured times. | Unit Test |
| REQ-OSCFS-034 | `Os::RawTime` shall serialize and deserialize a captured time without loss. | Unit Test |
| REQ-OSCFS-035 | `Os::RawTime::now` shall return `OTHER_ERROR` when the OSAL clock read fails. | Unit Test |
| REQ-OSCFS-036 | `Os::Console::writeMessage` shall write exactly `size` characters verbatim, including `%`, to the OSAL console. | Unit Test |
| REQ-OSCFS-038 | With every implementation selected, the reference deployment shall complete a no-op command, report its completion event and update one telemetry channel. | Integration Test |
| REQ-OSCFS-039 | A file written by the reference deployment to `/cf` shall appear in the cFS non-volatile directory. | Integration Test |
| REQ-OSCFS-040 | `Os::FileSystem::removeDirectory` shall remove the directory through OSAL. | Unit Test |
| REQ-OSCFS-041 | `Os::FileSystem::rename` shall rename the path through OSAL. | Unit Test |
| REQ-OSCFS-042 | `Os::FileSystem::rename` shall return `EXDEV_ERROR` when the OSAL rename fails and the two paths are on different OSAL volumes. | Unit Test |
| REQ-OSCFS-043 | `Os::File::open` of a path that does not exist, in a mode that does not create, shall return `DOESNT_EXIST`. | Unit Test |
| REQ-OSCFS-044 | `Os::Directory::read` shall return `NO_MORE_FILES` when no entry remains. | Unit Test |
| REQ-OSCFS-045 | `Os::Directory::open` with `CREATE_EXCLUSIVE` shall return `ALREADY_EXISTS` when the directory exists. | Unit Test |
| REQ-OSCFS-046 | `Os::Directory::open` shall return `NOT_DIR` when the path is a file. | Unit Test |
| REQ-OSCFS-047 | `notifyAll` shall wake every pending task. | Unit Test |
| REQ-OSCFS-048 | `pend` shall return `ERROR_OTHER` when an OSAL call fails. | Unit Test |
| REQ-OSCFS-049 | `notify` and `notifyAll` shall assert when the OSAL call fails. | Unit Test |
| REQ-OSCFS-050 | `Os::CountingSemaphore` shall assert when OSAL cannot create the semaphore. | Unit Test |
| REQ-OSCFS-051 | `Os::CountingSemaphore` wait, timed wait, try-wait and post shall return `ERROR_OTHER` when the OSAL call fails. | Unit Test |
| REQ-OSCFS-052 | A timed wait shall round the interval up to whole milliseconds. | Unit Test |
| REQ-OSCFS-053 | A timed wait interval beyond the OSAL millisecond range shall return `ERROR_INVALID`. | Unit Test |
| REQ-OSCFS-055 | `Os::RawTime::now` shall return `OP_OVERFLOW`, keeping the previously captured time, when the OSAL clock value does not fit the stored U32 seconds. | Unit Test |
| REQ-OSCFS-056 | `Os::RawTime` deserialization from a buffer shorter than the serialized size shall return `Fw::FW_DESERIALIZE_BUFFER_EMPTY`. | Unit Test |
| REQ-OSCFS-057 | A console message longer than the OSAL print buffer shall be written in consecutive pieces. | Unit Test |
| REQ-OSCFS-059 | `Os::File::open` with `OPEN_SYNC_WRITE` shall return `NOT_SUPPORTED` without opening or creating a file. | Unit Test |

The POSIX OSAL reports most failures as plain `OS_ERROR` (missing file, no
space, no permission). Where a table row says "probe", the implementation asks
OSAL for the state of the path (`OS_stat`). A status other than the generic
error is returned only when the probe result matches a probe row of Tables 1
to 3.

**Table 1: OSAL file call result to `Os::File::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR` from open in `OPEN_READ`, probe fails | `DOESNT_EXIST` |
| `OS_ERROR` from open in a creating mode, probe fails | `OTHER_ERROR` |
| `OS_ERROR` from open, path exists (probe) | `OTHER_ERROR` |
| `OS_ERR_NO_FREE_IDS` | `NO_MORE_RESOURCES` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `INVALID_ARGUMENT` |
| `OS_ERR_INVALID_ID` | `NOT_OPENED` |
| `OS_INVALID_POINTER`, `OS_ERR_INVALID_SIZE`, `OS_ERR_INVALID_ARGUMENT` | `INVALID_ARGUMENT` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| write accepts fewer bytes than requested with no error | `NO_SPACE` |
| any other negative result | `OTHER_ERROR` |

**Table 2: OSAL file system call result to `Os::FileSystem::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR`, probe of the source path fails | `DOESNT_EXIST` |
| `OS_ERROR` from rename, source exists (probe), source and destination under different OSAL virtual mount points | `EXDEV_ERROR` |
| `OS_ERROR` from `removeDirectory`, path is a directory (probe) | `OTHER_ERROR` |
| `OS_ERROR` from `removeDirectory`, path is a file (probe) | `NOT_DIR` |
| `OS_ERROR` from `removeFile`, path is a directory (probe) | `IS_DIR` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `INVALID_PATH` |
| `OS_INVALID_POINTER` | `INVALID_PATH` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| any other negative result | `OTHER_ERROR` |

**Table 3: OSAL directory call result to `Os::Directory::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR` from open without create, probe fails | `DOESNT_EXIST` |
| `OS_ERROR` from create, probe fails | `OTHER_ERROR` |
| `OS_ERROR` from open, path is a file (probe) | `NOT_DIR` |
| `OS_ERROR` from create with `CREATE_EXCLUSIVE`, directory exists (probe) | `ALREADY_EXISTS` |
| `OS_ERROR` from read | `NO_MORE_FILES` |
| `OS_ERR_NO_FREE_IDS` | `FILE_LIMIT` |
| `OS_ERR_INVALID_ID` | `BAD_DESCRIPTOR` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `OTHER_ERROR` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| any other negative result | `OTHER_ERROR` |

**Table 4: `Os::File::open` outcomes**

| Mode | Overwrite | File exists | Status | Content after open | Position |
|---|---|---|---|---|---|
| `OPEN_READ` | any | yes | `OP_OK` | unchanged | 0 |
| `OPEN_READ` | any | no | `DOESNT_EXIST` | not created | - |
| `OPEN_CREATE` | `OVERWRITE` | yes | `OP_OK` | empty | 0 |
| `OPEN_CREATE` | `NO_OVERWRITE` | yes | `FILE_EXISTS` | unchanged | - |
| `OPEN_CREATE` | any | no | `OP_OK` | empty, created | 0 |
| `OPEN_WRITE` | any | yes | `OP_OK` | unchanged | 0 |
| `OPEN_WRITE` | any | no | `OP_OK` | empty, created | 0 |
| `OPEN_SYNC_WRITE` | any | yes | `NOT_SUPPORTED` | unchanged | - |
| `OPEN_SYNC_WRITE` | any | no | `NOT_SUPPORTED` | not created | - |
| `OPEN_APPEND` | any | yes | `OP_OK` | unchanged | end of file |
| `OPEN_APPEND` | any | no | `OP_OK` | empty, created | 0 |

**Table 5: OSAL objects used**

| F Prime object | OSAL objects |
|---|---|
| `Os::Mutex` | 1 mutex |
| `Os::ConditionVariable` | 1 condition variable |
| `Os::CountingSemaphore` | 1 counting semaphore |
| `Os::Queue` (generic priority queue) | 1 mutex, 2 condition variables |
| `Os::Task` | 1 mutex |
| F Prime framework (static) | 2 mutexes |
| open `Os::File` | 1 open file |
| open `Os::Directory` | 1 open directory |

Minimum OSAL configuration: `OSAL_CONFIG_MAX_CONDVARS` at least 2 x queues +
condition variables; `OSAL_CONFIG_MAX_MUTEXES` at least 2 + tasks + queues +
mutexes; `OSAL_CONFIG_MAX_COUNT_SEMAPHORES`, `OSAL_CONFIG_MAX_NUM_OPEN_FILES`
and `OSAL_CONFIG_MAX_NUM_OPEN_DIRS` at least the counting semaphores, open
files and open directories in use at once.

## 3. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| NASA OSAL API (`osal/src/os/inc/osapi-*.h`) | nasa/osal commit `d2d877a6` (reference pin) | Standard | OSAL calls, return codes, name and path limits |
| F Prime `Os` interfaces (`Os/*.hpp`) | nasa/fprime commit `6d76adb952` (reference pin, the revision this library builds against) | Standard | interface contracts and status enumerations |

## 4. Design

### 4.1 Structure and selection

Each service is a class `Os::Cfs::<Service>::Cfs<Service>` that implements the
matching `Os::<Service>Interface`. `selection/<Service>Selection.hpp` names it
`Os::Selected::<Service>`; F Prime installs that header as
`config/<Service>Selection.hpp` when the implementation is chosen, so the
choice is made at compile time with no virtual dispatch through a delegate.

| CMake implementation | Services | Choose with |
|---|---|---|
| `Os_File_Cfs` | `File`, `FileSystem`, `Directory` | `CHOOSES_IMPLEMENTATIONS Os_File_Cfs` |
| `Os_Mutex_Cfs` | `Mutex`, `ConditionVariable` | `CHOOSES_IMPLEMENTATIONS Os_Mutex_Cfs` |
| `Os_CountingSemaphore_Cfs` | `CountingSemaphore` | `CHOOSES_IMPLEMENTATIONS Os_CountingSemaphore_Cfs` |
| `Os_RawTime_Cfs` | `RawTime` | `CHOOSES_IMPLEMENTATIONS Os_RawTime_Cfs` |
| `Os_Console_Cfs` | `Console` | `CHOOSES_IMPLEMENTATIONS Os_Console_Cfs` |

The groups follow F Prime's own (`Os_File_Posix`, `Os_Mutex_Posix`). Each may
be chosen on its own. `Os::Queue` stays on `Os_Generic_PriorityQueue`.

The implementation headers include no OSAL header, because they are visible to
every module that uses the `Os` layer. OSAL object ids are stored as `U32`
(`OS_ObjectIdToInteger`), and only the `.cpp` files include `osapi.h`, through
`Osal.hpp`. `Os_Cfs_Shared` (`Osal.cpp`) holds the two helpers shared by the
services: the `OS_stat` path probe and the OSAL object name generator.

In a cFS mission build the modules link `core_api` for the OSAL headers. In a
standalone unit-test build they compile against the stub headers in
`test/ut/stubs`.

### 4.2 Files, directories and file system

- OSAL status codes map through one `map_status` function per service
  (Tables 1 to 3). Only `OS_ERROR`, which carries no cause, leads to a probe.
- The probe (`probePath`) calls `OS_stat` once and yields `MISSING`
  (`OS_ERROR`), `FILE`, `DIRECTORY` or `UNKNOWN` (any other failure). `UNKNOWN`
  always leads to the generic error.
- Exclusive creation (`OPEN_CREATE` with `NO_OVERWRITE`, `CREATE_EXCLUSIVE`)
  and `removeFile` probe before the OSAL call, because `OS_OpenCreate` and the
  POSIX `OS_mkdir` have no exclusive mode, and the POSIX `OS_remove` also
  removes an empty directory. The check and the call are not atomic; two tasks
  creating the same path exclusively may both succeed.
- `OPEN_APPEND` opens and then seeks to the end; if the seek fails the file is
  closed and the seek status returned.
- `read` and `write` with `WAIT` repeat a short transfer until the size is
  met, the end of file is reached or a call fails; the loop is bounded by the
  requested size because each pass must transfer at least one byte. A write
  that makes no progress returns `NO_SPACE`.
- `size` seeks to the end and restores the position.
- `rename` reports `EXDEV_ERROR` only after the OSAL rename fails, the source
  exists, and `OS_FS_GetPhysDriveName` succeeds for both paths with different
  results. `Os::FileSystem::moveFile` then falls back to copy and delete.
- `getFreeSpace` multiplies `OS_statvfs_t` block counts by the block size and
  returns `OVERFLOW_ERROR` rather than wrap.
- `Os::Directory::read` skips `.` and `..` with a bounded number of OSAL reads
  per call.

### 4.3 Mutex and counting semaphore

The constructor creates the OSAL object and asserts on failure; the destructor
deletes it and ignores the status, since at process exit OSAL may already be
shut down. Names are `FpMut_`, `FpCnd_` or `FpSem_` followed by eight hex
digits from one process-wide atomic counter, which fits `OS_MAX_API_NAME`
(20). If OSAL reports the name taken (another image of this library in the
same process), creation is retried with the next name, at most 4 times.

OSAL mutexes are recursive on the POSIX OSAL; F Prime does not rely on it.
`tryWait` is `OS_CountSemTimedWait` with a zero timeout.

### 4.4 Condition variable

An OSAL condition variable carries its own lock: `OS_CondVarWait` must be
called with that lock held, releases it while waiting and holds it again on
return. F Prime's `pend(mutex)` instead names the caller's mutex. `pend` is:

1. `OS_CondVarLock` (caller still holds `mutex`)
2. `mutex.release()`
3. `OS_CondVarWait`
4. `OS_CondVarUnlock`
5. `mutex.take()`

`notify` and `notifyAll` are `OS_CondVarLock`, signal or broadcast,
`OS_CondVarUnlock`.

No wakeup is lost: a notifier that changes the awaited state under `mutex`
can only do so after step 2, when the waiter already holds the internal lock;
its `notify` then blocks on that lock until the waiter is inside
`OS_CondVarWait`. The lock order is always `mutex` then internal lock (the
waiter drops the internal lock in step 4 before step 5), so a notifier that
calls `notify` while holding `mutex` cannot deadlock with a waiter.

Spurious wakeups are possible, as with any condition variable; F Prime callers
re-check their predicate.

### 4.5 Raw time and console

`now` reads `OS_GetMonotonicTime` and stores whole seconds and nanoseconds.
The serialized form is the two `U32` values, 8 bytes.

`writeMessage` copies the message into a stack buffer of `OS_BUFFER_SIZE`
characters and prints it with `OS_printf("%s", ...)`, so `%` in the message is
never interpreted, and repeats for each piece of a longer message.

### 4.6 OSAL object limits

Table 5 gives the OSAL objects per F Prime object. The reference deployment
sets `OSAL_CONFIG_MAX_MUTEXES` and `OSAL_CONFIG_MAX_CONDVARS` in
`fprime_cfs_reference_defs/default_osconfig.cmake`. These limits are shared by
every cFS application in the process, so add the F Prime need to what cFE and
the other applications use.

### 4.7 Unit testing

`test/ut/stubs/OsalStubs.cpp` is an in-memory fake of the OSAL calls used,
modeled on the POSIX OSAL (for example `OS_mkdir` succeeds on an existing
directory and `OS_DirectoryRead` returns `OS_ERROR` at the end). It offers
failure injection per call, object limits and call counts. The tests
instantiate the `Cfs<Service>` classes directly, because a unit-test build
selects F Prime's `Os::Ut` wrappers for `Os::<Service>`.

## 5. Decisions

| Decision | Reason |
|---|---|
| Probe results that explain a failure directly (`DOESNT_EXIST`, `NOT_DIR`, `IS_DIR`, `ALREADY_EXISTS`) and `EXDEV_ERROR` from the volume comparison are returned; every other unexplained failure is the generic error. | Ruling: probe with `OS_stat`, generic error when the probe explains nothing. `EXDEV_ERROR` is kept because core F Prime `moveFile` depends on it to move between `/cf` and `/ram`. |
| `Os::Memory` excluded. | `OS_HeapGetInfo` has no used or total bytes. |
| `Os::Queue` excluded. | OSAL queues lack priority, blocking send and depth reporting. |
| Construction before OSAL initialization asserts (provisional). | The OSAL object is created in the constructor, matching the F Prime POSIX implementation; deferring creation to first use would need a lock that does not yet exist. |
| OSAL ids stored as `U32`, OSAL headers kept out of the implementation headers. | The headers are compiled into every `Os` user; OSAL's C headers use constructs that do not compile cleanly as C++ everywhere. |
| `REQ-OSCFS-055` moved from `getTimeInterval` to `now`. | With U32 seconds stored, a difference always fits `Fw::TimeInterval`; the only overflow is a clock value beyond U32 seconds. |
