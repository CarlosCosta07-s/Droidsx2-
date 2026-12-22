# Moves EE Count synchronization and the Count/Compare polling predicate
# into the Droidsx2 COP0 implementation. The host still dispatches cpuException.
set(_droids2_upstream_r5900 "${DROIDS2_ARMSX2_ROOT}/pcsx2/R5900.cpp")
if(NOT EXISTS "${_droids2_upstream_r5900}")
    message(FATAL_ERROR "Droidsx2 timer migration: upstream pcsx2/R5900.cpp was not found.")
endif()

file(READ "${_droids2_upstream_r5900}" _droids2_r5900_source)
string(FIND "${_droids2_r5900_source}" "DROIDSX2_EE_TIMER_MIGRATION_V1" _droids2_timer_marker)
if(NOT _droids2_timer_marker EQUAL -1)
    message(STATUS "Droidsx2 EE Count/Compare timer migration V1 already applied.")
    return()
endif()

set(_droids2_timer_start "static __fi void _cpuTestTIMR()")
string(FIND "${_droids2_r5900_source}" "${_droids2_timer_start}" _droids2_timer_start_position)
if(_droids2_timer_start_position EQUAL -1)
    message(FATAL_ERROR "Droidsx2 timer migration: _cpuTestTIMR() was not found. The pinned upstream source changed.")
endif()

string(SUBSTRING "${_droids2_r5900_source}" ${_droids2_timer_start_position} -1 _droids2_timer_tail)
string(FIND "${_droids2_timer_tail}" "\n}\n" _droids2_timer_end_relative)
if(_droids2_timer_end_relative EQUAL -1)
    message(FATAL_ERROR "Droidsx2 timer migration: _cpuTestTIMR() end marker was not found.")
endif()

string(SUBSTRING "${_droids2_r5900_source}" 0 ${_droids2_timer_start_position} _droids2_timer_before)
math(EXPR _droids2_timer_after_position
    "${_droids2_timer_start_position} + ${_droids2_timer_end_relative} + 3")
string(SUBSTRING "${_droids2_r5900_source}" ${_droids2_timer_after_position} -1 _droids2_timer_after)

set(_droids2_new_timer_poll [=[
extern "C" bool Droidsx2RuntimeUpdateTimerAndShouldInterrupt(
    u32* registers,
    u32* performanceRegisters,
    u64* eeCycles,
    u64* lastCop0Cycle,
    u64* lastPerformanceCycles);

// DROIDSX2_EE_TIMER_MIGRATION_V1
static __fi void _cpuTestTIMR()
{
    if (Droidsx2RuntimeUpdateTimerAndShouldInterrupt(
            cpuRegs.CP0.r,
            cpuRegs.PERF.r,
            &cpuRegs.cycle,
            &cpuRegs.lastCOP0Cycle,
            cpuRegs.lastPERFCycle))
    {
        Console.WriteLn(Color_Magenta, "timr intr: %x, %x",
            cpuRegs.CP0.n.Count, cpuRegs.CP0.n.Compare);
        cpuException(0x808000, cpuRegs.branch);
    }
}
]=])

set(_droids2_r5900_source
    "${_droids2_timer_before}${_droids2_new_timer_poll}${_droids2_timer_after}")
file(WRITE "${_droids2_upstream_r5900}" "${_droids2_r5900_source}")
message(STATUS "Droidsx2 EE Count/Compare timer polling migration V1 applied.")
