# Route ARM64 MMI lane families through the Droidsx2-owned vector ALU.
# One NEON invocation handles the complete 128-bit source pair. The original
# per-lane handlers remain in place as the fallback on non-AArch64 targets.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 ARM64 MMI vector dispatch: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}" "DROIDSX2_MMI_ARM64_VECTOR_DISPATCH_V1" _droids2_vector_marker)
if(NOT _droids2_vector_marker EQUAL -1)
    message(STATUS "Droidsx2 ARM64 MMI vector dispatch V1 already applied.")
    return()
endif()

set(_droids2_mmi_common_include [=[#include "Common.h"]=])
string(FIND "${_droids2_mmi_source}" "${_droids2_mmi_common_include}" _droids2_common_include_position)
if(_droids2_common_include_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 ARM64 MMI vector dispatch: Common.h include anchor changed.")
endif()
set(_droids2_mmi_common_include_new [=[#include "Common.h"
#include "droidsx2/core/ps2/ee_mmi_alu_arm64.hpp"

// DROIDSX2_MMI_ARM64_VECTOR_DISPATCH_V1]=])
string(REPLACE "${_droids2_mmi_common_include}" "${_droids2_mmi_common_include_new}"
    _droids2_mmi_source "${_droids2_mmi_source}")

set(_droids2_mmi_namespace_anchor [=[namespace MMI {]=])
string(FIND "${_droids2_mmi_source}" "${_droids2_mmi_namespace_anchor}" _droids2_mmi_namespace_position)
if(_droids2_mmi_namespace_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 ARM64 MMI vector dispatch: MMI namespace anchor changed.")
endif()
set(_droids2_mmi_namespace_new [=[namespace MMI {
#if defined(__aarch64__)
static __fi bool _DROIDSX2_MMI0_FAST(std::uint32_t subOpcode)
{
    GPR_reg rsSource, rtSource;
    rsSource = cpuRegs.GPR.r[_Rs_];
    rtSource = cpuRegs.GPR.r[_Rt_];
    const droidsx2::core::ps2::EeGpr128 rs{rsSource.UD[0], rsSource.UD[1]};
    const droidsx2::core::ps2::EeGpr128 rt{rtSource.UD[0], rtSource.UD[1]};
    droidsx2::core::ps2::EeGpr128 result{};
    if (!droidsx2::core::ps2::EeMmiAluArm64::executeMmi0Packed(rs, rt, subOpcode, result))
        return false;
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
    return true;
}

static __fi bool _DROIDSX2_MMI1_FAST(std::uint32_t subOpcode)
{
    GPR_reg rsSource, rtSource;
    rsSource = cpuRegs.GPR.r[_Rs_];
    rtSource = cpuRegs.GPR.r[_Rt_];
    const droidsx2::core::ps2::EeGpr128 rs{rsSource.UD[0], rsSource.UD[1]};
    const droidsx2::core::ps2::EeGpr128 rt{rtSource.UD[0], rtSource.UD[1]};
    droidsx2::core::ps2::EeGpr128 result{};
    if (subOpcode == 16U)
        result = droidsx2::core::ps2::EeMmiAluArm64::addUnsignedSaturatingWords(rs, rt);
    else if (!droidsx2::core::ps2::EeMmiAluArm64::executeMmi1Packed(rs, rt, subOpcode, result))
        return false;
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
    return true;
}

static __fi bool _DROIDSX2_MMI_LOGICAL_FAST(std::uint32_t operation)
{
    GPR_reg rsSource, rtSource;
    rsSource = cpuRegs.GPR.r[_Rs_];
    rtSource = cpuRegs.GPR.r[_Rt_];
    const droidsx2::core::ps2::EeGpr128 rs{rsSource.UD[0], rsSource.UD[1]};
    const droidsx2::core::ps2::EeGpr128 rt{rtSource.UD[0], rtSource.UD[1]};
    droidsx2::core::ps2::EeGpr128 result{};
    if (!droidsx2::core::ps2::EeMmiAluArm64::executeLogical(rs, rt, operation, result))
        return false;
    cpuRegs.GPR.r[_Rd_].UD[0] = result.low;
    cpuRegs.GPR.r[_Rd_].UD[1] = result.high;
    return true;
}
#endif]=])
string(REPLACE
    [=[namespace MMI {]=]
    "${_droids2_mmi_namespace_new}"
    _droids2_mmi_source "${_droids2_mmi_source}")

function(_droids2_build_mmi_vector_handler OUTPUT HANDLER FAMILY SUBOP LEGACY_CODE)
    if(FAMILY STREQUAL "MMI0")
        set(_fast_call "if (_DROIDSX2_MMI0_FAST(${SUBOP})) return;")
    elseif(FAMILY STREQUAL "MMI1")
        set(_fast_call "if (_DROIDSX2_MMI1_FAST(${SUBOP})) return;")
    elseif(FAMILY STREQUAL "LOGICAL")
        set(_fast_call "if (_DROIDSX2_MMI_LOGICAL_FAST(${SUBOP})) return;")
    else()
        message(FATAL_ERROR "Unknown MMI vector handler family: ${FAMILY}")
    endif()
    string(CONCAT _replacement
        "void ${HANDLER}() {\n"
        "    if (!_Rd_) return;\n"
        "#if defined(__aarch64__)\n"
        "    ${_fast_call}\n"
        "#endif\n"
        "    ${LEGACY_CODE}\n"
        "}")
    set(${OUTPUT} "${_replacement}" PARENT_SCOPE)
endfunction()

function(_droidsx2_replace_mmi_vector_handler SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 ARM64 MMI vector dispatch: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 ARM64 MMI vector dispatch: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDW" "MMI0" "0U" [=[_PADDW(0); _PADDW(1); _PADDW(2); _PADDW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDW()]=] "${_droids2_new_handler}" "PADDW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBW" "MMI0" "1U" [=[_PSUBW(0); _PSUBW(1); _PSUBW(2); _PSUBW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBW()]=] "${_droids2_new_handler}" "PSUBW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCGTW" "MMI0" "2U" [=[_PCGTW(0); _PCGTW(1); _PCGTW(2); _PCGTW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCGTW()]=] "${_droids2_new_handler}" "PCGTW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PMAXW" "MMI0" "3U" [=[_PMAXW(0); _PMAXW(1); _PMAXW(2); _PMAXW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PMAXW()]=] "${_droids2_new_handler}" "PMAXW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDH" "MMI0" "4U" [=[_PADDH(0); _PADDH(1); _PADDH(2); _PADDH(3); _PADDH(4); _PADDH(5); _PADDH(6); _PADDH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDH()]=] "${_droids2_new_handler}" "PADDH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBH" "MMI0" "5U" [=[_PSUBH(0); _PSUBH(1); _PSUBH(2); _PSUBH(3); _PSUBH(4); _PSUBH(5); _PSUBH(6); _PSUBH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBH()]=] "${_droids2_new_handler}" "PSUBH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCGTH" "MMI0" "6U" [=[_PCGTH(0); _PCGTH(1); _PCGTH(2); _PCGTH(3); _PCGTH(4); _PCGTH(5); _PCGTH(6); _PCGTH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCGTH()]=] "${_droids2_new_handler}" "PCGTH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PMAXH" "MMI0" "7U" [=[_PMAXH(0); _PMAXH(1); _PMAXH(2); _PMAXH(3); _PMAXH(4); _PMAXH(5); _PMAXH(6); _PMAXH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PMAXH()]=] "${_droids2_new_handler}" "PMAXH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDB" "MMI0" "8U" [=[for (int i = 0; i < 16; ++i) _PADDB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDB()]=] "${_droids2_new_handler}" "PADDB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBB" "MMI0" "9U" [=[for (int i = 0; i < 16; ++i) _PSUBB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBB()]=] "${_droids2_new_handler}" "PSUBB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCGTB" "MMI0" "10U" [=[for (int i = 0; i < 16; ++i) _PCGTB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCGTB()]=] "${_droids2_new_handler}" "PCGTB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDSW" "MMI0" "16U" [=[_PADDSW(0); _PADDSW(1); _PADDSW(2); _PADDSW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDSW()]=] "${_droids2_new_handler}" "PADDSW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBSW" "MMI0" "17U" [=[_PSUBSW(0); _PSUBSW(1); _PSUBSW(2); _PSUBSW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBSW()]=] "${_droids2_new_handler}" "PSUBSW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDSH" "MMI0" "20U" [=[_PADDSH(0); _PADDSH(1); _PADDSH(2); _PADDSH(3); _PADDSH(4); _PADDSH(5); _PADDSH(6); _PADDSH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDSH()]=] "${_droids2_new_handler}" "PADDSH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBSH" "MMI0" "21U" [=[_PSUBSH(0); _PSUBSH(1); _PSUBSH(2); _PSUBSH(3); _PSUBSH(4); _PSUBSH(5); _PSUBSH(6); _PSUBSH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBSH()]=] "${_droids2_new_handler}" "PSUBSH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDSB" "MMI0" "24U" [=[for (int i = 0; i < 16; ++i) _PADDSB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDSB()]=] "${_droids2_new_handler}" "PADDSB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBSB" "MMI0" "25U" [=[for (int i = 0; i < 16; ++i) _PSUBSB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBSB()]=] "${_droids2_new_handler}" "PSUBSB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PABSW" "MMI1" "1U" [=[_PABSW(0); _PABSW(1); _PABSW(2); _PABSW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PABSW()]=] "${_droids2_new_handler}" "PABSW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCEQW" "MMI1" "2U" [=[_PCEQW(0); _PCEQW(1); _PCEQW(2); _PCEQW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCEQW()]=] "${_droids2_new_handler}" "PCEQW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PMINW" "MMI1" "3U" [=[_PMINW(0); _PMINW(1); _PMINW(2); _PMINW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PMINW()]=] "${_droids2_new_handler}" "PMINW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADSBH" "MMI1" "4U" [=[_PSUBH(0); _PSUBH(1); _PSUBH(2); _PSUBH(3); _PADDH(4); _PADDH(5); _PADDH(6); _PADDH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADSBH()]=] "${_droids2_new_handler}" "PADSBH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PABSH" "MMI1" "5U" [=[_PABSH(0); _PABSH(1); _PABSH(2); _PABSH(3); _PABSH(4); _PABSH(5); _PABSH(6); _PABSH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PABSH()]=] "${_droids2_new_handler}" "PABSH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCEQH" "MMI1" "6U" [=[_PCEQH(0); _PCEQH(1); _PCEQH(2); _PCEQH(3); _PCEQH(4); _PCEQH(5); _PCEQH(6); _PCEQH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCEQH()]=] "${_droids2_new_handler}" "PCEQH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PMINH" "MMI1" "7U" [=[_PMINH(0); _PMINH(1); _PMINH(2); _PMINH(3); _PMINH(4); _PMINH(5); _PMINH(6); _PMINH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PMINH()]=] "${_droids2_new_handler}" "PMINH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PCEQB" "MMI1" "10U" [=[for (int i = 0; i < 16; ++i) _PCEQB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PCEQB()]=] "${_droids2_new_handler}" "PCEQB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDUW" "MMI1" "16U" [=[_PADDUW(0); _PADDUW(1); _PADDUW(2); _PADDUW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDUW ()]=] "${_droids2_new_handler}" "PADDUW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBUW" "MMI1" "17U" [=[_PSUBUW(0); _PSUBUW(1); _PSUBUW(2); _PSUBUW(3);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBUW()]=] "${_droids2_new_handler}" "PSUBUW")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDUH" "MMI1" "20U" [=[_PADDUH(0); _PADDUH(1); _PADDUH(2); _PADDUH(3); _PADDUH(4); _PADDUH(5); _PADDUH(6); _PADDUH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDUH()]=] "${_droids2_new_handler}" "PADDUH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBUH" "MMI1" "21U" [=[_PSUBUH(0); _PSUBUH(1); _PSUBUH(2); _PSUBUH(3); _PSUBUH(4); _PSUBUH(5); _PSUBUH(6); _PSUBUH(7);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBUH()]=] "${_droids2_new_handler}" "PSUBUH")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PADDUB" "MMI1" "24U" [=[for (int i = 0; i < 16; ++i) _PADDUB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PADDUB()]=] "${_droids2_new_handler}" "PADDUB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PSUBUB" "MMI1" "25U" [=[for (int i = 0; i < 16; ++i) _PSUBUB(i);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PSUBUB()]=] "${_droids2_new_handler}" "PSUBUB")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PAND" "LOGICAL" "18U" [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] & cpuRegs.GPR.r[_Rt_].UD[0];
cpuRegs.GPR.r[_Rd_].UD[1] = cpuRegs.GPR.r[_Rs_].UD[1] & cpuRegs.GPR.r[_Rt_].UD[1];]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PAND()]=] "${_droids2_new_handler}" "PAND")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PXOR" "LOGICAL" "19U" [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] ^ cpuRegs.GPR.r[_Rt_].UD[0];
cpuRegs.GPR.r[_Rd_].UD[1] = cpuRegs.GPR.r[_Rs_].UD[1] ^ cpuRegs.GPR.r[_Rt_].UD[1];]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PXOR()]=] "${_droids2_new_handler}" "PXOR")

_droids2_build_mmi_vector_handler(_droids2_new_handler "PNOR" "LOGICAL" "20U" [=[cpuRegs.GPR.r[_Rd_].UD[0] = ~(cpuRegs.GPR.r[_Rs_].UD[0] | cpuRegs.GPR.r[_Rt_].UD[0]);
cpuRegs.GPR.r[_Rd_].UD[1] = ~(cpuRegs.GPR.r[_Rs_].UD[1] | cpuRegs.GPR.r[_Rt_].UD[1]);]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void PNOR ()]=] "${_droids2_new_handler}" "PNOR")

_droids2_build_mmi_vector_handler(_droids2_new_handler "POR" "LOGICAL" "21U" [=[cpuRegs.GPR.r[_Rd_].UD[0] = cpuRegs.GPR.r[_Rs_].UD[0] | cpuRegs.GPR.r[_Rt_].UD[0];
cpuRegs.GPR.r[_Rd_].UD[1] = cpuRegs.GPR.r[_Rs_].UD[1] | cpuRegs.GPR.r[_Rt_].UD[1];]=])
_droidsx2_replace_mmi_vector_handler(_droids2_mmi_source [=[void POR()]=] "${_droids2_new_handler}" "POR")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 ARM64 MMI vector dispatch V1 applied.")
