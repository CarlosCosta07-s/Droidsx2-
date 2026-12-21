#include "droidsx2/core/ps2/ee_cop0.hpp"

#include <cstdint>

namespace {
droidsx2::core::ps2::EeCop0 g_runtimeCop0;
}

extern "C" bool Droidsx2RuntimeBindCop0(
    std::uint32_t* registers,
    std::uint32_t* performanceRegisters,
    std::uint64_t* eeCycles,
    std::uint64_t* lastCop0Cycle,
    std::uint64_t* lastPerformanceCycles) {
    return g_runtimeCop0.bindExternalState(
        registers,
        droidsx2::core::ps2::EeCop0::kRegisterCount,
        performanceRegisters,
        4U,
        eeCycles,
        lastCop0Cycle,
        lastPerformanceCycles);
}

extern "C" std::uint32_t Droidsx2RuntimeReadCop0(std::uint32_t index) {
    if (index >= droidsx2::core::ps2::EeCop0::kRegisterCount) {
        return 0U;
    }
    return g_runtimeCop0.readRegisterForCpu(static_cast<std::uint8_t>(index));
}

extern "C" std::uint32_t Droidsx2RuntimeReadPerformanceRegister(
    std::uint32_t selector) {
    return g_runtimeCop0.readPerformanceRegister(
        static_cast<std::uint8_t>(selector));
}

extern "C" bool Droidsx2RuntimeWriteCop0(
    std::uint32_t index, std::uint32_t value) {
    if (index >= droidsx2::core::ps2::EeCop0::kRegisterCount) {
        return false;
    }
    return g_runtimeCop0.writeRegister(
        static_cast<std::uint8_t>(index), value);
}

extern "C" bool Droidsx2RuntimeWritePerformanceRegister(
    std::uint32_t selector, std::uint32_t value) {
    return g_runtimeCop0.writePerformanceRegister(
        static_cast<std::uint8_t>(selector), value);
}

extern "C" void Droidsx2RuntimeUpdatePerformanceCounters() {
    g_runtimeCop0.updatePerformanceCountersForScheduler();
}
