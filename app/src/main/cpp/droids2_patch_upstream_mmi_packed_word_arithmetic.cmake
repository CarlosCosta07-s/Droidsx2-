# Route the packed word HI/LO arithmetic family through the Droidsx2 MMI ALU.
# GPR and HI/LO storage remain authoritative in the runtime; this patch replaces
# the instruction semantics and preserves the two 32-bit lane mappings.
set(_droids2_upstream_mmi "${DROIDS2_ARMSX2_ROOT}/pcsx2/MMI.cpp")
if(NOT EXISTS "${_droids2_upstream_mmi}")
    message(FATAL_ERROR "Droidsx2 packed-word MMI migration: MMI.cpp was not found.")
endif()

file(READ "${_droids2_upstream_mmi}" _droids2_mmi_source)
string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_QFSRV_MIGRATION_V1" _droids2_qfsrv_marker)
if(_droids2_qfsrv_marker EQUAL -1)
    message(FATAL_ERROR "Droidsx2 packed-word migration requires the QFSRV stage.")
endif()

string(FIND "${_droids2_mmi_source}"
    "DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1" _droids2_packed_word_marker)
if(NOT _droids2_packed_word_marker EQUAL -1)
    message(STATUS "Droidsx2 packed-word MMI migration V1 already applied.")
    return()
endif()

function(_droidsx2_replace_mmi_packed_word SOURCE_VARIABLE START_ANCHOR NEW_FUNCTION LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_ANCHOR}" _start)
    if(_start EQUAL -1)
        message(FATAL_ERROR "Droidsx2 packed-word MMI migration: pinned ${LABEL} start changed.")
    endif()
    string(SUBSTRING "${_source}" ${_start} -1 _function_tail)
    string(FIND "${_function_tail}" "\n}" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 packed-word MMI migration: pinned ${LABEL} end changed.")
    endif()
    math(EXPR _after_position "${_start} + ${_relative_end} + 2")
    string(SUBSTRING "${_source}" 0 ${_start} _before)
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${NEW_FUNCTION}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[static __fi void _PMADDW(int dd, int ss)]=]
    [=[static __fi void _PMADDW(int dd, int ss, const GPR_reg& rsSource,
                                const GPR_reg& rtSource,
                                std::uint32_t accumulatorLow,
                                std::uint32_t accumulatorHigh) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::multiplyAccumulateSignedWord(
        rsSource.UL[ss], rtSource.UL[ss], accumulatorLow, accumulatorHigh);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[dd] = result.gpr;
}]=]
    "PMADDW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PMADDW()]=]
    [=[void PMADDW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const std::uint32_t lo0 = cpuRegs.LO.UL[0];
    const std::uint32_t hi0 = cpuRegs.HI.UL[0];
    const std::uint32_t lo2 = cpuRegs.LO.UL[2];
    const std::uint32_t hi2 = cpuRegs.HI.UL[2];
    _PMADDW(0, 0, Rs, Rt, lo0, hi0);
    _PMADDW(1, 2, Rs, Rt, lo2, hi2);
}]=]
    "PMADDW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[__fi void  _PMSUBW(int dd, int ss)]=]
    [=[__fi void _PMSUBW(int dd, int ss, const GPR_reg& rsSource,
                         const GPR_reg& rtSource,
                         std::uint32_t accumulatorLow,
                         std::uint32_t accumulatorHigh) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::multiplySubtractSignedWord(
        rsSource.UL[ss], rtSource.UL[ss], accumulatorLow, accumulatorHigh);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[dd] = result.gpr;
}]=]
    "PMSUBW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PMSUBW()]=]
    [=[void PMSUBW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const std::uint32_t lo0 = cpuRegs.LO.UL[0];
    const std::uint32_t hi0 = cpuRegs.HI.UL[0];
    const std::uint32_t lo2 = cpuRegs.LO.UL[2];
    const std::uint32_t hi2 = cpuRegs.HI.UL[2];
    _PMSUBW(0, 0, Rs, Rt, lo0, hi0);
    _PMSUBW(1, 2, Rs, Rt, lo2, hi2);
}]=]
    "PMSUBW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[__fi void  _PMULTW(int dd, int ss)]=]
    [=[__fi void _PMULTW(int dd, int ss, const GPR_reg& rsSource,
                         const GPR_reg& rtSource) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::multiplySignedWord(
        rsSource.UL[ss], rtSource.UL[ss]);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[dd] = result.gpr;
}]=]
    "PMULTW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PMULTW()]=]
    [=[void PMULTW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    _PMULTW(0, 0, Rs, Rt);
    _PMULTW(1, 2, Rs, Rt);
}]=]
    "PMULTW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[__fi void  _PDIVW(int dd, int ss)]=]
    [=[__fi void _PDIVW(int dd, int ss, const GPR_reg& rsSource,
                        const GPR_reg& rtSource) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::divideSignedWord(
        rsSource.UL[ss], rtSource.UL[ss]);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
}]=]
    "PDIVW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PDIVW()]=]
    [=[void PDIVW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    _PDIVW(0, 0, Rs, Rt);
    _PDIVW(1, 2, Rs, Rt);
}]=]
    "PDIVW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[static __fi void _PMADDUW(int dd, int ss)]=]
    [=[static __fi void _PMADDUW(int dd, int ss, const GPR_reg& rsSource,
                                 const GPR_reg& rtSource,
                                 std::uint32_t accumulatorLow,
                                 std::uint32_t accumulatorHigh) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::multiplyAccumulateUnsignedWord(
        rsSource.UL[ss], rtSource.UL[ss], accumulatorLow, accumulatorHigh);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[dd] = result.gpr;
}]=]
    "PMADDUW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PMADDUW()]=]
    [=[void PMADDUW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    const std::uint32_t lo0 = cpuRegs.LO.UL[0];
    const std::uint32_t hi0 = cpuRegs.HI.UL[0];
    const std::uint32_t lo2 = cpuRegs.LO.UL[2];
    const std::uint32_t hi2 = cpuRegs.HI.UL[2];
    _PMADDUW(0, 0, Rs, Rt, lo0, hi0);
    _PMADDUW(1, 2, Rs, Rt, lo2, hi2);
}]=]
    "PMADDUW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[__fi void  _PMULTUW(int dd, int ss)]=]
    [=[__fi void _PMULTUW(int dd, int ss, const GPR_reg& rsSource,
                          const GPR_reg& rtSource) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::multiplyUnsignedWord(
        rsSource.UL[ss], rtSource.UL[ss]);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
    if (_Rd_) cpuRegs.GPR.r[_Rd_].UD[dd] = result.gpr;
}]=]
    "PMULTUW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PMULTUW()]=]
    [=[void PMULTUW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    _PMULTUW(0, 0, Rs, Rt);
    _PMULTUW(1, 2, Rs, Rt);
}]=]
    "PMULTUW handler")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[__fi void  _PDIVUW(int dd, int ss)]=]
    [=[__fi void _PDIVUW(int dd, int ss, const GPR_reg& rsSource,
                         const GPR_reg& rtSource) {
    const auto result = droidsx2::core::ps2::EeMmiAlu::divideUnsignedWord(
        rsSource.UL[ss], rtSource.UL[ss]);
    cpuRegs.LO.UD[dd] = result.lo;
    cpuRegs.HI.UD[dd] = result.hi;
}]=]
    "PDIVUW helper")

_droidsx2_replace_mmi_packed_word(
    _droids2_mmi_source
    [=[void PDIVUW()]=]
    [=[void PDIVUW() {
    GPR_reg Rs, Rt;
    Rs = cpuRegs.GPR.r[_Rs_];
    Rt = cpuRegs.GPR.r[_Rt_];
    _PDIVUW(0, 0, Rs, Rt);
    _PDIVUW(1, 2, Rs, Rt);
}]=]
    "PDIVUW handler")

string(REPLACE
    [=[// DROIDSX2_MMI_QFSRV_MIGRATION_V1]=]
    [=[// DROIDSX2_MMI_QFSRV_MIGRATION_V1
// DROIDSX2_MMI_PACKED_WORD_ARITHMETIC_MIGRATION_V1]=]
    _droids2_mmi_source "${_droids2_mmi_source}" _droids2_mmi_source)

file(WRITE "${_droids2_upstream_mmi}" "${_droids2_mmi_source}")
message(STATUS "Droidsx2 packed-word MMI migration V1 applied.")