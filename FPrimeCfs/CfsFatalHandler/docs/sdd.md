# FPrimeCfs::CfsFatalHandler

## Introduction

`CfsFatalHandler` is the FATAL event handler for an F Prime application hosted as a cFS
application. When a FATAL event is announced, it stops the hosting cFS application through cFE
Executive Services (ES). The cFS process, the cFE core services and every other cFS application
keep running.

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
