#include "droidsx2/core/ps2/ps2_system.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>
#include <vector>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\\n';
    }
}

class SyntheticBios final {
public:
    SyntheticBios() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
            ("droidsx2-system-bios-" + std::to_string(stamp) + ".bin");

        std::vector<std::uint8_t> bytes(
            droidsx2::core::ps2::EeMemory::kBiosSize, 0U);
        const std::array<std::uint32_t, 4> program = {
            // addiu t0, zero, 39
            (0x09U << 26U) | (8U << 16U) | 39U,
            // addiu t1, t0, 1
            (0x09U << 26U) | (8U << 21U) | (9U << 16U) | 1U,
            // mtc0 t1, Wired (rd=6)
            (0x10U << 26U) | (0x04U << 21U) | (9U << 16U) | (6U << 11U),
            // mfc0 t2, Random (rd=1)
            (0x10U << 26U) | (10U << 16U) | (1U << 11U)
        };

        for (std::size_t i = 0U; i < program.size(); ++i) {
            const std::uint32_t word = program[i];
            const std::size_t offset = i * 4U;
            bytes[offset] = static_cast<std::uint8_t>(word);
            bytes[offset + 1U] = static_cast<std::uint8_t>(word >> 8U);
            bytes[offset + 2U] = static_cast<std::uint8_t>(word >> 16U);
            bytes[offset + 3U] = static_cast<std::uint8_t>(word >> 24U);
        }

        std::ofstream output(path_, std::ios::binary | std::ios::trunc);
        if (!output || !output.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()))) {
            throw std::runtime_error("could not create synthetic BIOS image");
        }
    }

    ~SyntheticBios() {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }

    std::string path() const { return path_.string(); }

private:
    std::filesystem::path path_;
};

void testPs2SystemBootsSyntheticBiosAndRunsEeCop0Sequence() {
    using namespace droidsx2::core::ps2;
    SyntheticBios bios;
    Ps2System system;
    std::string error;

    const bool initialized = system.initialize(bios.path(), &error);
    check(initialized,
          "Ps2System initializes its EE/IOP resources from a valid BIOS image");
    if (!initialized) return;
    check(error.empty(), "successful Ps2System initialization clears the error string");
    check(system.isInitialized() && system.hasBios(),
          "initialized system owns one BIOS-backed machine state");
    check(system.interpreter() != nullptr && system.cop0() != nullptr &&
              system.memoryBus() != nullptr && system.iopInterpreter() != nullptr,
          "EE, COP0, memory bus and IOP resources share the Ps2System lifetime");

    const auto initialPc = system.interpreter()->state().pc;
    check(initialPc == 0xBFC00000U,
          "EE interpreter starts at the R5900 reset vector");

    const EeRunResult invalid = system.runInstructions(0U);
    check(invalid.reason == EeRunStopReason::InvalidInstructionLimit &&
              system.interpreter()->state().pc == initialPc,
          "invalid instruction limits do not mutate the machine state");

    const EeRunResult result = system.runInstructions(4U);
    check(result.reason == EeRunStopReason::InstructionLimitReached &&
              result.executedInstructions == 4U,
          "system runner retires the requested BIOS instructions");
    check(result.startPc == 0xBFC00000U && result.endPc == 0xBFC00010U,
          "system runner advances the EE PC by four retired instructions");
    check(result.recentTraceCount == 4U &&
              result.recentTrace[0].pc == 0xBFC00000U &&
              result.recentTrace[3].pc == 0xBFC0000CU,
          "system trace retains the instruction order from the BIOS reset vector");

    check(system.interpreter()->state().gpr[8].low == 39U &&
              system.interpreter()->state().gpr[9].low == 40U,
          "R5900 arithmetic results persist in the single system-owned EE state");
    check(system.cop0()->readRegister(EeCop0::Wired) == 40U &&
              system.cop0()->readRegister(EeCop0::Random) == 47U,
          "executed MTC0 Wired resets the system-owned Random register");
    check(system.interpreter()->state().gpr[10].low == 47U,
          "executed MFC0 Random reads the same COP0 state modified by MTC0");

    system.shutdown();
    check(!system.isInitialized() && system.interpreter() == nullptr &&
              system.cop0() == nullptr && system.memoryBus() == nullptr,
          "shutdown destroys the linked EE/COP0/bus state in dependency order");

    const EeRunResult stopped = system.runInstructions(1U);
    check(stopped.reason == EeRunStopReason::SystemNotInitialized,
          "instruction execution is rejected after shutdown");
}

void testPs2SystemInitializationFailureLeavesNoPartialMachine() {
    using namespace droidsx2::core::ps2;
    Ps2System system;
    std::string error;
    check(!system.initialize(
              (std::filesystem::temp_directory_path() /
               "droidsx2-missing-bios-image.bin").string(), &error),
          "system rejects a missing BIOS image");
    check(!system.isInitialized() && system.interpreter() == nullptr &&
              system.cop0() == nullptr && system.memoryBus() == nullptr,
          "failed BIOS initialization does not leave partially owned devices");
    check(!error.empty(), "failed BIOS initialization provides a diagnostic");
}

} // namespace

int main() {
    testPs2SystemBootsSyntheticBiosAndRunsEeCop0Sequence();
    testPs2SystemInitializationFailureLeavesNoPartialMachine();

    if (failures != 0) {
        std::cerr << failures << " PS2 system test(s) failed.\\n";
        return 1;
    }
    std::cout << "All Droidsx2 PS2 system tests passed.\\n";
    return 0;
}
