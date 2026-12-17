# FPrimeCfs::CfsFatalHandler

## Introduction

`CfsFatalHandler` is the FATAL event handler for an F Prime application hosted as a cFS
application. When a FATAL event is announced, it stops the hosting cFS application through cFE
Executive Services (ES). The cFS process, the cFE core services and every other cFS application
keep running.

## Differences from `Svc.FatalHandler` and a Normal Shutdown

| Topic | `Svc.FatalHandler` (Linux) / normal shutdown | `CfsFatalHandler` |
|---|---|---|
| Scope of the stop | `raise(SIGABRT)` then `exit(1)`: the whole cFS process ends | `CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR)`: only the hosting application ends |
| Topology teardown | A normal shutdown leaves `CFE_ES_RunLoop` and runs `teardownTopology` | `teardownTopology` does not run; ES deletes the application's tasks and resources |
| Calling task | Not applicable | Called on the task that announced the FATAL, which is usually an ES child task |

`cfe_es.h` says `CFE_ES_ExitApp` "should be called from the main app task" so that ES reports
application counters correctly. That note concerns counters only. ES resolves the application from
the calling task's ES record, so the call stops the application from the main task or a child task.

The FATAL event itself is reported through the F Prime event system: `Svc.EventManager` queues
it for downlink and then calls `FatalAnnounce`, which invokes this component on the announcing task. The log line of
REQ-CfsFatalHandler-002 is separate from that event. It is written with `Fw::Logger`, as
`Svc.FatalHandler` does, and is a trace that the handler ran. Like `Svc.FatalHandler`, this
component has no event ports: it cannot emit an event, and the application is about to stop.

## Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-CfsFatalHandler-001 | On each FATAL announcement, the component shall request ES exit with status `CFE_ES_RunStatus_APP_ERROR`. | Unit Test |
| REQ-CfsFatalHandler-002 | The component shall log the FATAL event ID before requesting ES exit. | Unit Test |
| REQ-CfsFatalHandler-003 | After a FATAL announcement, the cFS process and every other cFS application shall keep running. | Integration Test |
| REQ-CfsFatalHandler-004 | A FATAL from any ES-registered task shall result in ES deleting the hosting application. | Integration Test |
| REQ-CfsFatalHandler-005 | If ES exit returns, the component shall log the exit failure. | Unit Test |
| REQ-CfsFatalHandler-006 | If ES exit returns, the component shall delay the calling task `HOLD_DELAY_MS` repeatedly, never returning. | Unit Test |
| REQ-CfsFatalHandler-007 | The `CfsCore` subtopology shall route FATAL announcements to `CfsFatalHandler`. | Integration Test |

| Constant | Value | Meaning |
|---|---|---|
| `HOLD_DELAY_MS` | 500 | Delay, in milliseconds, of each hold-loop pass after a returned ES exit |

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Application Developer's Guide and `cfe_es.h` API | cFE `c5fb2b4d` (v7.0 line, as pinned by `fprime_cfs_reference`) | Other | `CFE_ES_ExitApp`, `CFE_ES_WriteToSysLog`, run-status values |
