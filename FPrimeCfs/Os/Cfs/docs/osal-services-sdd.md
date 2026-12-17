# F Prime Os Services on the cFS OSAL

## 1. Introduction

This module provides F Prime `Os` interface implementations backed by the cFS
Operating System Abstraction Layer (OSAL). With them selected, F Prime files,
directories and file system calls resolve through the OSAL virtual file
systems (for example `/cf` and `/ram`), and F Prime mutexes, condition
variables and counting semaphores are OSAL objects that OSAL creates, names
and tracks. Raw time comes from the OSAL monotonic clock, console output goes
through the OSAL console and memory usage is asked of the OSAL heap call. Each
implementation is registered and selected in the same way as the existing cFE
ES task implementation.

Exclusions:

| Item | Reason |
|---|---|
| `Os::Queue` on `OS_Queue*` | `OS_QueuePut` has no message priority and never blocks; OSAL reports no message count or high-water mark. The F Prime queue contract needs all four. F Prime queues keep the generic priority queue, whose mutex and condition variable are OSAL objects under this module. |
| `Os::Cpu` | OSAL has no CPU usage call. |
| Calls on a closed file or directory; `pend` with a different mutex | Handled by the F Prime common `Os` layer before the implementation is called. |

Idiosyncrasies (behavior that differs from other F Prime `Os` implementations):

| Item | Behavior | Reason |
|---|---|---|
| `Os::File::open` with `OPEN_SYNC_WRITE` | Returns `NOT_SUPPORTED`; no file is opened or created (REQ-OSCFS-059). | OSAL has no synchronous-write flag. |
| `Os::File::flush` | Returns `OP_OK` without forcing data to the device (REQ-OSCFS-005). | OSAL has no file sync call. |
| `Os::Memory::getUsage` | Returns `ERROR` with used and total zero on every OSAL port (REQ-OSCFS-060, 061). | The POSIX OSAL returns `OS_ERR_NOT_IMPLEMENTED` from `OS_HeapGetInfo`; other ports report free bytes only, not the used and total bytes `Os::Memory` returns. |
| Failed path call whose cause OSAL does not report | The implementation probes the path with `OS_stat`. A probe result that matches a probe row of Tables 1 to 3 selects that status; otherwise the generic error is returned. | The POSIX OSAL returns plain `OS_ERROR` for most path failures. |
| `Os::FileSystem` working-directory calls | Return `NOT_SUPPORTED` (REQ-OSCFS-011). | OSAL has no working directory. |
| `pend` when the caller does not hold the mutex | Not reported as `ERROR_MUTEX_NOT_HELD`; the failed OSAL release is reported under REQ-OSCFS-048. | OSAL does not expose mutex ownership. |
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
| REQ-OSCFS-055 | `Os::RawTime::getTimeInterval` shall return `OP_OVERFLOW` when the difference exceeds `Fw::TimeInterval`. | Unit Test |
| REQ-OSCFS-056 | `Os::RawTime` deserialization from a buffer shorter than the serialized size shall return `Fw::FW_DESERIALIZE_BUFFER_EMPTY`. | Unit Test |
| REQ-OSCFS-057 | A console message longer than the OSAL print buffer shall be written in consecutive pieces. | Unit Test |
| REQ-OSCFS-059 | `Os::File::open` with `OPEN_SYNC_WRITE` shall return `NOT_SUPPORTED` without opening or creating a file. | Unit Test |
| REQ-OSCFS-060 | `Os::Memory::getUsage` shall call `OS_HeapGetInfo` once per call and return `ERROR` with used and total zero when it fails, including `OS_ERR_NOT_IMPLEMENTED`. | Unit Test |
| REQ-OSCFS-061 | `Os::Memory::getUsage` shall return `ERROR` with used and total zero when `OS_HeapGetInfo` succeeds. | Unit Test |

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
| F Prime `Os` interfaces (`Os/*.hpp`) | nasa/fprime commit `b9d46b64cf` (reference pin, the revision this library builds against) | Standard | interface contracts and status enumerations |
