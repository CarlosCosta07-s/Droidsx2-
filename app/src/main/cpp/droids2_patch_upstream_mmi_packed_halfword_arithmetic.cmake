# Route the five packed-halfword arithmetic handlers through Droidsx2-owned ALU.
# Architectural register storage remains owned by the active runtime.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 packed-halfword migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1" _droids2_word_marker)
if(_droids2_word_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 packed-halfword migration requires packed-word stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PMADDH_MIGRATION_V1" _droids2_pmaddh_marker)
if(NOT _droids2_pmaddh_marker EQUAL -1)
    message(STATUS "Droidsx2 PMADDH MMI migration V1 already applied.")
    return()
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1" _droids2_halfword_marker)

function(_droids2_replace_mmi_halfword SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 packed-halfword migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 packed-halfword migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

function(_droids2_patch_pmaddh SOURCE_VARIABLE)
    set(_droids2_mmi_source "${${SOURCE_VARIABLE}}")
    _droids2_replace_mmi_halfword(
        _droids2_mmi_source
        [=[void PMADDH()]=]
        [=[void PMADDH() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint16_t rsLanes[8], rtLanes[8];
    std::uint32_t accumulatorLo[4], accumulatorHi[4];
    for (unsigned int lane = 0; lane < 8; ++lane) {
        rsLanes[lane] = Rs.US[lane];
        rtLanes[lane] = Rt.US[lane];
    }
    for (unsigned int lane = 0; lane < 4; ++lane) {
        accumulatorLo[lane] = cpuRegs.LO.UL[lane];
        accumulatorHi[lane] = cpuRegs.HI.UL[lane];
    }
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::addPackedHalfwordProducts(
            accumulatorLo, accumulatorHi, rsLanes, rtLanes);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.lo[lane];
        cpuRegs.HI.UL[lane] = result.hi[lane];
    }
    if (_Rd_) {
        cpuRegs.GPR.r[_Rd_].UL[0] = result.gpr[0];
        cpuRegs.GPR.r[_Rd_].UL[1] = result.gpr[1];
        cpuRegs.GPR.r[_Rd_].UL[2] = result.gpr[2];
        cpuRegs.GPR.r[_Rd_].UL[3] = result.gpr[3];
    }
}]=]
        "PMADDH")
    set(${SOURCE_VARIABLE} "${_droids2_mmi_source}" PARENT_SCOPE)
endfunction()

if(NOT _droids2_halfword_marker EQUAL -1)
    # Upgrade build trees already patched by V1 without re-running the
    # five existing handler replacements whose old bodies are no longer present.
    _droids2_patch_pmaddh(_droids2_mmi_source)
    string(REPLACE
        [=[DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1]=]
        [=[DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1
// DROIDSX2_MMI_PMADDH_MIGRATION_V1]=]
        _droids2_mmi_source "${_droids2_mmi_source}")
    file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
    message(STATUS "Droidsx2 PMADDH MMI migration V1 applied to an existing V1 build tree.")
    return()
endif()


_droids2_patch_pmaddh(_droids2_mmi_source)

_droids2_replace_mmi_halfword(
    _droids2_mmi_source
    [=[void PMSUBH()]=]
    [=[void PMSUBH() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint16_t rsLanes[8], rtLanes[8];
    std::uint32_t accumulatorLo[4], accumulatorHi[4];
    for (unsigned int lane = 0; lane < 8; ++lane) {
        rsLanes[lane] = Rs.US[lane];
        rtLanes[lane] = Rt.US[lane];
    }
    for (unsigned int lane = 0; lane < 4; ++lane) {
        accumulatorLo[lane] = cpuRegs.LO.UL[lane];
        accumulatorHi[lane] = cpuRegs.HI.UL[lane];
    }
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::subtractPackedHalfwordProducts(
            accumulatorLo, accumulatorHi, rsLanes, rtLanes);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.lo[lane];
        cpuRegs.HI.UL[lane] = result.hi[lane];
    }
    if (_Rd_) {
        cpuRegs.GPR.r[_Rd_].UL[0] = result.gpr[0];
        cpuRegs.GPR.r[_Rd_].UL[1] = result.gpr[1];
        cpuRegs.GPR.r[_Rd_].UL[2] = result.gpr[2];
        cpuRegs.GPR.r[_Rd_].UL[3] = result.gpr[3];
    }
}]=]
    "PMSUBH")

_droids2_replace_mmi_halfword(
    _droids2_mmi_source
    [=[void PMULTH()]=]
    [=[void PMULTH() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint16_t rsLanes[8], rtLanes[8];
    for (unsigned int lane = 0; lane < 8; ++lane) {
        rsLanes[lane] = Rs.US[lane];
        rtLanes[lane] = Rt.US[lane];
    }
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::multiplyPackedHalfwords(rsLanes, rtLanes);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.lo[lane];
        cpuRegs.HI.UL[lane] = result.hi[lane];
    }
    if (_Rd_) {
        cpuRegs.GPR.r[_Rd_].UL[0] = result.gpr[0];
        cpuRegs.GPR.r[_Rd_].UL[1] = result.gpr[1];
        cpuRegs.GPR.r[_Rd_].UL[2] = result.gpr[2];
        cpuRegs.GPR.r[_Rd_].UL[3] = result.gpr[3];
    }
}]=]
    "PMULTH")

_droids2_replace_mmi_halfword(
    _droids2_mmi_source
    [=[void PHMADH()]=]
    [=[void PHMADH() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint16_t rsLanes[8], rtLanes[8];
    for (unsigned int lane = 0; lane < 8; ++lane) {
        rsLanes[lane] = Rs.US[lane];
        rtLanes[lane] = Rt.US[lane];
    }
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::pairedHalfwordMultiply(
            rsLanes, rtLanes, false);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.lo[lane];
        cpuRegs.HI.UL[lane] = result.hi[lane];
    }
    if (_Rd_) {
        cpuRegs.GPR.r[_Rd_].UL[0] = result.gpr[0];
        cpuRegs.GPR.r[_Rd_].UL[1] = result.gpr[1];
        cpuRegs.GPR.r[_Rd_].UL[2] = result.gpr[2];
        cpuRegs.GPR.r[_Rd_].UL[3] = result.gpr[3];
    }
}]=]
    "PHMADH")

_droids2_replace_mmi_halfword(
    _droids2_mmi_source
    [=[void PHMSBH()]=]
    [=[void PHMSBH() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint16_t rsLanes[8], rtLanes[8];
    for (unsigned int lane = 0; lane < 8; ++lane) {
        rsLanes[lane] = Rs.US[lane];
        rtLanes[lane] = Rt.US[lane];
    }
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::pairedHalfwordMultiply(
            rsLanes, rtLanes, true);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.lo[lane];
        cpuRegs.HI.UL[lane] = result.hi[lane];
    }
    if (_Rd_) {
        cpuRegs.GPR.r[_Rd_].UL[0] = result.gpr[0];
        cpuRegs.GPR.r[_Rd_].UL[1] = result.gpr[1];
        cpuRegs.GPR.r[_Rd_].UL[2] = result.gpr[2];
        cpuRegs.GPR.r[_Rd_].UL[3] = result.gpr[3];
    }
}]=]
    "PHMSBH")

_droids2_replace_mmi_halfword(
    _droids2_mmi_source
    [=[void PDIVBW()]=]
    [=[void PDIVBW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    std::uint32_t dividends[4];
    for (unsigned int lane = 0; lane < 4; ++lane)
        dividends[lane] = Rs.UL[lane];
    const auto result =
        droidsx2::core::ps2::EeMmiAlu::dividePackedWordsByHalfword(
            dividends, Rt.US[0]);
    for (unsigned int lane = 0; lane < 4; ++lane) {
        cpuRegs.LO.UL[lane] = result.quotient[lane];
        cpuRegs.HI.UL[lane] = result.remainder[lane];
    }
}]=]
    "PDIVBW")

string(REPLACE
    [=[DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1]=]
    [=[DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1
// DROIDSX2_MMI_PACKED_HALFWORD_ARITHMETIC_MIGRATION_V1
// DROIDSX2_MMI_PMADDH_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}")

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 packed-halfword MMI migration V1 and PMADDH V1 applied.")
