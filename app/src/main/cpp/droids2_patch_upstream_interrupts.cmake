# Routes pure EE INTC/DMAC pending-cause checks and interrupt eligibility
# through Droidsx2. MMIO reads, event scheduling and device callbacks stay host-owned.
set(_droids2_upstream_r5900 "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900}")
    message(FATAL_ERROR "Droidsx2 interrupt migration: upstream pcsx2/R5900.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900}" _droids2_r5900_source)
string(FIND "${_droids2_r5900_source}" "DROIDSX2_EE_INTERRUPT_MIGRATION_V2" _droids2_interrupt_marker)
if(NOT _droids2_interrupt_marker EQUAL -1)
    message(STATUS "Droidsx2 EE interrupt gate migration V2 already applied.")
    return()
endif()

function(_droids2_replace_r5900_function SOURCE_VARIABLE START_MARKER REPLACEMENT LABEL)
    set(_source "${${SOURCE_VARIABLE}}")
    string(FIND "${_source}" "${START_MARKER}" _start_position)
    if(_start_position EQUAL -1)
        message(FATAL_ERROR "Droidsx2 interrupt migration: ${LABEL} start marker was not found. The pinned upstream source changed.")
    endif()

    string(SUBSTRING "${_source}" ${_start_position} -1 _tail)
    string(FIND "${_tail}" "\n}\n" _relative_end)
    if(_relative_end EQUAL -1)
        message(FATAL_ERROR "Droidsx2 interrupt migration: ${LABEL} end marker was not found.")
    endif()

    string(SUBSTRING "${_source}" 0 ${_start_position} _before)
    math(EXPR _after_position "${_start_position} + ${_relative_end} + 3")
    string(SUBSTRING "${_source}" ${_after_position} -1 _after)
    set(_updated "${_before}${REPLACEMENT}${_after}")
    set(${SOURCE_VARIABLE} "${_updated}" PARENT_SCOPE)
endfunction()

set(_droids2_new_intc_dmac_pending [=[
extern "C" bool Droidsx2RuntimeExternalInterruptsEnabled(u32 status, u32 interruptMask);
extern "C" bool Droidsx2RuntimeHasIntcInterruptCause(u32 status, u32 mask);
extern "C" bool Droidsx2RuntimeHasDmacInterruptCause(u32 status, u32 mask);

// DROIDSX2_EE_INTERRUPT_MIGRATION_V2
static __fi bool cpuIntcDmacCausePending()
{
    const u32 intcStatus = psHu32(INTC_STAT);
    const u32 intcMask = psHu32(INTC_MASK);
    const u32 dmacStatus = psHu16(DMAC_STAT);
    const u32 dmacMask = psHu16(DMAC_STAT + 2);

    return Droidsx2RuntimeHasIntcInterruptCause(intcStatus, intcMask) ||
           Droidsx2RuntimeHasDmacInterruptCause(dmacStatus, dmacMask);
}
]=])
_droids2_replace_r5900_function(
    _droids2_r5900_source
    "static __fi bool cpuIntcDmacCausePending()"
    "${_droids2_new_intc_dmac_pending}"
    "cpuIntcDmacCausePending")

set(_droids2_new_interrupt_gate [=[
static bool cpuIntsEnabled(int Interrupt)
{
    return Droidsx2RuntimeExternalInterruptsEnabled(
        cpuRegs.CP0.n.Status.val, static_cast<u32>(Interrupt));
}
]=])
_droids2_replace_r5900_function(
    _droids2_r5900_source
    "static bool cpuIntsEnabled(int Interrupt)"
    "${_droids2_new_interrupt_gate}"
    "cpuIntsEnabled")

file(WRITE "${_droids2_upstream_r5900}" "${_droids2_r5900_source}")
message(STATUS "Droidsx2 EE INTC/DMAC pending-cause and interrupt eligibility migrations V2 applied.")
