#include "droidsx2/core/ps2/ps2_system.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

namespace {
using namespace droidsx2::core::ps2;

constexpr std::uint32_t kDefaultInstructionLimit = 100'000U;

bool parseInstructionLimit(const char* text, std::uint32_t& value) {
    if (text == nullptr || *text == '\0' || *text == '-') {
        return false;
    }

    errno = 0;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        parsed == 0ULL ||
        parsed > Ps2System::kMaximumInstructionsPerCall ||
        parsed > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }

    value = static_cast<std::uint32_t>(parsed);
    return true;
}

const char* statusName(EeStepStatus status) {
    switch (status) {
    case EeStepStatus::Executed: return "executed";
    case EeStepStatus::Exception: return "exception";
    case EeStepStatus::BlockedByErrorLevel: return "blocked_by_erl";
    }
    return "unknown";
}

int printUsage(const char* executable) {
    std::cerr << "Usage: " << executable
              << " <bios-file> [instruction-limit]\n"
              << "Default limit: " << kDefaultInstructionLimit
              << "; maximum: " << Ps2System::kMaximumInstructionsPerCall << ".\n"
              << "The BIOS is read from the supplied path and is never copied into the repository.\n";
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    using namespace droidsx2::core::ps2;

    if (argc < 2 || argc > 3) {
        return printUsage(argv[0]);
    }

    std::uint32_t instructionLimit = kDefaultInstructionLimit;
    if (argc == 3 && !parseInstructionLimit(argv[2], instructionLimit)) {
        std::cerr << "Invalid instruction limit. Use a value from 1 to "
                  << Ps2System::kMaximumInstructionsPerCall << ".\n";
        return 2;
    }

    Ps2System system;
    std::string error;
    if (!system.initialize(argv[1], &error)) {
        std::cerr << "BIOS initialization failed: " << error << '\n';
        return 1;
    }

    EeInterpreter* interpreter = system.interpreter();
    EeMemoryBus* bus = system.memoryBus();
    EeCop0* cop0 = system.cop0();
    if (interpreter == nullptr || bus == nullptr || cop0 == nullptr) {
        std::cerr << "PS2 system initialization returned incomplete EE resources.\n";
        return 1;
    }

    std::cout << "index,pc,opcode,next_pc,delay_slot,status,memory_fault,exception_code,exception_vector\n";
    std::uint32_t executed = 0U;
    EeStepStatus finalStatus = EeStepStatus::Executed;
    bool stoppedOnStep = false;

    for (; executed < instructionLimit; ++executed) {
        const EeStepResult step = interpreter->step();
        // Keep this diagnostic path identical to the current runner's provisional
        // one-cycle-per-instruction timer advancement.
        bus->advanceCycles(1U);
        finalStatus = step.status;

        const std::uint32_t cause = cop0->readRegister(EeCop0::Cause);
        const std::uint32_t exceptionCode = (cause >> 2U) & 0x1FU;

        std::cout << std::dec << executed << ','
                  << "0x" << std::hex << std::setw(8) << std::setfill('0') << step.pcBefore << ','
                  << "0x" << std::setw(8) << step.instruction << ','
                  << "0x" << std::setw(8) << step.pcAfter << ','
                  << std::dec << (step.inBranchDelaySlot ? 1 : 0) << ','
                  << statusName(step.status) << ','
                  << static_cast<unsigned>(step.memoryFault) << ','
                  << exceptionCode << ','
                  << "0x" << std::hex << std::setw(8) << step.exception.vectorAddress
                  << '\n';

        if (step.status != EeStepStatus::Executed) {
            ++executed;
            stoppedOnStep = true;
            break;
        }
    }

    std::cout << "# stop="
              << (stoppedOnStep ? statusName(finalStatus) : "instruction_limit_reached")
              << " instructions=" << std::dec << executed
              << " pc=0x" << std::hex << std::setw(8) << std::setfill('0')
              << interpreter->state().pc << '\n';

    return stoppedOnStep ? 3 : 0;
}
