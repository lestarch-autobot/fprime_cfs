# FPrimeCfs::TblPrmDb (Active Component)

## 1. Introduction

`TblPrmDb` is a parameter store for F Prime applications running as cFS apps. It serves the
same parameter get and set ports as `Svc::PrmDb`, so components connect to it unchanged, but
it keeps the parameters in a cFE Table Services table instead of a file. Saving, loading,
staging and the back-up copy are left to cFE Table Services, and the Critical Data Store
holds the back-up copy. The component has no commands of its own: it removes `PRM_SAVE_FILE`
(use TBL dump), `PRM_LOAD_FILE` (use TBL load, validate and activate; there is no merge) and
`PRM_COMMIT_STAGED` (use TBL activate), and keeps none.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-TblPrmDb-001 | The component shall return `VALID` and the stored value for a stored parameter ID. | Unit Test |
| REQ-TblPrmDb-002 | The component shall return `INVALID` and leave the buffer unmodified for an absent parameter ID. | Unit Test |
| REQ-TblPrmDb-003 | The component shall store a set parameter value in the active table, adding absent IDs. | Unit Test |
| REQ-TblPrmDb-004 | The component shall report each stored change to cFE Table Services as a table modification. | Unit Test |
| REQ-TblPrmDb-005 | The component shall register its parameter table as a critical table during initialization. | Unit Test |
| REQ-TblPrmDb-006 | The component shall load `TABLE_FILE` when registration recovers no table contents. | Unit Test |
| REQ-TblPrmDb-007 | The component shall load `TABLE_FILE`, emitting `RecoveredTableInvalid`, when recovered table contents violate Table 1. | Unit Test |
| REQ-TblPrmDb-008 | The component shall return a validation failure to Table Services for images violating Table 1. | Unit Test |
| REQ-TblPrmDb-009 | The component shall perform pending Table Services validations and activations on each schedule tick. | Unit Test |
| REQ-TblPrmDb-010 | The component shall serve values from a ground-activated table after its activation. | Integration Test |
| REQ-TblPrmDb-011 | The component shall emit `TableUpdated` for each ground-commanded table activation. | Unit Test |
| REQ-TblPrmDb-012 | The component shall serve, after a power-on reset, values dumped to `TABLE_FILE`. | Integration Test |
| REQ-TblPrmDb-013 | The component shall serve values set before a cFE processor reset after that reset. | Integration Test |
| REQ-TblPrmDb-014 | The component shall discard a set adding an ID to a full table, emitting `TableFull`. | Unit Test |
| REQ-TblPrmDb-015 | The component shall discard a set whose value exceeds `SLOT_VALUE_SIZE`, emitting `ValueTooLarge`. | Unit Test |
| REQ-TblPrmDb-016 | The component shall discard every set while no table is loaded, emitting `TableNotLoaded`. | Unit Test |
| REQ-TblPrmDb-017 | The component shall return `INVALID` for every get while no table is loaded. | Unit Test |
| REQ-TblPrmDb-018 | The component shall emit `TableServiceError` carrying each error status Table Services returns outside schedule ticks. | Unit Test |
| REQ-TblPrmDb-019 | The component shall emit one status-carrying `TableServiceError` per run of identical consecutive tick-call errors. | Unit Test |
| REQ-TblPrmDb-020 | The component shall emit `TableNotCritical` when Table Services registers the table without a critical copy. | Unit Test |
| REQ-TblPrmDb-021 | The component shall return whole prior or new values for gets concurrent with table changes. | Integration Test |
| REQ-TblPrmDb-022 | The component shall count each Table 2 event that can occur more than once per start in that event's own telemetry channel. | Unit Test |
| REQ-TblPrmDb-023 | The component shall return each health ping with the key it received. | Unit Test |
| REQ-TblPrmDb-024 | The component build shall fail when the configured table exceeds the cFE single-buffer table size limit. | Inspection |
| REQ-TblPrmDb-025 | The component shall load an empty table when `TABLE_FILE` cannot be loaded. | Unit Test |
| REQ-TblPrmDb-026 | The component shall report the table state (not registered, not loaded, or the source of the served table) in telemetry on each change. | Unit Test |
| REQ-TblPrmDb-027 | The component shall emit `TableLoaded` carrying the source of the table loaded during initialization. | Unit Test |

Table 1: table image validation rules

| Rule | Check |
|---|---|
| V0 | Layout fields equal `SLOT_CAPACITY`, `SLOT_VALUE_SIZE` and the size of `FwPrmIdType`. |
| V1 | Used-slot count does not exceed `SLOT_CAPACITY`. |
| V2 | Each used slot's value size does not exceed `SLOT_VALUE_SIZE`. |
| V3 | No parameter ID appears in more than one used slot. |

Table 2: events

| Event | Severity | Counting channel |
|---|---|---|
| `TableUpdated` | `ACTIVITY_HI` | `TableUpdatedCount` |
| `TableFull` | `WARNING_HI` | `TableFullCount` |
| `ValueTooLarge` | `WARNING_HI` | `ValueTooLargeCount` |
| `TableNotLoaded` | `WARNING_HI` | `TableNotLoadedCount` |
| `TableServiceError` | `WARNING_HI` | `TableServiceErrorCount` |
| `TableNotCritical` | `WARNING_HI` | none: once per start |
| `RecoveredTableInvalid` | `WARNING_HI` | none: once per start |
| `TableLoaded` | `ACTIVITY_HI` | none: once per start; source is in `TableState` |

Table 3: constants

| Constant | Meaning |
|---|---|
| `TABLE_FILE` | Path of the table file loaded at initialization. |
| `SLOT_CAPACITY` | Number of parameter slots in the table, set by the project. |
| `SLOT_VALUE_SIZE` | Largest serialized parameter value, in bytes, a slot holds, set by the project. |

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Table Services API | `cfe_tbl.h`, cFE v6.8.0-rc1+dev393 (`c5fb2b4d`) | ICD | register, load, manage, modified calls and status codes |
| F Prime parameter ports | `Fw/Prm/Prm.fpp`, F Prime `b9d46b64cf` | ICD | `Fw.PrmGet`, `Fw.PrmSet` |
| `Svc::PrmDb` | `Svc/PrmDb/PrmDb.fpp`, F Prime `b9d46b64cf` | Other | port interface replaced |

## 3. Design

### 3.1. Component Diagram

```
                      +--------------------+
  getPrm : Fw.PrmGet []                    |
  setPrm : Fw.PrmSet []      TblPrmDb      [] pingOut : Svc.Ping
     run : Svc.Sched []                    |
  pingIn : Svc.Ping  []                    |
                      +--------------------+
  Special ports: logOut (event), logTextOut (text event), tlmOut (telemetry), timeCaller (time get)
```

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `getPrm` | guarded input | `Fw.PrmGet` | Return a stored parameter value. |
| `setPrm` | async input | `Fw.PrmSet` | Store a parameter value. |
| `run` | async input, drop | `Svc.Sched` | Perform pending Table Services work. |
| `pingIn` | async input, drop | `Svc.Ping` | Receive a health ping. |
| `pingOut` | output | `Svc.Ping` | Return the health ping. |

The component kind and the names, types and kinds of `getPrm`, `setPrm`, `pingIn` and `pingOut` are those of `Svc::PrmDb`; `run` is the one added connection.

`getPrm` runs in the caller's task under the component lock. `setPrm`, `run` and `pingIn` run in the component's task, which takes the same lock while it writes a slot and while it releases and obtains the table address. After `setup`, every Table Services call is made from the component's task, which must be a task of the cFS application that called `setup`.

### 3.3. State

| Member | Values | Meaning |
|---|---|---|
| `m_registered` | `false`, `true` | Table Services accepted the registration in `setup`. |
| `m_handle` | `CFE_TBL_Handle_t` | Handle of the registered table. |
| `m_table` | `nullptr`, address | Active table address held between ticks; `nullptr` means no table is loaded. |
| `m_tickErrorCall`, `m_tickErrorStatus` | `TableCall`, `CFE_Status_t` | Last tick-call error reported, cleared by a tick without error. |
| `m_<Event>Count` (five) | `U32` | Count of each Table 2 event that has a channel. |
| `m_state` | `TableState` | Value last written to the `TableState` channel. |

```mermaid
stateDiagram-v2
    [*] --> NotRegistered
    NotRegistered --> NotLoaded : setup registers the table
    NotLoaded --> Loaded : setup or tick obtains the table address
    Loaded --> NotLoaded : tick fails to obtain the table address
```

### 3.4. Configuration and Setup

`TblPrmDbCfg.fpp`, overridden by the project, names and sizes the table:

```fpp
constant TBL_PRM_DB_TABLE_NAME = "PrmTbl"
constant TBL_PRM_DB_TABLE_FILE = "/cf/prm_tbl.tbl"
constant TBL_PRM_DB_SLOT_CAPACITY = 25
constant TBL_PRM_DB_SLOT_VALUE_SIZE = FW_PARAM_BUFFER_MAX_SIZE
```

A `static_assert` fails the build when `sizeof(TblPrmDbTable)` exceeds `CFE_PLATFORM_TBL_MAX_SNGL_TABLE_SIZE`.

```fpp
instance prmDb: FPrimeCfs.TblPrmDb base id 0x0D00
```

The topology calls `prmDb.setup()` once, from a task of the cFS application, after the ports are connected and before `loadParameters()`. `setup` registers the table as critical with the Table 1 validation function, loads `TABLE_FILE` unless valid contents were recovered, loads an empty table (`numUsed` of 0) from memory when that load fails, and obtains the table address. As with `Svc::PrmDb` and a missing parameter file, a start with no `TABLE_FILE` serves no parameters and accepts sets; the failed file load is reported by `TableServiceError`.

A table file shorter than the table would leave part of the table unwritten, so `setup` treats `CFE_TBL_WARN_SHORT_FILE` and `CFE_TBL_WARN_PARTIAL_LOAD` from the file load as a failed load. The three layout fields lead the table, so a table written by a build with another slot capacity, slot value size or parameter ID size fails rule V0.

### 3.5. Port Handlers

#### 3.5.1. getPrm

Any call is admitted. It returns `INVALID` when no table is loaded or the ID is in no used slot, and otherwise copies the slot value into the buffer and returns `VALID`.

#### 3.5.2. setPrm

A call is admitted when a table is loaded, the value fits a slot, and the ID is stored or a slot is free; otherwise it emits the matching Table 2 event. It writes the slot in the active table and calls `CFE_TBL_Modified`, which recomputes the CRC of the whole table and rewrites its whole Critical Data Store copy in the component's task.

#### 3.5.3. run

A call is admitted when the table is registered. It releases the table address, calls `CFE_TBL_Manage`, emits `TableUpdated` when that call returns `CFE_TBL_INFO_UPDATED`, and obtains the address again.

#### 3.5.4. pingIn

Any call is admitted. It sends the received key on `pingOut`.

## 4. Table Format

The table is one `TblPrmDbTable`, in the byte order and padding of the flight processor.

| Field | Type | Value |
|---|---|---|
| `slotCapacity` | `U32` | `SLOT_CAPACITY` of the build that wrote the table. |
| `slotValueSize` | `U32` | `SLOT_VALUE_SIZE` of that build. |
| `idSize` | `U32` | Size of `FwPrmIdType` in bytes in that build. |
| `numUsed` | `U32` | Number of used slots; slots `0` to `numUsed - 1` are used. |
| `slots` | `TblPrmDbSlot[SLOT_CAPACITY]` | Parameter slots. |

| `TblPrmDbSlot` field | Type | Value |
|---|---|---|
| `id` | `FwPrmIdType` | Parameter ID. |
| `size` | `U32` | Size of the serialized value in bytes. |
| `value` | `U8[SLOT_VALUE_SIZE]` | Serialized value, as carried in `Fw.ParamBuffer`. |

## 5. Ground Interface

### 5.1. Commands

The component has no commands; the table is dumped, loaded, validated and activated with the cFE Table Services commands.

### 5.2. Parameters

The component has no parameters.

### 5.3. Telemetry

| Channel | Type | Update | Meaning |
|---|---|---|---|
| `TableUpdatedCount` | `U32` | on change | Count of `TableUpdated` events. |
| `TableFullCount` | `U32` | on change | Count of `TableFull` events. |
| `ValueTooLargeCount` | `U32` | on change | Count of `ValueTooLarge` events. |
| `TableNotLoadedCount` | `U32` | on change | Count of `TableNotLoaded` events. |
| `TableServiceErrorCount` | `U32` | on change | Count of `TableServiceError` events. |
| `TableState` | `TableState` | on change | `NOT_REGISTERED`, `NOT_LOADED`, or the source of the served table: `RECOVERED`, `FROM_FILE`, `EMPTY`, `FROM_GROUND`; written at the end of `setup` and on each change. |

### 5.4. Events

| Event | Severity | Arguments | Emitted when |
|---|---|---|---|
| `TableUpdated` | activity high | none | A ground-commanded activation replaced the active table. |
| `TableFull` | warning high | `id` | A set adding an ID found every slot used. |
| `ValueTooLarge` | warning high | `id`, `valueSize` | A set value exceeds `SLOT_VALUE_SIZE`. |
| `TableNotLoaded` | warning high | `id` | A set arrived while no table is loaded. |
| `TableServiceError` | warning high | `call`, `status` | The Table Services call `call` returned the error `status`. |
| `TableLoaded` | activity high | `source` | `setup` loaded the table; `source` is `RECOVERED`, `FROM_FILE` or `EMPTY`. |
| `TableNotCritical` | warning high | none | The table registered without a Critical Data Store copy. |
| `RecoveredTableInvalid` | warning high | `rule` | Recovered contents violate the Table 1 rule `rule`. |

## 6. Example Uses

```mermaid
sequenceDiagram
    participant C as Component
    participant P as TblPrmDb
    participant T as cFE Table Services
    participant G as Ground
    C->>P: setPrm(id, value)
    P->>T: CFE_TBL_Modified
    Note over T: Critical Data Store copy refreshed
    G->>T: TBL LOAD, VALIDATE, ACTIVATE
    P->>T: run tick, CFE_TBL_ReleaseAddress, CFE_TBL_Manage
    T->>P: validation function, then CFE_TBL_INFO_UPDATED
    P->>T: CFE_TBL_GetAddress
    P->>G: TableUpdated event
    C->>P: getPrm(id) at the next application start
    P-->>C: VALID, activated value
```

## 7. Idiosyncrasies

| Behaviour | Consequence |
|---|---|
| Components read parameters only at start-up. | Values from a ground-activated table take effect in components after the application restarts. |
| An activation replaces the whole active table. | A `setPrm` made between the ground LOAD and ACTIVATE is lost at the activation. |
| Table Services copies a TBL dump of this table in its own task when the DUMP command arrives, without the component lock; only a dump-only table, which takes no loads, waits for the owner's tick. | A dump taken while a set is being stored can hold a half-written slot, which no Table 1 rule detects. Dump while no parameter save is in progress. |
| `setPrm` reaches the Critical Data Store, not `TABLE_FILE`. | Set values survive a processor reset; they survive a power-on reset only after the table is dumped to `TABLE_FILE`. |
| Each stored set recomputes the table CRC and rewrites the whole Critical Data Store copy in the component's task. | The time to serve a set grows with the table size; queued sets, ticks and pings wait behind it, and `setPrm` callers do not. |
| A tick runs a pending validation or activation in the component's task. | A validation compares all pairs of used slots and an activation copies the whole table; queued sets and pings wait behind it. |
| `getPrm` waits for the component lock. | A caller waits at most for one slot write or one release and obtain of the table address, not for the CRC, the Critical Data Store copy, a validation or an activation. |

| Out of scope | Owner |
|---|---|
| Saving, loading, staging and the back-up copy of the table | cFE Table Services and its ground commands |
| Re-reading parameters into components after an activation | The deployment, by restarting the application |
| Byte-order conversion of table files | The ground table tooling |

## 8. Tests

The system-test table and the unit-test list are written in the test-design phase.
