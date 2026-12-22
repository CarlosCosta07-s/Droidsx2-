# Routes signed 32-bit EE overflow calculations through Droidsx2.
# The host still dispatches exceptions and preserves instruction-specific PC effects.
set(_droids2_upstream_r5900_opcode_impl
    "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900OpcodeImpl.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900_opcode_impl}")
    message(FATAL_ERROR "Droidsx2 signed 32-bit ALU migration: R5900OpcodeImpl.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900_opcode_impl}" _droids2_r5900_opcode_source)
string(FIND "${_droids2_r5900_opcode_source}"
    "DROIDSX2_EE_SIGNED32_ALU_MIGRATION_V1" _droids2_signed32_alu_marker)
if(NOT _droids2_signed32_alu_marker EQUAL -1)
    message(STATUS "Droidsx2 signed 32-bit R5900 ALU migration V1 already applied.")
    return()
endif()

function(_droids2_replace_signed32_alu_function SOURCE_VARIABLE START_MARKER REPLACEMENT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_MARKER}" _start_position)
    if(_start_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 signed 32-bit ALU migration: pinned ${LABEL} start marker was not found.")
    endif()

    string(SUBSTRING "${_source}" ${_start_position} -1 _tail)
    string(FIND "${_tail}" "\n}\n" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 signed 32-bit ALU migration: ${LABEL} end marker was not found.")
    endif()

    string(SUBSTRING "${_source}" 0 ${_start_position} _before)
    math(EXPR _after_position "${_start_position} + ${_relative_end} + 3")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${REPLACEMENT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

set(_droids2_new_add32_overflow [=[
static __fi bool _add32_Overflow(s32 x, s32 y, s64 &ret)
{
    const auto result = droidsx2::core::ps2::EeIntegerAlu::addSigned32(
        static_cast<u32>(x), static_cast<u32>(y));
    if (result.overflow)
    {
        cpuException(0x30, cpuRegs.branch);
        return true;
    }

    ret = static_cast<s64>(result.value);
    return false;
}
]=])
_droids2_replace_signed32_alu_function(
    _droids2_r5900_opcode_source
    "static __fi bool _add32_Overflow("
    "${_droids2_new_add32_overflow}"
    "_add32_Overflow")

set(_droids2_new_sub32_overflow [=[
static __fi bool _sub32_Overflow(s32 x, s32 y, s64& ret)
{
    const auto result = droidsx2::core::ps2::EeIntegerAlu::subtractSigned32(
        static_cast<u32>(x), static_cast<u32>(y));
    if (result.overflow)
    {
        cpuRegs.pc -= 4;
        cpuException(0x30, cpuRegs.branch);
        return true;
    }

    ret = static_cast<s64>(result.value);
    return false;
}
]=])
_droids2_replace_signed32_alu_function(
    _droids2_r5900_opcode_source
    "static __fi bool _sub32_Overflow("
    "${_droids2_new_sub32_overflow}"
    "_sub32_Overflow")

string(REPLACE
    "DROIDSX2_EE_SIGNED_ALU_MIGRATION_V1"
    "DROIDSX2_EE_SIGNED_ALU_MIGRATION_V1\n// DROIDSX2_EE_SIGNED32_ALU_MIGRATION_V1"
    _droids2_r5900_opcode_source
    "${_droids2_r5900_opcode_source}")

file(WRITE "${_droids2_upstream_r5900_opcode_impl}" "${_droids2_r5900_opcode_source}")
message(STATUS "Droidsx2 signed 32-bit R5900 ALU migration V1 applied.")
