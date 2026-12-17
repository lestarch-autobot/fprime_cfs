# FPrimeCfs::CfsFatalHandler

## 1. Introduction

`CfsFatalHandler` is the FATAL event handler for an F Prime application hosted as a cFS
application. When a FATAL event is announced, it stops the hosting cFS application through cFE
Executive Services (ES). The cFS process, the cFE core services and every other cFS application
keep running.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-CfsFatalHandler-001 | On each FATAL announcement, the component shall request ES exit with status `CFE_ES_RunStatus_APP_ERROR`. | Unit Test |
| REQ-CfsFatalHandler-002 | The component shall write the FATAL ID to the ES system log before ES exit. | Unit Test |
| REQ-CfsFatalHandler-003 | After a FATAL announcement, the cFS process and every other cFS application shall keep running. | Integration Test |
| REQ-CfsFatalHandler-004 | A FATAL from any ES-registered task shall result in ES deleting the hosting application. | Integration Test |
| REQ-CfsFatalHandler-005 | If ES exit returns, the component shall write the failure to the ES system log. | Unit Test |
| REQ-CfsFatalHandler-006 | If ES exit returns, the component shall delay the calling task `CFS_FATAL_HANDLER_HOLD_DELAY_MS` repeatedly, never returning. | Unit Test |
| REQ-CfsFatalHandler-007 | The `CfsCore` subtopology shall route FATAL announcements to `CfsFatalHandler`. | Integration Test |

| Constant | Value | Meaning |
|---|---|---|
| `CFS_FATAL_HANDLER_HOLD_DELAY_MS` | 500 | Delay, in milliseconds, of each hold-loop pass after a returned ES exit |

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Application Developer's Guide and `cfe_es.h` API | cFE `c5fb2b4d` (v7.0 line, as pinned by `fprime_cfs_reference`) | Other | `CFE_ES_ExitApp`, `CFE_ES_WriteToSysLog`, run-status values |

## 3. Design

### Component Diagram

![Component FPrimeCfs.CfsFatalHandler](img/CfsFatalHandler.svg)

### Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `FatalReceive` | sync input | `Svc.FatalEvent` | Receives the FATAL announcement |

The port is `sync` so that the handler runs on, and holds, the task that announced the FATAL.

### State

The component has no member variables and no modes.

### Configuration and Setup

Delay of each hold-loop pass after a returned ES exit:

```fpp
constant CFS_FATAL_HANDLER_HOLD_DELAY_MS = 500
```

Topology instance, in `CfsCoreConfig/CfsCoreFatalHandlerConfig.fpp`:

```fpp
instance fatalHandler: FPrimeCfs.CfsFatalHandler base id CfsCoreConfig.BASE_ID + 0x07000
```

### Port Handlers

#### FatalReceive

Every call is admitted. It writes the FATAL event ID to the ES system log, ignoring the write
status, then calls `CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR)`; if that call returns, it writes the
failure to the ES system log and delays the calling task `CFS_FATAL_HANDLER_HOLD_DELAY_MS` with
`OS_TaskDelay` in a loop that never ends.

### Shared helpers

Both system-log writes go through one private helper, `writeSysLog`, which calls
`CFE_ES_WriteToSysLog`. It is the single place to switch to the shared `fprime_cfs` system-log
writer once that module exists. The handler and `writeSysLog` raise no assertion and emit no event.

## 4. Ground Interface

The component has no commands, parameters, telemetry channels or events.

## 5. Example Uses

```mermaid
sequenceDiagram
    participant C as Component task
    participant E as Svc.EventManager
    participant F as CfsFatalHandler
    participant ES as cFE ES
    C->>E: FATAL event
    E->>E: queue event for downlink
    E->>F: FatalAnnounce(id)
    F->>ES: CFE_ES_WriteToSysLog(FATAL id)
    F->>ES: CFE_ES_ExitApp(APP_ERROR)
    Note over F,ES: the call does not return
    ES->>ES: delete the tasks of the application
```

## 6. Idiosyncrasies

| Topic | `Svc.FatalHandler` or documented behavior | `CfsFatalHandler` |
|---|---|---|
| Scope of the stop | `raise(SIGABRT)` and `exit(1)` end the cFS process | Only the hosting application ends |
| Core file | `raise(SIGABRT)` leaves a core file | None is written |
| Delay before the stop | `Svc.FatalHandler` delays 1 s | No delay |
| FATAL ID trace | `Svc.FatalHandler` logs the ID with `Fw::Logger` | Written to the ES system log; separate from the FATAL event that `Svc.EventManager` queues, whose downlink is not assured |
| Calling task | cFE ES guide: the main task leaves its `CFE_ES_RunLoop` loop, cleans up, then calls `CFE_ES_ExitApp` | Called directly on the announcing task, main or child, with no clean-up first |
| Topology teardown | A normal shutdown runs `teardownTopology` on the main task before `CFE_ES_ExitApp` | The handler does not run it; the hosting application may start it on the main task when `CFE_ES_RunLoop` returns false, before ES deletes any task, and again from its task delete handler, after ES has deleted the child tasks and the main task |
| Returned ES exit | `CFE_ES_ExitApp` does not return for a task of an external application | If it returns, the calling task is held and never released, with any guarded-port lock it holds and, if it is a rate-group task, that rate group |
| Recovery | The process ends | The application stays deleted until ES is commanded to start it |

| Failure | Owner |
|---|---|
| ES never deletes the stopped application | cFE ES |
| Other tasks of the application run until ES deletes them | cFE ES |
| FATAL raised on a task of another application, for example the cFE ES background task in the task delete handler: that task is held, so ES does not finish deleting the hosting application and processes no later application request | Hosting application |
