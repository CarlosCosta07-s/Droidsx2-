# Routes the pure EE INTC/DMAC interrupt eligibility predicate through
# Droidsx2 while keeping event scheduling and device callbacks in the host.
set(_droids2_upstream_r5900 "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900}")
    message(FATAL_ERROR "Droidsx2 interrupt migration: upstream pcsx2/R5900.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900}" _droids2_r5900_source)
string(FIND "${_droids2_r5900_source}" "DROIDSX2_EE_INTERRUPT_MIGRATION_V1" _droids2_interrupt_marker)
if(NOT _droids2_interrupt_marker EQUAL -1)
    message(STATUS "Droidsx2 EE interrupt gate migration already applied.")
    return()
endif()

set(_droids2_interrupt_start "static bool cpuIntsEnabled(int Interrupt)")
string(FIND "${_droids2_r5900_source}" "${_droids2_interrupt_start}" _droids2_interrupt_start_position)
if(_droids2_interrupt_start_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 interrupt migration: cpuIntsEnabled() was not found. The pinned upstream source changed.")
endif()

string(SUBSTRING "${_droids2_r5900_source}" ${_droids2_interrupt_start_position} -1 _droids2_interrupt_tail)
string(FIND "${_droids2_interrupt_tail}" "\n}\n" _droids2_interrupt_end_relative)
if(_droids2_interrupt_end_relative EQUAL -1)
    message(FATAL_ERROR "Droidsx2 interrupt migration: cpuIntsEnabled() end marker was not found.")
endif()

string(SUBSTRING "${_droids2_r5900_source}" 0 ${_droids2_interrupt_start_position} _droids2_interrupt_before)
math(EXPR _droids2_interrupt_after_position
    "${_droids2_interrupt_start_position} + ${_droids2_interrupt_end_relative} + 3")
string(SUBSTRING "${_droids2_r5900_source}" ${_droids2_interrupt_after_position} -1 _droids2_interrupt_after)

set(_droids2_new_interrupt_gate [=[
// DROIDSX2_EE_INTERRUPT_MIGRATION_V1
extern "C" bool Droidsx2RuntimeExternalInterruptsEnabled(u32 status, u32 interruptMask);

static bool cpuIntsEnabled(int Interrupt)
{
    return Droidsx2RuntimeExternalInterruptsEnabled(
        cpuRegs.CP0.n.Status.val, static_cast<u32>(Interrupt));
}
]=])

set(_droids2_r5900_source
    "${_droids2_interrupt_before}${_droids2_new_interrupt_gate}${_droids2_interrupt_after}")
file(WRITE "${_droids2_upstream_r5900}" "${_droids2_r5900_source}")
message(STATUS "Droidsx2 EE external interrupt gate migration V1 applied to the pinned Android CPU source.")
