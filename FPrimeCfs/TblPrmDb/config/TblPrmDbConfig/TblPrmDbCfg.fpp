# ======================================================================
# TblPrmDbCfg.fpp
# Constants sizing and naming the TblPrmDb parameter table
#
# Projects override this file (register_fprime_config CONFIGURATION_OVERRIDES)
# to hold more or larger parameters. The table built from these constants
# must fit the cFE single-buffer table limit; the build checks it.
# ======================================================================
module FPrimeCfs {

    @ Name the parameter table is registered under with cFE Table Services
    constant TBL_PRM_DB_TABLE_NAME = "PrmTbl"

    @ Path of the table file loaded at initialization
    constant TBL_PRM_DB_TABLE_FILE = "/cf/prm_tbl.tbl"

    @ Number of parameter slots in the table
    constant TBL_PRM_DB_SLOT_CAPACITY = 25

    @ Largest serialized parameter value, in bytes, a slot holds
    constant TBL_PRM_DB_SLOT_VALUE_SIZE = FW_PARAM_BUFFER_MAX_SIZE
}
