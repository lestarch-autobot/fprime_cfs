// ======================================================================
// \title  CfsFatalHandlerTester.cpp
// \brief  cpp file for CfsFatalHandler component test harness implementation
// class
// ======================================================================

#include "CfsFatalHandlerTester.hpp"
#include <cinttypes>
#include <cstdio>
#include <limits>

namespace FPrimeCfs {

using CfeStub::Call;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

CfsFatalHandlerTester ::CfsFatalHandlerTester()
    : CfsFatalHandlerGTestBase("CfsFatalHandlerTester",
                               CfsFatalHandlerTester::MAX_HISTORY_SIZE),
      component("CfsFatalHandler") {
  this->initComponents();
  this->connectPorts();
  CfeStub::reset();
}

CfsFatalHandlerTester ::~CfsFatalHandlerTester() {}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

CfsFatalHandlerTester::Outcome
CfsFatalHandlerTester ::announceFatal(FwEventIdType id) {
  // volatile: read after longjmp returns control to setjmp
  volatile Outcome outcome = Outcome::RETURNED;
  const int escape = setjmp(CfeStub::state().escape);
  if (escape == 0) {
    this->invoke_to_FatalReceive(0, id);
  } else if (escape == 1) {
    outcome = Outcome::LEFT_IN_EXIT;
  } else {
    outcome = Outcome::LEFT_IN_HOLD;
  }
  return outcome;
}

int CfsFatalHandlerTester ::firstIndexOf(Call::Kind kind) {
  const std::vector<Call> &calls = CfeStub::state().calls;
  for (std::size_t i = 0; i < calls.size(); i++) {
    if (calls[i].kind == kind) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

unsigned int CfsFatalHandlerTester ::countOf(Call::Kind kind) {
  unsigned int count = 0;
  for (const Call &call : CfeStub::state().calls) {
    if (call.kind == kind) {
      count++;
    }
  }
  return count;
}

void CfsFatalHandlerTester ::checkExitSequence(FwEventIdType id) {
  const std::vector<Call> &calls = CfeStub::state().calls;
  ASSERT_GE(calls.size(), 3U);
  char idText[32];
  (void)snprintf(idText, sizeof(idText), "0x%" PRIx64,
                 static_cast<std::uint64_t>(id));
  EXPECT_EQ(calls[0].kind, Call::WRITE_TO_SYS_LOG);
  EXPECT_NE(calls[0].text.find("FATAL"), std::string::npos) << calls[0].text;
  EXPECT_NE(calls[0].text.find(idText), std::string::npos) << calls[0].text;
  EXPECT_EQ(calls[1].kind, Call::TASK_DELAY);
  EXPECT_EQ(calls[1].value, 1000U);
  EXPECT_EQ(calls[1].value, CFS_FATAL_HANDLER_EXIT_DELAY_MS);
  EXPECT_EQ(calls[2].kind, Call::EXIT_APP);
  EXPECT_EQ(calls[2].value, static_cast<uint32>(CFE_ES_RunStatus_APP_ERROR));
  EXPECT_EQ(countOf(Call::EXIT_APP), 1U);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CfsFatalHandlerTester ::testExitRequested() {
  const FwEventIdType ids[] = {0x1234, 0,
                               std::numeric_limits<FwEventIdType>::max()};
  for (const FwEventIdType id : ids) {
    CfeStub::reset();
    ASSERT_EQ(this->announceFatal(id), Outcome::LEFT_IN_EXIT);
    ASSERT_EQ(countOf(Call::EXIT_APP), 1U);
    const Call &exitCall =
        CfeStub::state()
            .calls[static_cast<std::size_t>(firstIndexOf(Call::EXIT_APP))];
    EXPECT_EQ(exitCall.value, static_cast<uint32>(CFE_ES_RunStatus_APP_ERROR));
    EXPECT_EQ(exitCall.value, 3U);
  }
}

void CfsFatalHandlerTester ::testTraceBeforeExit() {
  const FwEventIdType ids[] = {0x1234, 0xABCD0001};
  for (const FwEventIdType id : ids) {
    CfeStub::reset();
    ASSERT_EQ(this->announceFatal(id), Outcome::LEFT_IN_EXIT);
    const int trace = firstIndexOf(Call::WRITE_TO_SYS_LOG);
    const int exitApp = firstIndexOf(Call::EXIT_APP);
    ASSERT_GE(trace, 0);
    ASSERT_GT(exitApp, trace);
    // Nothing follows the exit request when ES does not return
    ASSERT_EQ(CfeStub::state().calls.size(),
              static_cast<std::size_t>(exitApp) + 1);
    checkExitSequence(id);
  }
}

void CfsFatalHandlerTester ::testExitDelay() {
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_EXIT);
  const std::vector<Call> &calls = CfeStub::state().calls;
  ASSERT_EQ(calls.size(), 3U);
  EXPECT_EQ(countOf(Call::TASK_DELAY), 1U);
  checkExitSequence(0x1234);
}

void CfsFatalHandlerTester ::testSysLogWriteFails() {
  CfeStub::state().writeStatus = CFE_ES_ERR_SYS_LOG_FULL;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_EXIT);
  ASSERT_EQ(CfeStub::state().calls.size(), 3U);
  checkExitSequence(0x1234);
}

void CfsFatalHandlerTester ::testReturnedExitLogged() {
  const uint32 appTypes[] = {CFE_ES_AppType_CORE, CFE_ES_AppType_EXTERNAL};
  for (const uint32 appType : appTypes) {
    CfeStub::reset();
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().appType = appType;
    CfeStub::state().holdDelaysToEscape = 1;
    (void)this->announceFatal(0x1234);
    const std::vector<Call> &calls = CfeStub::state().calls;
    checkExitSequence(0x1234);
    ASSERT_GE(calls.size(), 4U);
    EXPECT_EQ(countOf(Call::WRITE_TO_SYS_LOG), 2U);
    // The failure is logged directly after the returned exit, before any hold
    // delay
    EXPECT_EQ(calls[3].kind, Call::WRITE_TO_SYS_LOG);
    EXPECT_NE(calls[3].text.find("CFE_ES_ExitApp returned"), std::string::npos)
        << calls[3].text;
  }
}

void CfsFatalHandlerTester ::testReturnedExitHostingTask() {
  static const unsigned int HOLD_DELAYS = 3;
  CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
  CfeStub::state().appType = CFE_ES_AppType_EXTERNAL;
  CfeStub::state().holdDelaysToEscape = HOLD_DELAYS;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_HOLD);
  const std::vector<Call> &calls = CfeStub::state().calls;
  checkExitSequence(0x1234);
  // The application looked up is the one ES reported for the calling task
  const int getAppInfo = firstIndexOf(Call::GET_APP_INFO);
  ASSERT_GE(getAppInfo, 0);
  EXPECT_EQ(calls[static_cast<std::size_t>(getAppInfo)].value,
            CfeStub::state().appId);
  // The call log ends with the hold delays and nothing else
  ASSERT_GE(calls.size(), static_cast<std::size_t>(HOLD_DELAYS));
  for (std::size_t i = calls.size() - HOLD_DELAYS; i < calls.size(); i++) {
    EXPECT_EQ(calls[i].kind, Call::TASK_DELAY);
    EXPECT_EQ(calls[i].value, 500U);
    EXPECT_EQ(calls[i].value, CFS_FATAL_HANDLER_HOLD_DELAY_MS);
  }
  EXPECT_EQ(countOf(Call::TASK_DELAY), 1U + HOLD_DELAYS);
  EXPECT_EQ(countOf(Call::EXIT_APP), 1U);
}

void CfsFatalHandlerTester ::testReturnedExitCoreTask() {
  CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
  CfeStub::state().appType = CFE_ES_AppType_CORE;
  CfeStub::state().holdDelaysToEscape = 1;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
  checkExitSequence(0x1234);
  EXPECT_EQ(countOf(Call::TASK_DELAY), 1U);
  EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
}

void CfsFatalHandlerTester ::testReturnedExitUnknownTask() {
  // The calling task has no ES application
  CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
  CfeStub::state().getAppIdStatus = CFE_ES_ERR_RESOURCEID_NOT_VALID;
  CfeStub::state().holdDelaysToEscape = 1;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
  checkExitSequence(0x1234);
  EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
  EXPECT_EQ(countOf(Call::GET_APP_INFO), 0U);

  // ES cannot report the application of the calling task
  CfeStub::reset();
  CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
  CfeStub::state().getAppInfoStatus = CFE_ES_ERR_RESOURCEID_NOT_VALID;
  CfeStub::state().holdDelaysToEscape = 1;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
  checkExitSequence(0x1234);
  EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);

  // ES reports a type that is neither core nor external
  CfeStub::reset();
  CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
  CfeStub::state().appType = 0;
  CfeStub::state().holdDelaysToEscape = 1;
  ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
  EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
}

} // namespace FPrimeCfs
