// ======================================================================
// \title FPrimeCfs/Os/Cfs/Osal.cpp
// \brief helpers shared by the OSAL-backed Os implementations
// ======================================================================
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include <atomic>
#include <cinttypes>
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/StringUtils.hpp"
#include "Fw/Types/format.hpp"

namespace Os {
namespace Cfs {

static std::atomic<U32> s_name_counter(0);

static_assert(sizeof(osal_id_t) <= sizeof(U32), "OSAL object ids are stored as U32");
static_assert(OS_MAX_API_NAME >= 15, "OSAL object names must hold a 6 character prefix and 8 hex digits");

PathProbe probePath(const char* path) {
    FW_ASSERT(path != nullptr);
    os_fstat_t stats;
    const int32 status = OS_stat(path, &stats);
    PathProbe probe = PathProbe::UNKNOWN;
    if (status == OS_SUCCESS) {
        probe = (OS_FILESTAT_ISDIR(stats) != 0) ? PathProbe::DIRECTORY : PathProbe::FILE;
    } else if (status == OS_ERROR) {
        probe = PathProbe::MISSING;
    }
    return probe;
}

void makeObjectName(const char* prefix, char* name) {
    FW_ASSERT(prefix != nullptr);
    FW_ASSERT(name != nullptr);
    FW_ASSERT(Fw::StringUtils::string_length(prefix, 7) <= 6);
    const U32 count = s_name_counter.fetch_add(1);
    const Fw::FormatStatus status = Fw::stringFormat(name, OS_MAX_API_NAME, "%s%08" PRIX32, prefix, count);
    FW_ASSERT(status == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(status));
}

}  // namespace Cfs
}  // namespace Os
