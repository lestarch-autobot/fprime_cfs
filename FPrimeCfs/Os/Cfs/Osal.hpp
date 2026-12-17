// ======================================================================
// \title FPrimeCfs/Os/Cfs/Osal.hpp
// \brief OSAL include and helpers shared by the OSAL-backed Os implementations
//
// Include only from implementation (.cpp) files: the Os implementation headers
// are visible to every module that uses the Os layer and must not pull in OSAL.
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_OSAL_HPP
#define FPRIMECFS_OS_CFS_OSAL_HPP

#include <Fw/FPrimeBasicTypes.hpp>

// Some OSAL versions use compound literals in inline functions, which is a GCC
// extension when compiled as C++
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
extern "C" {
#include "osapi.h"
}
#pragma GCC diagnostic pop

namespace Os {
namespace Cfs {

//! \brief result of probing a path with OS_stat
enum class PathProbe : U8 {
    MISSING,    //!< OS_stat returned OS_ERROR: the path does not exist
    FILE,       //!< path exists and is not a directory
    DIRECTORY,  //!< path exists and is a directory
    UNKNOWN,    //!< OS_stat failed for another reason; nothing is known about the path
};

//! \brief probe a path with OS_stat
//! \param path: OSAL virtual path
//! \return probe result
PathProbe probePath(const char* path);

//! \brief build an OSAL object name that is unique within this process
//!
//! The name is `<prefix><8 hex digits>` from a counter shared by all object types.
//!
//! \param prefix: at most 6 characters naming the object type
//! \param name: (output) buffer of OS_MAX_API_NAME characters
void makeObjectName(const char* prefix, char* name);

//! \brief number of creation attempts when OSAL reports the generated name as taken
constexpr U32 CREATE_NAME_ATTEMPTS = 4;

}  // namespace Cfs
}  // namespace Os

#endif
