#include "droidsx2/core/ps2/hardware_data.hpp"

#include <iostream>
#include <string_view>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testMemoryAndPhysicalMapData() {
    using namespace droidsx2::core::ps2::hardware_data;
    check(memory::kEeRamBytes == 32U * 1024U * 1024U,
          "EE data table records 32 MiB main RAM");
    check(memory::kScratchpadBytes == 16U * 1024U,
          "EE data table records 16 KiB scratchpad");
    check(memory::kBiosRomBase == 0x1FC00000U &&
              memory::kBiosRomBytes == 4U * 1024U * 1024U,
          "EE data table records the 4 MiB BIOS window");
    check(memory::kIopMemoryAliasBase == 0x1C000000U &&
              memory::kIopMemoryAliasBytes == 8U * 1024U * 1024U,
          "EE physical map records the IOP-visible memory alias");
    check(memory::kGsLocalMemoryBytes == 4U * 1024U * 1024U &&
              memory::kGsPageBytes == 8192U,
          "GS local-memory page dimensions match the reference data");
    check(memory::kEePhysicalWindows[2].begin == 0x10003000U &&
              memory::kEePhysicalWindows[2].endExclusive == 0x10003800U,
          "physical window table locates GIF registers");
    check(memory::kEePhysicalWindows[7].begin == 0x10006000U &&
              memory::kEePhysicalWindows[7].endExclusive == 0x10007000U,
          "physical window table locates GIF FIFO");
}

void testDmaTables() {
    using namespace droidsx2::core::ps2::hardware_data;
    check(ee::kEeDmaChannels[2].number == 2U &&
              ee::kEeDmaChannels[2].device == std::string_view("GIF") &&
              ee::kEeDmaChannels[2].chcr == 0x1000A000U &&
              ee::kEeDmaChannels[2].madr == 0x1000A010U &&
              ee::kEeDmaChannels[2].qwc == 0x1000A020U &&
              ee::kEeDmaChannels[2].tadr == 0x1000A030U,
          "EE DMA channel 2 table identifies the GIF channel registers");
    check(ee::kDmaChcrFields[5].name == std::string_view("STR") &&
              ee::kDmaChcrFields[5].mask == 0x00000100U,
          "EE DMA CHCR table records STR at bit 8");
    check(ee::kDmaTagFields[0].mask == 0x0000FFFFU &&
              ee::kDmaTagIds[7].value == 7U,
          "DMA tag QWC and END tag values match the reference data");
    check(ee::kDmacGlobalRegisters[0].address == 0x1000E000U &&
              ee::kDmacGlobalRegisters[7].address == 0x1000E100U &&
              ee::kDmacGlobalRegisters[8].address == 0x1000F000U,
          "DMAC compatibility and INTC global register tables have their physical addresses");
    check(ee::kDmaTransferModes[1].value == 1U &&
              ee::kDmacMfdModes[3].value == 3U,
          "DMA chain and GIF MFIFO mode values are included");
    check(ee::kDmacCtrlFields[0].mask == 0x00000001U &&
              ee::kDmacCtrlFields[5].mask == 0x00000700U,
          "DMAC CTRL DMAE and RCYC fields have correct masks");
    check(ee::kDmacStatusFields[0].name == std::string_view("CIS") &&
              ee::kDmacStatusFields[4].mask == 0x03FF0000U,
          "DMAC STAT channel interrupt flags and masks are represented");
    check(ee::kDmacPcrFields[2].mask == 0x80000000U &&
              ee::kDmacSqwcFields[1].mask == 0x00FF0000U,
          "DMAC PCR and SQWC fields are catalogued");
    check(ee::kDmacRbsrFields[0].mask == 0x7FFFFFFFU &&
              ee::kDmacAddressFields[1].mask == 0x80000000U,
          "DMAC MFIFO ring mask and SPR address fields are catalogued");
    check(ee::kDmacInterruptFlags[2].value == 0x00020002U &&
              ee::kDmacInterruptFlags[3].value == 0x00040004U,
          "DMAC interrupt status/mask encodings include VIF1 and GIF");
    check(ee::kDmacGlobalRegisters[7].address == 0x1000E100U &&
              ee::kDmacGlobalRegisterStride == 0x10U,
          "DMAC compatibility status address and register stride are recorded");
    check(ee::kDmacMasterDisableMask == 0x00010000U &&
              ee::kDmacNormalZeroQwcTransferCount == 0x10000U,
          "DMAC global gating and normal zero-QWC behavior are recorded");
    check(ee::kDmaQwordBytes == 16U &&
              ee::kDmaQwordAlignmentMask == 0x0FU,
          "DMA transfer unit and alignment are defined centrally");
    check(iop::kIopDmaChannels[12].chcr == 0x1F801558U &&
              iop::kIopDmaChannels[12].tadr == 0x1F80155CU,
          "IOP DMA channel 12 register table is present");
    check(ee::kVif1Registers[15].address == 0x10003CF0U,
          "VIF1 MSKPATH3 register address is included");
    check(ee::kVif0FifoQwordCapacity == 8U &&
              ee::kVif1FifoQwordCapacity == 16U,
          "VIF0 and VIF1 FIFO depths are distinguished");
    check(ee::kVifCommandCodes[2].name == std::string_view("OFFSET") &&
              !ee::kVifCommandCodes[2].vif0Supported &&
              ee::kVifCommandCodes[2].vif1Supported,
          "VIF command support table distinguishes VIF1-only OFFSET");
    check(ee::kVifUnpackFormats[8].bytesPerVector == 12U &&
              ee::kVifUnpackFormats[15].bytesPerVector == 2U,
          "VIF UNPACK format table includes V3-32 and V4-5 sizes");
    check(ee::kVifUnpackReservedCodes[2].value == 0x7BU &&
              ee::kVifUnpackNumWhenZero == 256U,
          "VIF reserved codes and zero-NUM convention are recorded");
    check(ee::kVif1StatusFields[11].mask == 0x00800000U &&
              ee::kVif0StatusFields[10].mask == 0x0F000000U,
          "VIF1 FDR and distinct VIF0 FIFO count widths are represented");
    check(ee::kVifFbrstFields[3].mask == 0x00000008U &&
              ee::kVifErrorFields[2].mask == 0x00000004U,
          "VIF force-break and error registers have their bit masks");
    check(memory::kVu0DataMemoryBytes == 0x1000U &&
              memory::kVu1MicroMemoryBytes == 0x4000U,
          "VU0 and VU1 data/micro memory sizes are distinguished");
    check(memory::kVuMemoryWindows[0].endExclusive == 0x11004000U &&
              memory::kVuMemoryWindows[3].begin == 0x1100C000U,
          "VU0/VU1 EE address windows are catalogued");
    check(memory::kVuVectorRegisterCount == 32U &&
              memory::kVuIntegerRegisterCount == 32U &&
              memory::kVuRegisterWidthBits == 128U,
          "VU register counts and vector width are recorded");
    check(ee::kVuSpecialRegisterFlags[0].value == 16U &&
              ee::kVuSpecialRegisterFlags[13].value == 31U,
          "VU special VI-register flag indices are included");
    check(ee::kVuPipeStateValues[6].value == 6U &&
              ee::kVuStatusValues[2].value == 2U,
          "VU pipeline and execution state enumerations are included");
    check(ee::kIpuCommandCodes[0].value == 0U &&
              ee::kIpuCommandCodes[9].value == 9U,
          "IPU command code enum ranges from BCLR to SETTH");
    check(ee::kIpuCtrlFields[12].mask == 0x80000000U &&
              ee::kIpuCtrlWriteMask == 0x47F30000U,
          "IPU CTRL busy and write masks are recorded");
    check(ee::kIpuIdecFields[8].mask == 0xF0000000U &&
              ee::kIpuBdecFields[5].mask == 0x04000000U &&
              ee::kIpuCscFields[0].mask == 0x000007FFU,
          "IPU IDEC/BDEC/CSC command word bitfields are catalogued");
    check(ee::kIpuInputFifoQwordCapacity == 8U &&
              ee::kIpuInternalFifoQwordCapacity == 2U &&
              ee::kIpuBitPointerMaximum == 256U,
          "IPU FIFO capacities and bit pointer bounds are represented");
    check(ee::kIpuCommandBusyField.mask == 0x8000000000000000ULL,
          "IPU 64-bit command register busy bit is identified");
}

void testGifAndGsTables() {
    using namespace droidsx2::core::ps2::hardware_data;
    check(gif::kFifoCapacityQwords == 16U &&
              gif::kRegisters[0].offset == 0U &&
              gif::kRegisters[9].offset == 0xA0U,
          "GIF FIFO capacity and register offsets are recorded");
    check(gif::kStatusFields[9].name == std::string_view("APATH") &&
              gif::kStatusFields[9].mask == 0x00000C00U,
          "GIF STAT APATH bitfield data is correct");
    check(gif::kGifTagQwordFields[2].mask == 0x0C00000000000000ULL &&
              gif::kGifTagQwordFields[3].mask == 0xF000000000000000ULL,
          "GIFtag FLG and NREG use their upper 64-bit positions");
    check(gs::kCsrResetReadback == 0x551B4000U &&
              gs::kImrResetValue == 0x7F00U,
          "GS CSR and IMR reset data match the reference");
    check(gs::kRegisterOffsets[1].name == std::string_view("SMODE1") &&
              gs::kRegisterOffsets[16].offset == 0x1010U,
          "GS register table includes SMODE1 and privileged IMR");
    check(gs::kA_DRegisters[0].value == 0x00U &&
              gs::kA_DRegisters[54].value == 0x62U,
          "GS A+D table spans primitive and LABEL register identifiers");
    check(gs::kRegisterHwreg == 0x54U,
          "GS HWREG A+D identifier is represented");
    check(gs::kPsmct32 == 0U && gs::kPsmct24 == 1U &&
              gs::kPsmct16 == 2U && gs::kPsmct16s == 0x0AU &&
              gs::kPsmt8 == 19U &&
              gs::kPsmt4 == 20U,
          "named GS color and indexed storage modes match the PSM register enumeration");
}

void testSpu2AndCdvdTables() {
    using namespace droidsx2::core::ps2::hardware_data;
    check(spu2::kIopWindowBase == 0x1F801C00U &&
              spu2::kIopWindowBytes == 0x200U,
          "SPU2 IOP register window is distinct from SPU2 register offsets");
    check(spu2::kCoreCount == 2U && spu2::kVoicesPerCore == 24U &&
              spu2::kCore1Base == 0x400U,
          "SPU2 exposes two cores with 24 voices and the core stride");
    check(spu2::kSoundRamBytes == 0x200000U &&
              spu2::kRegisterFileBytes == 0x10000U,
          "SPU2 sound RAM and register-file capacities are recorded");
    check(spu2::kVoiceParameterRegisters[7].offset == 0x0EU &&
              spu2::kVoiceAddressRegisters[2].offset == 0x08U,
          "SPU2 voice parameter and address register layouts are recorded");
    check(spu2::kCoreRegisters[16].offset == 0x344U &&
              spu2::kMasterAndEffectsRegisters[0].offset == 0x760U,
          "SPU2 core status and master/effects register offsets are catalogued");
    check(spu2::kSampleRate == 48000U &&
              spu2::kPsxModeSampleRate == 44100U &&
              spu2::kAdpcmSamplesPerBlock == 28U,
          "SPU2 sample rates and ADPCM block dimensions are included");
    check(iop::kCdvdRegisterBase == 0x1F402000U &&
              iop::kCdvdRegisters[0].address == 0x1F402004U &&
              iop::kCdvdRegisters[13].address == 0x1F402016U,
          "CDVD IOP command and subcommand register addresses are included");
    check(iop::kCdvdNcmdCodes[6].value == 0x06U &&
              iop::kCdvdNcmdCodes[8].value == 0x08U &&
              iop::kCdvdNcmdCodes[13].value == 0x0FU,
          "CDVD NCMD table includes CD read, DVD read and spindle control");
    check(iop::kCdvdReadyFields[5].mask == 0x80U &&
              iop::kCdvdSpindleControlFields[2].mask == 0x80U,
          "CDVD readiness and spindle-control flags have the expected masks");
    check(iop::kCdvdStatusValues[5].value == 0x12U &&
              iop::kCdvdDiscTypeValues[10].value == 0x14U &&
              iop::kCdvdReadSectorModeValues[3].value == 3U,
          "CDVD drive status, disc types and sector formats are represented");
}

void testIopTables() {
    using namespace droidsx2::core::ps2::hardware_data;
    check(iop::kHardwarePage1Base == 0x1F801000U &&
              iop::kHardwarePage3Base == 0x1F803000U &&
              iop::kHardwarePage8Base == 0x1F808000U,
          "IOP BIOS-visible hardware pages are represented");
    check(iop::kToolConfigSwitchesReadback == 0U &&
              iop::kToolBoardIdReadback == 0x7CU,
          "IOP TOOL switch and board ID readback bytes are recorded");
}

} // namespace

int main() {
    testMemoryAndPhysicalMapData();
    testDmaTables();
    testGifAndGsTables();
    testIopTables();
    testSpu2AndCdvdTables();

    if (failures != 0) {
        std::cerr << failures << " hardware data test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 hardware data tests passed.\n";
}
