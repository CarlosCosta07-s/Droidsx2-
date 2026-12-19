#include "droidsx2/core/ps2/iop_interpreter.hpp"

#include <cstdint>
#include <limits>

namespace droidsx2::core::ps2 {

namespace {
constexpr std::uint32_t kOpcodeMask = 0x3FU;
constexpr std::uint32_t kRegisterMask = 0x1FU;
constexpr std::uint32_t kStatusRegister = 12U;
constexpr std::uint32_t kCauseRegister = 13U;
constexpr std::uint32_t kEpcRegister = 14U;
constexpr std::uint32_t kBadVaddrRegister = 8U;
constexpr std::uint32_t kStatusBev = 1U << 22U;
constexpr std::uint32_t kStatusUserMode = 1U << 1U;
constexpr std::uint32_t kStatusInterruptEnable = 1U << 0U;
constexpr std::uint32_t kStatusInterruptMask2 = 1U << 10U;
constexpr std::uint32_t kCauseHardwareInterrupt2 = 1U << 10U;
constexpr std::uint32_t kCauseBranchDelay = 1U << 31U;
constexpr std::uint32_t kCauseExceptionMask = 0x7CU;
constexpr std::uint32_t kCauseSoftwareInterruptMask = 0x300U;
constexpr std::uint32_t kExceptionVectorBoot = 0xBFC00180U;
constexpr std::uint32_t kExceptionVectorGeneral = 0x80000080U;

constexpr std::int64_t signedValue32(std::uint32_t value) noexcept {
    return (value & 0x80000000U) != 0U
        ? static_cast<std::int64_t>(value) - 0x1'0000'0000LL
        : static_cast<std::int64_t>(value);
}

constexpr std::uint32_t signExtend16(std::uint16_t value) noexcept {
    return (value & 0x8000U) != 0U
        ? (0xFFFF0000U | static_cast<std::uint32_t>(value))
        : static_cast<std::uint32_t>(value);
}

constexpr std::uint32_t effectiveAddress(std::uint32_t base,
                                         std::uint16_t immediate) noexcept {
    return base + signExtend16(immediate);
}

constexpr std::uint32_t branchDestination(std::uint32_t pc,
                                          std::uint16_t immediate) noexcept {
    const std::int32_t signedImmediate =
        (immediate & 0x8000U) != 0U
            ? static_cast<std::int32_t>(immediate) - 0x10000
            : static_cast<std::int32_t>(immediate);
    return pc + 4U + static_cast<std::uint32_t>(signedImmediate * 4);
}

constexpr bool addOverflows(std::uint32_t lhs,
                            std::uint32_t rhs,
                            std::uint32_t result) noexcept {
    return ((~(lhs ^ rhs) & (lhs ^ result)) & 0x80000000U) != 0U;
}

constexpr bool subtractOverflows(std::uint32_t lhs,
                                 std::uint32_t rhs,
                                 std::uint32_t result) noexcept {
    return (((lhs ^ rhs) & (lhs ^ result)) & 0x80000000U) != 0U;
}

constexpr std::uint32_t kLwlMask[4] = {
    0x00FFFFFFU, 0x0000FFFFU, 0x000000FFU, 0x00000000U
};
constexpr std::uint32_t kLwrMask[4] = {
    0x00000000U, 0xFF000000U, 0xFFFF0000U, 0xFFFFFF00U
};
constexpr std::uint32_t kLwlShift[4] = {24U, 16U, 8U, 0U};
constexpr std::uint32_t kLwrShift[4] = {0U, 8U, 16U, 24U};
constexpr std::uint32_t kSwlMask[4] = {
    0xFFFFFF00U, 0xFFFF0000U, 0xFF000000U, 0x00000000U
};
constexpr std::uint32_t kSwrMask[4] = {
    0x00000000U, 0x000000FFU, 0x0000FFFFU, 0x00FFFFFFU
};
constexpr std::uint32_t kSwlShift[4] = {24U, 16U, 8U, 0U};
constexpr std::uint32_t kSwrShift[4] = {0U, 8U, 16U, 24U};

} // namespace

void IopInterpreter::reset() noexcept {
    state_ = IopCpuState{};
    state_.pc = 0xBFC00000U;
    state_.cop0[kStatusRegister] = kStatusBev;
}

IopStepResult IopInterpreter::raiseException(
    IopExceptionCode code,
    std::uint32_t instructionPc,
    bool inBranchDelaySlot,
    std::uint32_t instruction,
    std::uint32_t badAddress) noexcept {
    std::uint32_t& cause = state_.cop0[kCauseRegister];
    cause &= ~(kCauseBranchDelay | kCauseExceptionMask);
    cause |= static_cast<std::uint32_t>(code) << 2U;
    if (inBranchDelaySlot) cause |= kCauseBranchDelay;

    state_.cop0[kEpcRegister] =
        inBranchDelaySlot ? instructionPc - 4U : instructionPc;
    if (code == IopExceptionCode::AddressLoad ||
        code == IopExceptionCode::AddressStore) {
        state_.cop0[kBadVaddrRegister] = badAddress;
    }

    std::uint32_t& status = state_.cop0[kStatusRegister];
    status = (status & ~0x3FU) | ((status << 2U) & 0x3FU);
    state_.branchPending = false;
    state_.delayedLoadPending = false;
    state_.gpr[0] = 0U;
    state_.pc = (status & kStatusBev) != 0U
        ? kExceptionVectorBoot : kExceptionVectorGeneral;

    IopStepResult result{};
    result.status = IopStepStatus::Exception;
    result.pcBefore = instructionPc;
    result.pcAfter = state_.pc;
    result.instruction = instruction;
    result.inBranchDelaySlot = inBranchDelaySlot;
    result.exceptionCode = code;
    result.badAddress = badAddress;
    return result;
}

IopStepResult IopInterpreter::step() noexcept {
    const std::uint32_t instructionPc = state_.pc;
    const bool inDelaySlot = state_.branchPending;
    const std::uint32_t delayedBranchTarget = state_.branchTarget;
    const bool previousLoadPending = state_.delayedLoadPending;
    const std::uint8_t previousLoadRegister = state_.delayedLoadRegister;
    const std::uint32_t previousLoadValue = state_.delayedLoadValue;

    state_.branchPending = false;
    state_.delayedLoadPending = false;

    const bool iopInterruptPending = bus_.interruptPending();
    std::uint32_t& cause = state_.cop0[kCauseRegister];
    if (iopInterruptPending) {
        cause |= kCauseHardwareInterrupt2;
    } else {
        cause &= ~kCauseHardwareInterrupt2;
    }
    const std::uint32_t status = state_.cop0[kStatusRegister];
    if (iopInterruptPending &&
        (status & (kStatusInterruptEnable | kStatusInterruptMask2)) ==
            (kStatusInterruptEnable | kStatusInterruptMask2)) {
        return raiseException(IopExceptionCode::Interrupt,
                              instructionPc, inDelaySlot, 0U);
    }

    if ((instructionPc & 0x3U) != 0U) {
        return raiseException(IopExceptionCode::AddressLoad,
                              instructionPc, inDelaySlot, 0U, instructionPc);
    }
    if ((state_.cop0[kStatusRegister] & kStatusUserMode) != 0U &&
        instructionPc >= 0x80000000U) {
        return raiseException(IopExceptionCode::AddressLoad,
                              instructionPc, inDelaySlot, 0U, instructionPc);
    }

    std::uint32_t instruction = 0U;
    if (!bus_.read32(instructionPc, instruction)) {
        return raiseException(IopExceptionCode::InstructionBusError,
                              instructionPc, inDelaySlot, 0U, instructionPc);
    }

    const std::uint32_t opcode = instruction >> 26U;
    const std::uint32_t rs = (instruction >> 21U) & kRegisterMask;
    const std::uint32_t rt = (instruction >> 16U) & kRegisterMask;
    const std::uint32_t rd = (instruction >> 11U) & kRegisterMask;
    const std::uint32_t shift = (instruction >> 6U) & 0x1FU;
    const std::uint32_t function = instruction & kOpcodeMask;
    const std::uint16_t immediate = static_cast<std::uint16_t>(instruction);
    const std::uint32_t nextPc = instructionPc + 4U;
    const std::uint32_t rsValue = state_.gpr[rs];
    const std::uint32_t rtValue = state_.gpr[rt];

    bool nextLoadPending = false;
    std::uint8_t nextLoadRegister = 0U;
    std::uint32_t nextLoadValue = 0U;

    const auto writeGpr = [&](std::uint32_t index, std::uint32_t value) noexcept {
        if (index != 0U) state_.gpr[index] = value;
    };
    const auto scheduleLoad = [&](std::uint32_t index,
                                  std::uint32_t value) noexcept {
        nextLoadPending = true;
        nextLoadRegister = static_cast<std::uint8_t>(index);
        nextLoadValue = value;
    };
    const auto retire = [&]() noexcept {
        if (inDelaySlot) state_.pc = delayedBranchTarget;
        else state_.pc = nextPc;

        ++state_.instructionsExecuted;
        if (previousLoadPending && previousLoadRegister != 0U) {
            state_.gpr[previousLoadRegister] = previousLoadValue;
        }
        state_.delayedLoadPending = nextLoadPending;
        state_.delayedLoadRegister = nextLoadRegister;
        state_.delayedLoadValue = nextLoadValue;
        state_.gpr[0] = 0U;

        IopStepResult result{};
        result.status = IopStepStatus::Executed;
        result.pcBefore = instructionPc;
        result.pcAfter = state_.pc;
        result.instruction = instruction;
        result.inBranchDelaySlot = inDelaySlot;
        result.loadDelayHazard =
            previousLoadPending &&
            (previousLoadRegister == rs || previousLoadRegister == rt);
        return result;
    };
    const auto branch = [&](bool taken, std::uint32_t target) noexcept {
        if (inDelaySlot) {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, true, instruction);
        }
        state_.branchPending = true;
        state_.branchTarget = taken ? target : instructionPc + 8U;
        return retire();
    };
    const auto loadFailure = [&](std::uint32_t address) noexcept {
        return raiseException(IopExceptionCode::DataBusError,
                              instructionPc, inDelaySlot, instruction, address);
    };
    const auto storeFailure = [&](std::uint32_t address) noexcept {
        return raiseException(IopExceptionCode::DataBusError,
                              instructionPc, inDelaySlot, instruction, address);
    };
    const auto addressLoadFault = [&](std::uint32_t address) noexcept {
        return raiseException(IopExceptionCode::AddressLoad,
                              instructionPc, inDelaySlot, instruction, address);
    };
    const auto addressStoreFault = [&](std::uint32_t address) noexcept {
        return raiseException(IopExceptionCode::AddressStore,
                              instructionPc, inDelaySlot, instruction, address);
    };

    switch (opcode) {
    case 0x00U: {
        switch (function) {
        case 0x00U: // SLL
            writeGpr(rd, rtValue << shift);
            break;
        case 0x02U: // SRL
            writeGpr(rd, rtValue >> shift);
            break;
        case 0x03U: { // SRA
            const std::uint32_t shifted = rtValue >> shift;
            writeGpr(rd, shift == 0U || (rtValue & 0x80000000U) == 0U
                ? shifted : shifted | (0xFFFFFFFFU << (32U - shift)));
            break;
        }
        case 0x04U: // SLLV
            writeGpr(rd, rtValue << (rsValue & 0x1FU));
            break;
        case 0x06U: // SRLV
            writeGpr(rd, rtValue >> (rsValue & 0x1FU));
            break;
        case 0x07U: { // SRAV
            const std::uint32_t amount = rsValue & 0x1FU;
            const std::uint32_t shifted = rtValue >> amount;
            writeGpr(rd, amount == 0U || (rtValue & 0x80000000U) == 0U
                ? shifted : shifted | (0xFFFFFFFFU << (32U - amount)));
            break;
        }
        case 0x08U: // JR
            return branch(true, rsValue);
        case 0x09U: // JALR
            writeGpr(rd, instructionPc + 8U);
            return branch(true, rsValue);
        case 0x0CU: // SYSCALL
            return raiseException(IopExceptionCode::Syscall,
                                  instructionPc, inDelaySlot, instruction);
        case 0x0DU: // BREAK
            return raiseException(IopExceptionCode::Breakpoint,
                                  instructionPc, inDelaySlot, instruction);
        case 0x10U: // MFHI
            writeGpr(rd, state_.hi);
            break;
        case 0x11U: // MTHI
            state_.hi = rsValue;
            break;
        case 0x12U: // MFLO
            writeGpr(rd, state_.lo);
            break;
        case 0x13U: // MTLO
            state_.lo = rsValue;
            break;
        case 0x18U: {
            const std::int64_t product =
                signedValue32(rsValue) * signedValue32(rtValue);
            const std::uint64_t bits = static_cast<std::uint64_t>(product);
            state_.lo = static_cast<std::uint32_t>(bits);
            state_.hi = static_cast<std::uint32_t>(bits >> 32U);
            break;
        }
        case 0x19U: {
            const std::uint64_t product =
                static_cast<std::uint64_t>(rsValue) * rtValue;
            state_.lo = static_cast<std::uint32_t>(product);
            state_.hi = static_cast<std::uint32_t>(product >> 32U);
            break;
        }
        case 0x1AU: {
            const std::int64_t dividend = signedValue32(rsValue);
            const std::int64_t divisor = signedValue32(rtValue);
            if (divisor == 0) {
                state_.lo = dividend < 0 ? 1U : 0xFFFFFFFFU;
                state_.hi = rsValue;
            } else if (dividend == std::numeric_limits<std::int32_t>::min() &&
                       divisor == -1) {
                state_.lo = 0x80000000U;
                state_.hi = 0U;
            } else {
                state_.lo = static_cast<std::uint32_t>(dividend / divisor);
                state_.hi = static_cast<std::uint32_t>(dividend % divisor);
            }
            break;
        }
        case 0x1BU:
            if (rtValue == 0U) {
                state_.lo = 0xFFFFFFFFU;
                state_.hi = rsValue;
            } else {
                state_.lo = rsValue / rtValue;
                state_.hi = rsValue % rtValue;
            }
            break;
        case 0x20U: {
            const std::uint32_t value = rsValue + rtValue;
            if (addOverflows(rsValue, rtValue, value)) {
                return raiseException(IopExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(rd, value);
            break;
        }
        case 0x21U:
            writeGpr(rd, rsValue + rtValue);
            break;
        case 0x22U: {
            const std::uint32_t value = rsValue - rtValue;
            if (subtractOverflows(rsValue, rtValue, value)) {
                return raiseException(IopExceptionCode::Overflow,
                                      instructionPc, inDelaySlot, instruction);
            }
            writeGpr(rd, value);
            break;
        }
        case 0x23U:
            writeGpr(rd, rsValue - rtValue);
            break;
        case 0x24U:
            writeGpr(rd, rsValue & rtValue);
            break;
        case 0x25U:
            writeGpr(rd, rsValue | rtValue);
            break;
        case 0x26U:
            writeGpr(rd, rsValue ^ rtValue);
            break;
        case 0x27U:
            writeGpr(rd, ~(rsValue | rtValue));
            break;
        case 0x2AU:
            writeGpr(rd, signedValue32(rsValue) < signedValue32(rtValue) ? 1U : 0U);
            break;
        case 0x2BU:
            writeGpr(rd, rsValue < rtValue ? 1U : 0U);
            break;
        default:
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        break;
    }
    case 0x01U: {
        bool valid = true;
        bool taken = false;
        bool link = false;
        switch (rt) {
        case 0x00U: taken = signedValue32(rsValue) < 0; break;
        case 0x01U: taken = signedValue32(rsValue) >= 0; break;
        case 0x10U: taken = signedValue32(rsValue) < 0; link = true; break;
        case 0x11U: taken = signedValue32(rsValue) >= 0; link = true; break;
        default: valid = false; break;
        }
        if (!valid) {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        if (link && taken) writeGpr(31U, instructionPc + 8U);
        return branch(taken, branchDestination(instructionPc, immediate));
    }
    case 0x02U: {
        const std::uint32_t target =
            (nextPc & 0xF0000000U) | ((instruction & 0x03FFFFFFU) << 2U);
        return branch(true, target);
    }
    case 0x03U: {
        const std::uint32_t target =
            (nextPc & 0xF0000000U) | ((instruction & 0x03FFFFFFU) << 2U);
        writeGpr(31U, instructionPc + 8U);
        return branch(true, target);
    }
    case 0x04U:
        return branch(rsValue == rtValue,
                      branchDestination(instructionPc, immediate));
    case 0x05U:
        return branch(rsValue != rtValue,
                      branchDestination(instructionPc, immediate));
    case 0x06U:
        if (rt != 0U) {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        return branch(signedValue32(rsValue) <= 0,
                      branchDestination(instructionPc, immediate));
    case 0x07U:
        if (rt != 0U) {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        return branch(signedValue32(rsValue) > 0,
                      branchDestination(instructionPc, immediate));
    case 0x08U: {
        const std::int64_t signedImmediate =
            (immediate & 0x8000U) != 0U
                ? static_cast<std::int32_t>(immediate) - 0x10000
                : static_cast<std::int32_t>(immediate);
        const std::int64_t result = signedValue32(rsValue) + signedImmediate;
        if (result < std::numeric_limits<std::int32_t>::min() ||
            result > std::numeric_limits<std::int32_t>::max()) {
            return raiseException(IopExceptionCode::Overflow,
                                  instructionPc, inDelaySlot, instruction);
        }
        writeGpr(rt, static_cast<std::uint32_t>(result));
        break;
    }
    case 0x09U:
        writeGpr(rt, rsValue + signExtend16(immediate));
        break;
    case 0x0AU: {
        const std::int64_t signedImmediate =
            (immediate & 0x8000U) != 0U
                ? static_cast<std::int32_t>(immediate) - 0x10000
                : static_cast<std::int32_t>(immediate);
        writeGpr(rt, signedValue32(rsValue) < signedImmediate ? 1U : 0U);
        break;
    }
    case 0x0BU:
        writeGpr(rt, rsValue < signExtend16(immediate) ? 1U : 0U);
        break;
    case 0x0CU:
        writeGpr(rt, rsValue & immediate);
        break;
    case 0x0DU:
        writeGpr(rt, rsValue | immediate);
        break;
    case 0x0EU:
        writeGpr(rt, rsValue ^ immediate);
        break;
    case 0x0FU:
        if (rs != 0U) {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        writeGpr(rt, static_cast<std::uint32_t>(immediate) << 16U);
        break;
    case 0x10U: {
        if ((state_.cop0[kStatusRegister] & kStatusUserMode) != 0U) {
            return raiseException(IopExceptionCode::CoprocessorUnusable,
                                  instructionPc, inDelaySlot, instruction);
        }
        if (rs == 0U) {
            scheduleLoad(rt, state_.cop0[rd]);
        } else if (rs == 4U) {
            if (rd != kBadVaddrRegister && rd != 15U) {
                if (rd == kCauseRegister) {
                    state_.cop0[rd] =
                        (state_.cop0[rd] & ~kCauseSoftwareInterruptMask) |
                        (rtValue & kCauseSoftwareInterruptMask);
                } else {
                    state_.cop0[rd] = rtValue;
                }
            }
        } else if (rs == 0x10U && function == 0x10U) {
            std::uint32_t& status = state_.cop0[kStatusRegister];
            status = (status & ~0x0FU) | ((status >> 2U) & 0x0FU);
        } else {
            return raiseException(IopExceptionCode::ReservedInstruction,
                                  instructionPc, inDelaySlot, instruction);
        }
        break;
    }
    case 0x20U:
    case 0x21U:
    case 0x22U:
    case 0x23U:
    case 0x24U:
    case 0x25U:
    case 0x26U: {
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        if ((state_.cop0[kStatusRegister] & kStatusUserMode) != 0U &&
            address >= 0x80000000U) {
            return addressLoadFault(address);
        }
        std::uint32_t value = 0U;
        if (opcode == 0x20U) {
            std::uint8_t byte = 0U;
            if (!bus_.read8(address, byte)) return loadFailure(address);
            value = (byte & 0x80U) != 0U ? 0xFFFFFF00U | byte : byte;
        } else if (opcode == 0x21U || opcode == 0x25U) {
            if ((address & 1U) != 0U) return addressLoadFault(address);
            std::uint16_t half = 0U;
            if (!bus_.read16(address, half)) return loadFailure(address);
            value = opcode == 0x21U && (half & 0x8000U) != 0U
                ? 0xFFFF0000U | half : half;
        } else if (opcode == 0x23U) {
            if ((address & 3U) != 0U) return addressLoadFault(address);
            if (!bus_.read32(address, value)) return loadFailure(address);
        } else if (opcode == 0x24U) {
            std::uint8_t byte = 0U;
            if (!bus_.read8(address, byte)) return loadFailure(address);
            value = byte;
        } else {
            std::uint32_t alignedWord = 0U;
            if (!bus_.read32(address & ~0x3U, alignedWord))
                return loadFailure(address);
            const std::uint32_t lane = address & 0x3U;
            const std::uint32_t mergeBase =
                previousLoadPending && previousLoadRegister == rt
                    ? previousLoadValue : rtValue;
            if (opcode == 0x22U) {
                value = (mergeBase & kLwlMask[lane]) |
                        (alignedWord << kLwlShift[lane]);
            } else {
                value = (mergeBase & kLwrMask[lane]) |
                        (alignedWord >> kLwrShift[lane]);
            }
        }
        scheduleLoad(rt, value);
        break;
    }
    case 0x28U:
    case 0x29U:
    case 0x2AU:
    case 0x2BU:
    case 0x2EU: {
        const std::uint32_t address = effectiveAddress(rsValue, immediate);
        if ((state_.cop0[kStatusRegister] & kStatusUserMode) != 0U &&
            address >= 0x80000000U) {
            return addressStoreFault(address);
        }
        if (opcode == 0x28U) {
            if (!bus_.write8(address, static_cast<std::uint8_t>(rtValue)))
                return storeFailure(address);
        } else if (opcode == 0x29U) {
            if ((address & 1U) != 0U) return addressStoreFault(address);
            if (!bus_.write16(address, static_cast<std::uint16_t>(rtValue)))
                return storeFailure(address);
        } else if (opcode == 0x2BU) {
            if ((address & 3U) != 0U) return addressStoreFault(address);
            if (!bus_.write32(address, rtValue)) return storeFailure(address);
        } else {
            const std::uint32_t alignedAddress = address & ~0x3U;
            const std::uint32_t lane = address & 0x3U;
            std::uint32_t oldValue = 0U;
            if (!bus_.read32(alignedAddress, oldValue))
                return storeFailure(address);
            const std::uint32_t mask =
                opcode == 0x2AU ? kSwlMask[lane] : kSwrMask[lane];
            const std::uint32_t shiftAmount =
                opcode == 0x2AU ? kSwlShift[lane] : kSwrShift[lane];
            const std::uint32_t merged =
                (oldValue & mask) |
                (opcode == 0x2AU ? rtValue >> shiftAmount
                                 : rtValue << shiftAmount);
            if (!bus_.write32(alignedAddress, merged))
                return storeFailure(address);
        }
        break;
    }
    default:
        return raiseException(IopExceptionCode::ReservedInstruction,
                              instructionPc, inDelaySlot, instruction);
    }

    return retire();
}

} // namespace droidsx2::core::ps2
