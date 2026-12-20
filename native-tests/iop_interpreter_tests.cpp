#include "droidsx2/core/ps2/iop_interpreter.hpp"
#include "droidsx2/core/ps2/ee_cop0.hpp"
#include "droidsx2/core/ps2/ee_memory_bus.hpp"
#include "droidsx2/core/ps2/iop_sif.hpp"
#include "droidsx2/core/ps2/ee_dmac.hpp"

#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::uint32_t encodeI(std::uint32_t opcode, std::uint32_t rs,
                      std::uint32_t rt, std::uint16_t immediate) {
    return (opcode << 26U) | (rs << 21U) | (rt << 16U) | immediate;
}
std::uint32_t encodeR(std::uint32_t rs, std::uint32_t rt,
                      std::uint32_t rd, std::uint32_t shift,
                      std::uint32_t function) {
    return (rs << 21U) | (rt << 16U) | (rd << 11U) |
           (shift << 6U) | function;
}
std::uint32_t encodeCop0(std::uint32_t operation, std::uint32_t rt,
                         std::uint32_t rd, std::uint32_t function = 0U) {
    return (0x10U << 26U) | (operation << 21U) |
           (rt << 16U) | (rd << 11U) | function;
}

struct Fixture final {
    EeMemory eeMemory{};
    IopMemory iopMemory{eeMemory};
    IopMemoryBus iopBus{iopMemory};
    IopInterpreter cpu{iopBus};

    Fixture() {
        std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
        check(eeMemory.loadBiosBytes(bios.data(), bios.size()),
              "load a BIOS fixture for read-only ROM checks");
        cpu.reset();
    }

    void program(const std::vector<std::uint32_t>& words) {
        iopMemory.reset();
        for (std::size_t index = 0U; index < words.size(); ++index) {
            check(iopMemory.write32(static_cast<std::uint32_t>(index * 4U),
                                    words[index]),
                  "write synthetic IOP program word");
        }
        cpu.reset();
        cpu.stateForTesting().pc = 0x80000000U;
    }

    void run(std::uint32_t steps) {
        for (std::uint32_t index = 0U; index < steps; ++index) {
            if (cpu.step().status != IopStepStatus::Executed) break;
        }
    }
};

void testResetVectorAndIntegerArithmetic() {
    Fixture fixture;
    check(fixture.cpu.state().pc == 0xBFC00000U,
          "IOP interpreter reset PC starts at the boot ROM vector");
    check((fixture.cpu.state().cop0[12] & (1U << 22U)) != 0U,
          "IOP reset selects boot exception vectors");

    fixture.program({
        encodeI(0x09U, 0U, 1U, 0xFFF9U),
        encodeI(0x09U, 0U, 2U, 3U),
        encodeR(1U, 2U, 3U, 0U, 0x21U),
        encodeR(1U, 2U, 4U, 0U, 0x2AU),
        encodeR(1U, 2U, 5U, 0U, 0x26U),
        encodeR(0U, 3U, 6U, 4U, 0x00U),
        0U
    });
    fixture.run(6U);

    check(fixture.cpu.state().gpr[3] == 0xFFFFFFFCU,
          "ADDIU and ADDU preserve 32-bit wraparound");
    check(fixture.cpu.state().gpr[4] == 1U,
          "SLT performs signed 32-bit comparison");
    check(fixture.cpu.state().gpr[5] == (0xFFFFFFF9U ^ 3U),
          "XOR operates on 32-bit registers");
    check(fixture.cpu.state().gpr[6] == 0xFFFFFFC0U,
          "SLL shifts a 32-bit register");
    check(fixture.cpu.state().gpr[0] == 0U,
          "register zero remains hardwired to zero");
}

void testBranchDelayAndLink() {
    Fixture fixture;
    fixture.program({
        encodeI(0x09U, 0U, 1U, 0U),
        encodeI(0x04U, 0U, 0U, 2U),
        encodeI(0x09U, 1U, 1U, 1U),
        encodeI(0x09U, 1U, 1U, 20U),
        encodeI(0x09U, 1U, 1U, 2U)
    });
    fixture.run(4U);
    check(fixture.cpu.state().gpr[1] == 3U,
          "branch delay instruction retires before the target");
    check(fixture.cpu.state().pc == 0x80000014U,
          "taken branch redirects after exactly one delay slot");

    fixture.program({
        (0x03U << 26U) | 0x00000004U,
        0U, 0U, 0U, 0U
    });
    fixture.run(1U);
    check(fixture.cpu.state().gpr[31] == 0x80000008U,
          "JAL stores the PC plus eight return address");
    check(fixture.cpu.state().branchPending,
          "JAL schedules a delay slot");
}

void testLoadDelayAndWordMergeInstructions() {
    Fixture fixture;
    fixture.program({
        encodeI(0x23U, 0U, 2U, 0x0100U),
        encodeR(2U, 0U, 3U, 0U, 0x21U),
        encodeR(2U, 0U, 4U, 0U, 0x21U),
        0U
    });
    check(fixture.iopMemory.write32(0x100U, 0xDEADBEEFU),
          "write load-delay test data");
    fixture.run(3U);
    check(fixture.cpu.state().gpr[3] == 0U,
          "instruction immediately after LW sees the old register value");
    check(fixture.cpu.state().gpr[4] == 0xDEADBEEFU,
          "loaded value becomes visible after one intervening instruction");

    fixture.program({
        encodeI(0x22U, 10U, 1U, 3U),
        encodeI(0x26U, 10U, 1U, 0U),
        0U,
        0U
    });
    fixture.cpu.stateForTesting().gpr[10] = 0x101U;
    check(fixture.iopMemory.write32(0x100U, 0xDDCCBBAAU),
          "write first unaligned-load word");
    check(fixture.iopMemory.write32(0x104U, 0x44332211U),
          "write second unaligned-load word");
    fixture.run(4U);
    check(fixture.cpu.state().gpr[1] == 0x11DDCCBBU,
          "adjacent LWL/LWR merge reconstructs little-endian unaligned word");
}

void testMemoryAccessAndAddressExceptions() {
    Fixture fixture;
    fixture.program({encodeI(0x23U, 0U, 1U, 1U)});
    const IopStepResult loadResult = fixture.cpu.step();
    check(loadResult.status == IopStepStatus::Exception &&
              loadResult.exceptionCode == IopExceptionCode::AddressLoad,
          "unaligned LW raises AdEL");
    check(fixture.cpu.state().cop0[8] == 1U,
          "AdEL records the failing address in BadVAddr");
    check(fixture.cpu.state().cop0[14] == 0x80000000U,
          "AdEL stores the faulting instruction PC in EPC");
    check(fixture.cpu.state().pc == 0xBFC00180U,
          "BEV selects the boot exception vector");

    fixture.program({encodeI(0x2BU, 1U, 2U, 0U)});
    fixture.cpu.stateForTesting().gpr[1] = 0xBFC00000U;
    fixture.cpu.stateForTesting().gpr[2] = 0x12345678U;
    const IopStepResult storeResult = fixture.cpu.step();
    check(storeResult.status == IopStepStatus::Exception &&
              storeResult.exceptionCode == IopExceptionCode::DataBusError,
          "store to read-only BIOS raises DBE");
}

void testOverflowAndBranchDelayExceptionState() {
    Fixture fixture;
    fixture.program({encodeI(0x08U, 1U, 2U, 1U)});
    fixture.cpu.stateForTesting().gpr[1] = 0x7FFFFFFFU;
    const IopStepResult overflow = fixture.cpu.step();
    check(overflow.status == IopStepStatus::Exception &&
              overflow.exceptionCode == IopExceptionCode::Overflow,
          "ADDI detects signed 32-bit overflow");
    check(fixture.cpu.state().gpr[2] == 0U,
          "faulting ADDI does not commit its destination");
    check(((fixture.cpu.state().cop0[13] >> 2U) & 0x1FU) == 12U,
          "Cause.ExcCode records the overflow code");

    fixture.program({
        encodeI(0x04U, 0U, 0U, 1U),
        0x0000000CU,
        0U
    });
    check(fixture.cpu.step().status == IopStepStatus::Executed,
          "branch instruction executes before delay-slot exception");
    const IopStepResult syscall = fixture.cpu.step();
    check(syscall.status == IopStepStatus::Exception &&
              syscall.exceptionCode == IopExceptionCode::Syscall,
          "SYSCALL in branch delay slot raises its exception");
    check((fixture.cpu.state().cop0[13] & (1U << 31U)) != 0U,
          "Cause.BD records a branch delay exception");
    check(fixture.cpu.state().cop0[14] == 0x80000000U,
          "EPC points to the branch when its delay slot faults");
}

void testCop0MovesAndRfe() {
    Fixture fixture;
    fixture.program({
        encodeCop0(0U, 1U, 12U),
        0U,
        encodeCop0(4U, 2U, 12U),
        encodeCop0(0x10U, 0U, 0U, 0x10U),
        0U
    });
    fixture.cpu.stateForTesting().gpr[2] = 0x0000003CU;
    fixture.run(2U);
    check(fixture.cpu.state().gpr[1] == (1U << 22U),
          "MFC0 reads CP0 Status after its load-delay slot");
    fixture.cpu.step();
    fixture.cpu.step();
    check((fixture.cpu.state().cop0[12] & 0x0FU) == 0x0FU,
          "RFE restores the previous kernel/interrupt mode stack");
}



void testSifControlRegisterReadbackViews() {
    EeMemory eeMemory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus eeBus(eeMemory, cop0);
    const std::uint32_t eeAddress =
        0xB0000000U | IopSif::kEeRegisterBase | IopSif::kControlOffset;
    const std::uint32_t iopAddress =
        IopSif::kIopRegisterBase + IopSif::kControlOffset;

    std::uint32_t eeValue = 0U;
    std::uint32_t iopValue = 0U;
    check(eeBus.read32(eeAddress, eeValue).succeeded() &&
              eeBus.iopBus().read32(iopAddress, iopValue) &&
              eeValue == (IopSif::kControlReadbackOnesMask |
                          IopSif::kControlMsClockMask) &&
              iopValue == IopSif::kControlReadbackOnesMask,
          "SIF_CTRL exposes the documented processor-dependent bit-8 readback");

    const std::uint32_t eeWritten =
        IopSif::kControlGpuInterruptMask |
        IopSif::kControlMsInterruptMask |
        IopSif::kControlPs1ModeResetMask |
        IopSif::kControlMsClockMask |
        0x00000004U |
        0xA0000000U;
    check(eeBus.write32(eeAddress, eeWritten).succeeded() &&
              eeBus.read32(eeAddress, eeValue).succeeded() &&
              eeBus.iopBus().read32(iopAddress, iopValue) &&
              (eeValue & (IopSif::kControlGpuInterruptMask |
                          IopSif::kControlMsInterruptMask |
                          IopSif::kControlPs1ModeResetMask |
                          IopSif::kControlMsClockMask)) ==
                  (IopSif::kControlGpuInterruptMask |
                   IopSif::kControlMsInterruptMask |
                   IopSif::kControlPs1ModeResetMask |
                   IopSif::kControlMsClockMask) &&
              (iopValue & IopSif::kControlMsClockMask) == 0U &&
              (eeValue & IopSif::kControlReadbackOnesMask) ==
                  IopSif::kControlReadbackOnesMask,
          "EE SIF_CTRL writes retain known control bits and force reserved readback");

    const std::uint32_t iopWritten =
        IopSif::kControlMsInterruptMask | IopSif::kControlGpuInterruptMask;
    check(eeBus.iopBus().write32(iopAddress, iopWritten) &&
              eeBus.read32(eeAddress, eeValue).succeeded() &&
              eeValue == (IopSif::kControlReadbackOnesMask |
                          IopSif::kControlMsClockMask | iopWritten),
          "IOP SIF_CTRL writes share the modeled control state with the EE view");

    eeBus.iopBus().reset();
    check(eeBus.read32(eeAddress, eeValue).succeeded() &&
              eeValue == (IopSif::kControlReadbackOnesMask |
                          IopSif::kControlMsClockMask) &&
              eeBus.iopBus().read32(iopAddress, iopValue) &&
              iopValue == IopSif::kControlReadbackOnesMask,
          "SIF_CTRL control state resets with the SIF mailboxes and FIFOs");
}

void testSifBd6OpaqueRegisterReadbackViews() {
    EeMemory eeMemory; EeCop0 cop0; cop0.reset();
    EeMemoryBus eeBus(eeMemory, cop0);
    const std::uint32_t eeAddress = 0xB0000000U | IopSif::kEeRegisterBase | IopSif::kBd6Offset;
    const std::uint32_t iopAddress = IopSif::kIopRegisterBase + IopSif::kBd6Offset;
    std::uint32_t eeValue = 1U, iopValue = 1U;
    check(eeBus.read32(eeAddress, eeValue).succeeded() && eeValue == 0U &&
          eeBus.iopBus().read32(iopAddress, iopValue) && iopValue == 0U,
          "SIF_BD6 starts as a shared opaque zero register");
    check(eeBus.write32(eeAddress, 0x12345678U).succeeded() &&
          eeBus.iopBus().read32(iopAddress, iopValue) && iopValue == 0x12345678U,
          "EE SIF_BD6 write is visible to IOP");
    check(eeBus.iopBus().write32(iopAddress, 0xA5A55A5AU) &&
          eeBus.read32(eeAddress, eeValue).succeeded() && eeValue == 0xA5A55A5AU,
          "IOP SIF_BD6 write is visible to EE");
    eeBus.iopBus().reset();
    check(eeBus.read32(eeAddress, eeValue).succeeded() && eeValue == 0U,
          "SIF_BD6 resets with shared SIF state");
}
void testSif2EeChannelStartsNormalModeTransfer() {
    EeMemory eeMemory; EeCop0 cop0; cop0.reset();
    EeMemoryBus eeBus(eeMemory, cop0);
    const std::uint32_t chcr = 0xB0000000U | EeDmac::kSif2Chcr;
    const std::uint32_t madr = 0xB0000000U | EeDmac::kSif2Madr;
    const std::uint32_t qwc = 0xB0000000U | EeDmac::kSif2Qwc;

    // D7 locks MADR/QWC after STR, so program the transfer before starting it.
    check(eeBus.write32(madr, 0x00012340U).succeeded() &&
          eeBus.write32(qwc, 7U).succeeded() &&
          eeBus.write32(chcr, EeDmac::kChcrStartMask).succeeded(),
          "configure and start EE channel 7 in normal SIF2 mode");

    std::uint32_t value = 0U;
    check(eeBus.read32(chcr, value).succeeded() &&
          (value & EeDmac::kChcrStartMask) != 0U &&
          eeBus.read32(madr, value).succeeded() && value == 0x00012340U &&
          eeBus.read32(qwc, value).succeeded() && value == 7U &&
          eeBus.dmacUnit().sif2TransferActive() &&
          !eeBus.dmacUnit().sif0TransferActive() &&
          !eeBus.dmacUnit().sif1TransferActive(),
          "D7 STR activates SIF2 without starting SIF0 or SIF1");
    check((eeBus.iopBus().sif().controlState() &
           IopSif::kControlSif2EeBusyMask) != 0U,
          "D7 sets the EE-side SIF2 busy indication");

    EeMemoryBus freshBus(eeMemory, cop0);
    check(freshBus.read32(chcr, value).succeeded() && value == 0U &&
          !freshBus.dmacUnit().sif2TransferActive() &&
          (freshBus.iopBus().sif().controlState() &
           IopSif::kControlSif2EeBusyMask) == 0U,
          "fresh EE bus resets the SIF2 engine and busy indication");
}

void testIopInterpreterUsesMmioBusAndReportsUnmappedDeviceFaults() {
    Fixture fixture;
    fixture.program({
        encodeI(0x20U, 1U, 2U, 0U),
        0U
    });
    fixture.cpu.stateForTesting().gpr[1] = 0x1F803204U;
    check(fixture.cpu.step().status == IopStepStatus::Executed &&
              fixture.cpu.state().delayedLoadPending &&
              fixture.cpu.state().delayedLoadValue == 0x7CU,
          "R3000A LB reads the TOOL board-ID register through IOP bus");
    fixture.cpu.step();
    check(fixture.cpu.state().gpr[2] == 0x7CU,
          "R3000A load-delay retirement preserves the MMIO readback");

    fixture.program({
        encodeI(0x23U, 1U, 2U, 0U)
    });
    fixture.cpu.stateForTesting().gpr[1] = 0x1F801130U;
    const IopStepResult fault = fixture.cpu.step();
    check(fault.status == IopStepStatus::Exception &&
              fault.exceptionCode == IopExceptionCode::DataBusError &&
              fault.badAddress == 0x1F801130U,
          "unimplemented IOP timer access raises a precise DBE");
    check(((fixture.cpu.state().cop0[13] >> 2U) & 0x1FU) == 7U &&
              fault.badAddress == 0x1F801130U,
          "unmapped IOP MMIO records DBE and the faulting address in the step result");
}


void testIopInterruptControllerDeliversCp0Interrupt() {
    Fixture fixture;
    fixture.program({
        encodeI(0x09U, 0U, 2U, 0x1234U),
        0U
    });

    fixture.cpu.stateForTesting().cop0[12] = (1U << 10U) | 1U;
    check(fixture.iopBus.write32(IopInterruptController::kMaskAddress,
                                  1U << 17U),
          "IOP test enables the SIO2 interrupt mask");
    fixture.iopBus.raiseInterrupt(17U);
    check(fixture.iopBus.write8(IopInterruptController::kControlAddress, 1U),
          "IOP test enables the global interrupt controller");

    const IopStepResult interrupt = fixture.cpu.step();
    check(interrupt.status == IopStepStatus::Exception &&
              interrupt.exceptionCode == IopExceptionCode::Interrupt,
          "IOP external interrupt enters the R3000A exception path");
    check(fixture.cpu.state().pc == 0x80000080U &&
              fixture.cpu.state().cop0[14] == 0x80000000U,
          "IOP interrupt uses the general vector and saves the interrupted PC");
    check((fixture.cpu.state().cop0[13] & (1U << 10U)) != 0U &&
              ((fixture.cpu.state().cop0[13] >> 2U) & 0x1FU) == 0U,
          "IOP external line is reflected in Cause.IP2 with ExcCode zero");
    check(fixture.cpu.state().gpr[2] == 0U,
          "IOP interrupt is sampled before the next instruction executes");

    Fixture delayFixture;
    delayFixture.program({
        encodeI(0x04U, 0U, 0U, 1U),
        encodeI(0x09U, 0U, 3U, 7U),
        0U
    });
    delayFixture.cpu.stateForTesting().cop0[12] = (1U << 10U) | 1U;
    check(delayFixture.cpu.step().status == IopStepStatus::Executed &&
              delayFixture.cpu.state().branchPending,
          "IOP branch establishes a delay slot before asynchronous interrupt");
    check(delayFixture.iopBus.write32(IopInterruptController::kMaskAddress,
                                      1U << 4U),
          "IOP test enables a timer interrupt mask");
    delayFixture.iopBus.raiseInterrupt(4U);
    delayFixture.iopBus.write8(IopInterruptController::kControlAddress, 1U);
    const IopStepResult delayInterrupt = delayFixture.cpu.step();
    check(delayInterrupt.status == IopStepStatus::Exception &&
              delayInterrupt.inBranchDelaySlot &&
              (delayFixture.cpu.state().cop0[13] & (1U << 31U)) != 0U &&
              delayFixture.cpu.state().cop0[14] == 0x80000000U,
          "IOP interrupt during a branch delay slot preserves BD and the branch EPC");
}

void testSifDmaInterruptsReachIopCpu() {
    {
        Fixture fixture;
        fixture.program({encodeI(0x09U, 0U, 2U, 0x1234U), 0U});
        constexpr std::uint32_t descriptor = 0x1000U;
        constexpr std::uint32_t source = 0x2000U;
        check(fixture.iopMemory.write32(descriptor, 0xC0000000U | source) &&
                  fixture.iopMemory.write32(descriptor + 4U, 0U) &&
                  fixture.iopMemory.write32(descriptor + 8U, 0x11111111U) &&
                  fixture.iopMemory.write32(descriptor + 12U, 0x22222222U) &&
                  fixture.iopMemory.write32(descriptor + 16U, 0x33333333U) &&
                  fixture.iopMemory.write32(descriptor + 20U, 0x44444444U),
              "seed a terminating IOP DMA9/SIF0 descriptor");
        check(fixture.iopBus.write32(IopSifDma::kDmaInterruptControlGlobal,
                                     IopSifDma::kDmaGlobalInterruptEnableMask) &&
                  fixture.iopBus.write32(IopSifDma::kDmaInterruptControl,
                                     IopSifDma::kDmaMasterEnableMask) &&
                  fixture.iopBus.write32(IopSifDma::kDmaInterruptControl2,
                      IopSifDma::kDma2TagInterruptDma9Mask |
                      IopSifDma::kDma2Channel9Mask),
              "enable DMA9 completion and tag IRQ paths");
        check(fixture.iopBus.write32(IopSifDma::kDma9Tadr, descriptor) &&
                  fixture.iopBus.write32(IopSifDma::kDma9Chcr,
                                         IopSifDma::kStartMask),
              "complete DMA9 through its real MMIO registers");
        fixture.iopBus.advanceIopCycles(3U);
        std::uint32_t dicr = 0U;
        check(fixture.iopBus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) != 0U &&
                  (fixture.iopBus.interruptController().status() & (1U << 3U)) != 0U,
              "DMA9 sets DICR master state and the IOP DMA I_STAT source");

        fixture.cpu.stateForTesting().cop0[12] = (1U << 10U) | 1U;
        check(fixture.iopBus.write32(IopInterruptController::kMaskAddress, 1U << 3U) &&
                  fixture.iopBus.write8(IopInterruptController::kControlAddress, 1U),
              "enable IOP DMA IRQ3 at I_MASK and I_CTRL");
        const IopStepResult interrupt = fixture.cpu.step();
        check(interrupt.status == IopStepStatus::Exception &&
                  interrupt.exceptionCode == IopExceptionCode::Interrupt &&
                  fixture.cpu.state().pc == 0x80000080U &&
                  fixture.cpu.state().cop0[14] == 0x80000000U &&
                  (fixture.cpu.state().cop0[13] & (1U << 10U)) != 0U,
              "DMA9 IRQ3 reaches the R3000A CP0 interrupt vector");
        check(fixture.iopBus.write32(IopSifDma::kDmaInterruptControl2,
                                     IopSifDma::kDma2Channel9FlagMask) &&
                  fixture.iopBus.write32(IopInterruptController::kStatusAddress,
                                         ~(1U << 3U)) &&
                  fixture.iopBus.interruptController().status() == 0U,
              "DMA9 completion and I_STAT latches require separate acknowledgements");
    }

    {
        Fixture fixture;
        fixture.program({encodeI(0x09U, 0U, 2U, 0x5678U), 0U});
        constexpr std::uint32_t destination = 0x3000U;
        const std::vector<std::uint32_t> packet{
            0xC0000000U | destination, 4U, 0U, 0U,
            0xAABBCCDDU, 0x11223344U, 0x55667788U, 0x99AABBCCU
        };
        check(fixture.iopBus.sif().pushSif1FromEe(packet.data(), packet.size()) ==
                  packet.size(),
              "seed a terminating SIF1 packet for IOP DMA10");
        check(fixture.iopBus.write32(IopSifDma::kDmaInterruptControlGlobal,
                                     IopSifDma::kDmaGlobalInterruptEnableMask) &&
                  fixture.iopBus.write32(IopSifDma::kDmaInterruptControl,
                                     IopSifDma::kDmaMasterEnableMask) &&
                  fixture.iopBus.write32(IopSifDma::kDmaInterruptControl2,
                      IopSifDma::kDma2TagInterruptDma10Mask |
                      IopSifDma::kDma2Channel10Mask),
              "enable DMA10 completion and tag IRQ paths");
        check(fixture.iopBus.write32(IopSifDma::kDma10Chcr,
                                     IopSifDma::kStartMask),
              "complete DMA10 through its real MMIO register");
        fixture.iopBus.advanceIopCycles(2U);
        std::uint32_t dicr = 0U;
        check(fixture.iopBus.read32(IopSifDma::kDmaInterruptControl, dicr) &&
                  (dicr & IopSifDma::kDmaMasterFlagMask) != 0U &&
                  (fixture.iopBus.interruptController().status() & (1U << 3U)) != 0U,
              "DMA10 sets DICR master state and the IOP DMA I_STAT source");

        fixture.cpu.stateForTesting().cop0[12] = (1U << 10U) | 1U;
        check(fixture.iopBus.write32(IopInterruptController::kMaskAddress, 1U << 3U) &&
                  fixture.iopBus.write8(IopInterruptController::kControlAddress, 1U),
              "enable IOP DMA IRQ3 for DMA10");
        const IopStepResult interrupt = fixture.cpu.step();
        check(interrupt.status == IopStepStatus::Exception &&
                  interrupt.exceptionCode == IopExceptionCode::Interrupt &&
                  fixture.cpu.state().pc == 0x80000080U &&
                  fixture.cpu.state().cop0[14] == 0x80000000U &&
                  (fixture.cpu.state().cop0[13] & (1U << 10U)) != 0U,
              "DMA10 IRQ3 reaches the R3000A CP0 interrupt vector");
        check(fixture.iopBus.write32(IopSifDma::kDmaInterruptControl2,
                                     IopSifDma::kDma2Channel10FlagMask) &&
                  fixture.iopBus.write32(IopInterruptController::kStatusAddress,
                                         ~(1U << 3U)) &&
                  fixture.iopBus.interruptController().status() == 0U,
              "DMA10 completion and I_STAT latches require separate acknowledgements");
    }
}

} // namespace

int main() {
    testResetVectorAndIntegerArithmetic();
    testBranchDelayAndLink();
    testLoadDelayAndWordMergeInstructions();
    testMemoryAccessAndAddressExceptions();
    testOverflowAndBranchDelayExceptionState();
    testCop0MovesAndRfe();
    testSifControlRegisterReadbackViews();
    testSifBd6OpaqueRegisterReadbackViews();
    testSif2EeChannelStartsNormalModeTransfer();
    testIopInterpreterUsesMmioBusAndReportsUnmappedDeviceFaults();
    testIopInterruptControllerDeliversCp0Interrupt();
    testSifDmaInterruptsReachIopCpu();

    if (failures != 0) {
        std::cerr << failures << " IOP interpreter test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 IOP interpreter tests passed.\n";
    return 0;
}
