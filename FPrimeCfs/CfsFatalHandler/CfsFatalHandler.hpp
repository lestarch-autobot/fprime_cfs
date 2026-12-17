// ======================================================================
// \title  CfsFatalHandler.hpp
// \brief  hpp file for CfsFatalHandler component implementation class
// ======================================================================

#ifndef FPrimeCfs_CfsFatalHandler_HPP
#define FPrimeCfs_CfsFatalHandler_HPP

#include "FPrimeCfs/CfsFatalHandler/CfsFatalHandlerComponentAc.hpp"
#include "FPrimeCfs/CfsFatalHandler/FppConstantsAc.hpp"

namespace FPrimeCfs {

class CfsFatalHandler final : public CfsFatalHandlerComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct CfsFatalHandler object
    explicit CfsFatalHandler(const char* const compName  //!< The component name
    );

    //! Destroy CfsFatalHandler object
    ~CfsFatalHandler();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for FatalReceive
    //!
    //! Stops the hosting cFS application through CFE_ES_ExitApp. Returns only
    //! when CFE_ES_ExitApp returns on a task that ES does not resolve to the
    //! hosting application.
    void FatalReceive_handler(FwIndexType portNum,  //!< The port number
                              FwEventIdType Id      //!< The ID of the FATAL event
                              ) override;

    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Write one line holding one unsigned value to the cFE ES system log. The
    //! single call site of the system-log API in this component.
    static void writeSysLog(const char* format,  //!< printf format with exactly one 64-bit unsigned conversion
                            U64 value            //!< The value to format
    );

    //! Whether the calling task belongs to an external cFS application,
    //! that is, to the application hosting this component
    static bool callerIsHostingApplicationTask();
};

}  // namespace FPrimeCfs

#endif
