// Factual PS2 hardware tables consolidated for Droidsx2.
// Reference snapshot and source-file provenance: docs/ARMSX2_DATA_CATALOG.md.
// This file contains addresses, values, masks and field descriptions only;
// emulation behavior is implemented independently in the Droidsx2 engine.
#pragma once

#include <cstdint>
#include <string_view>

namespace droidsx2::core::ps2::hardware_data {

// Data-only hardware reference tables. All emulation behavior is implemented
// independently in Droidsx2; these declarations contain addresses, masks and
// enumerated values only.
struct AddressRange final {
    std::string_view name;
    std::uint32_t begin;
    std::uint32_t endExclusive;
};

struct RegisterAddress final {
    std::string_view name;
    std::uint32_t address;
};

struct RegisterOffset final {
    std::string_view name;
    std::uint32_t offset;
};

struct BitField final {
    std::string_view name;
    std::uint8_t shift;
    std::uint8_t width;
    std::uint32_t mask;
};

struct BitField64 final {
    std::string_view name;
    std::uint8_t shift;
    std::uint8_t width;
    std::uint64_t mask;
};

struct DmaChannel final {
    std::uint8_t number;
    std::string_view device;
    std::uint32_t chcr;
    std::uint32_t madr;
    std::uint32_t qwc;
    std::uint32_t tadr;
    std::uint32_t asr0;
    std::uint32_t asr1;
    std::uint32_t sadr;
};

struct IopDmaChannel final {
    std::uint8_t number;
    std::uint32_t madr;
    std::uint32_t bcr;
    std::uint32_t chcr;
    std::uint32_t tadr;
};

struct EnumValue final {
    std::string_view name;
    std::uint32_t value;
};

struct VifCommandCode final {
    std::string_view name;
    std::uint8_t code;
    bool vif0Supported;
    bool vif1Supported;
};

struct VifUnpackFormat final {
    std::string_view name;
    std::uint8_t code;
    std::uint8_t bytesPerVector;
};

namespace memory {
inline constexpr std::uint32_t kEeRamBase = 0x00000000U;
inline constexpr std::uint32_t kEeRamBytes = 0x02000000U;
inline constexpr std::uint32_t kKseg0Base = 0x80000000U;
inline constexpr std::uint32_t kKseg1Base = 0xA0000000U;
inline constexpr std::uint32_t kKsegEnd = 0xC0000000U;
inline constexpr std::uint32_t kPhysicalAddressMask = 0x1FFFFFFFU;
inline constexpr std::uint32_t kScratchpadVirtualBase = 0x70000000U;
inline constexpr std::uint32_t kBiosCachedVirtualBase = 0x9FC00000U;
inline constexpr std::uint32_t kBiosUncachedVirtualBase = 0xBFC00000U;
inline constexpr std::uint32_t kEeRamMirror2Base = 0x20000000U;
inline constexpr std::uint32_t kEeRamMirror3Base = 0x30000000U;
inline constexpr std::uint32_t kScratchpadBytes = 0x00004000U;
inline constexpr std::uint32_t kBiosRomBase = 0x1FC00000U;
inline constexpr std::uint32_t kBiosRomBytes = 0x00400000U;
inline constexpr std::uint32_t kRom1Base = 0x1E000000U;
inline constexpr std::uint32_t kRom1Bytes = 0x00400000U;
inline constexpr std::uint32_t kRom2Base = 0x1E400000U;
inline constexpr std::uint32_t kRom2Bytes = 0x00400000U;
inline constexpr std::uint32_t kIopMemoryAliasBase = 0x1C000000U;
inline constexpr std::uint32_t kIopMemoryAliasBytes = 0x00800000U;
inline constexpr std::uint32_t kIopRamBytes = 0x00200000U;
inline constexpr std::uint32_t kIopRamPhysicalMask = kIopRamBytes - 1U;
inline constexpr std::uint32_t kGsLocalMemoryBytes = 0x00400000U;
inline constexpr std::uint32_t kGsRegisterBytes = 0x00002000U;
inline constexpr std::uint32_t kGsPageBytes = 0x00002000U;
inline constexpr std::uint32_t kGsBlockBytes = 0x00000100U;
inline constexpr std::uint32_t kGsColumnBytes = 0x00000040U;
inline constexpr std::uint32_t kEeTimerCounterBase = 0x10000000U;
inline constexpr std::uint32_t kEeTimerCounterStride = 0x00000800U;
inline constexpr std::uint32_t kEeTimerCountOffset = 0x00U;
inline constexpr std::uint32_t kEeTimerModeOffset = 0x10U;
inline constexpr std::uint32_t kEeTimerTargetOffset = 0x20U;
inline constexpr std::uint32_t kEeTimerHoldOffset = 0x30U;
inline constexpr std::uint32_t kDmacExtensionBase = 0x1000F500U;
inline constexpr std::uint32_t kDmacExtensionEnd = 0x1000F600U;

inline constexpr std::uint32_t kVu0DataMemoryBytes = 0x00001000U;
inline constexpr std::uint32_t kVu0MicroMemoryBytes = 0x00001000U;
inline constexpr std::uint32_t kVu1DataMemoryBytes = 0x00004000U;
inline constexpr std::uint32_t kVu1MicroMemoryBytes = 0x00004000U;
inline constexpr std::uint32_t kVu0DataMemoryMask = 0x00000FFFU;
inline constexpr std::uint32_t kVu0MicroMemoryMask = 0x00000FFFU;
inline constexpr std::uint32_t kVu1DataMemoryMask = 0x00003FFFU;
inline constexpr std::uint32_t kVu1MicroMemoryMask = 0x00003FFFU;
inline constexpr std::uint32_t kVuVectorRegisterCount = 32U;
inline constexpr std::uint32_t kVuIntegerRegisterCount = 32U;
inline constexpr std::uint32_t kVuRegisterWidthBits = 128U;
inline constexpr std::uint32_t kVuRegisterWidthBytes = 16U;
inline constexpr std::uint32_t kVuVectorLaneCount = 4U;
inline constexpr std::uint32_t kVuVectorLaneWidthBits = 32U;

inline constexpr AddressRange kVuMemoryWindows[] = {
    {"VU0 micro memory window (4 KiB mirrored)", 0x11000000U, 0x11004000U},
    {"VU0 data memory window (4 KiB mirrored)",  0x11004000U, 0x11008000U},
    {"VU1 micro memory window",                  0x11008000U, 0x1100C000U},
    {"VU1 data memory window",                   0x1100C000U, 0x11010000U}
};

inline constexpr AddressRange kEePhysicalWindows[] = {
    {"EE timers",             0x10000000U, 0x10002000U},
    {"IPU registers",         0x10002000U, 0x10003000U},
    {"GIF registers",         0x10003000U, 0x10003800U},
    {"VIF0 registers",        0x10003800U, 0x10003C00U},
    {"VIF1 registers",        0x10003C00U, 0x10004000U},
    {"VIF0 FIFO",             0x10004000U, 0x10005000U},
    {"VIF1 FIFO",             0x10005000U, 0x10006000U},
    {"GIF FIFO",              0x10006000U, 0x10007000U},
    {"IPU FIFO",              0x10007000U, 0x10008000U},
    {"VIF0 DMA",              0x10008000U, 0x10009000U},
    {"VIF1 DMA",              0x10009000U, 0x1000A000U},
    {"GIF DMA",               0x1000A000U, 0x1000B000U},
    {"IPU from DMA",          0x1000B000U, 0x1000B400U},
    {"IPU to DMA",            0x1000B400U, 0x1000C000U},
    {"SIF0 DMA",              0x1000C000U, 0x1000C400U},
    {"SIF1 DMA",              0x1000C400U, 0x1000C800U},
    {"SIF2 DMA",              0x1000C800U, 0x1000D000U},
    {"SPR from DMA",          0x1000D000U, 0x1000D400U},
    {"SPR to DMA",            0x1000D400U, 0x1000E000U},
    {"DMAC registers",        0x1000E000U, 0x1000F000U},
    {"INTC registers",        0x1000F000U, 0x1000F100U},
    {"SIO registers",         0x1000F100U, 0x1000F200U},
    {"SBUS registers",        0x1000F200U, 0x1000F300U},
    {"SBUS PS1 window",       0x1000F300U, 0x1000F400U},
    {"Memory controller",     0x1000F400U, 0x1000F500U},
    {"DMAC extension",        0x1000F500U, 0x1000F600U},
    {"GS page 0",             0x12000000U, 0x12001000U},
    {"GS privileged page 1",  0x12001000U, 0x12002000U},
    {"IOP memory alias",      0x1C000000U, 0x1C800000U},
    {"IOP hardware page 1",   0x1F801000U, 0x1F802000U},
    {"IOP hardware page 3",   0x1F803000U, 0x1F804000U},
    {"IOP hardware page 8",   0x1F808000U, 0x1F809000U}
};
} // namespace memory

namespace ee {
inline constexpr RegisterAddress kTimerRegisters[] = {
    {"RCNT0_COUNT",  0x10000000U}, {"RCNT0_MODE",   0x10000010U},
    {"RCNT0_TARGET", 0x10000020U}, {"RCNT0_HOLD",   0x10000030U},
    {"RCNT1_COUNT",  0x10000800U}, {"RCNT1_MODE",   0x10000810U},
    {"RCNT1_TARGET", 0x10000820U}, {"RCNT1_HOLD",   0x10000830U},
    {"RCNT2_COUNT",  0x10001000U}, {"RCNT2_MODE",   0x10001010U},
    {"RCNT2_TARGET", 0x10001020U},
    {"RCNT3_COUNT",  0x10001800U}, {"RCNT3_MODE",   0x10001810U},
    {"RCNT3_TARGET", 0x10001820U}
};

inline constexpr RegisterAddress kIpuRegisters[] = {
    {"IPU_CMD", 0x10002000U}, {"IPU_CTRL", 0x10002010U},
    {"IPU_BP",  0x10002020U}, {"IPU_TOP",  0x10002030U}
};

inline constexpr std::uint32_t kIpuInputFifoWordCapacity = 32U;
inline constexpr std::uint32_t kIpuOutputFifoWordCapacity = 32U;
inline constexpr std::uint32_t kIpuInputFifoQwordCapacity = 8U;
inline constexpr std::uint32_t kIpuOutputFifoQwordCapacity = 8U;
inline constexpr std::uint32_t kIpuInternalFifoQwordCapacity = 2U;
inline constexpr std::uint32_t kIpuBitPointerMaximum = 256U;
inline constexpr std::uint32_t kIpuBitPointerAlignment = 8U;
inline constexpr std::uint32_t kIpuCommandBusyMask = 0x80000000U;
inline constexpr std::uint32_t kIpuTopBusyMask = 0x80000000U;
inline constexpr std::uint32_t kIpuCtrlWriteMask = 0x47F30000U;
inline constexpr std::uint32_t kIpuCtrlWritePreserveMask = 0x8000FFFFU;
inline constexpr std::uint32_t kIpuCtrlResetKeepMask = 0x07F33F00U;
inline constexpr BitField64 kIpuCommandBusyField = {
    "BUSY", 63U, 1U, 0x8000000000000000ULL
};

inline constexpr BitField kIpuCtrlFields[] = {
    {"IFC", 0U, 4U, 0x0000000FU},
    {"OFC", 4U, 4U, 0x000000F0U},
    {"CBP", 8U, 6U, 0x00003F00U},
    {"ECD", 14U, 1U, 0x00004000U},
    {"SCD", 15U, 1U, 0x00008000U},
    {"IDP", 16U, 2U, 0x00030000U},
    {"AS", 20U, 1U, 0x00100000U},
    {"IVF", 21U, 1U, 0x00200000U},
    {"QST", 22U, 1U, 0x00400000U},
    {"MP1", 23U, 1U, 0x00800000U},
    {"PCT", 24U, 3U, 0x07000000U},
    {"RST", 30U, 1U, 0x40000000U},
    {"BUSY", 31U, 1U, 0x80000000U}
};

inline constexpr BitField kIpuIdecFields[] = {
    {"FB", 0U, 6U, 0x0000003FU},
    {"UN2", 6U, 10U, 0x0000FFC0U},
    {"QSC", 16U, 5U, 0x001F0000U},
    {"UN1", 21U, 3U, 0x00E00000U},
    {"DTD", 24U, 1U, 0x01000000U},
    {"SGN", 25U, 1U, 0x02000000U},
    {"DTE", 26U, 1U, 0x04000000U},
    {"OFM", 27U, 1U, 0x08000000U},
    {"CMD", 28U, 4U, 0xF0000000U}
};

inline constexpr BitField kIpuBdecFields[] = {
    {"FB", 0U, 6U, 0x0000003FU},
    {"UN2", 6U, 10U, 0x0000FFC0U},
    {"QSC", 16U, 5U, 0x001F0000U},
    {"UN1", 21U, 4U, 0x01E00000U},
    {"DT", 25U, 1U, 0x02000000U},
    {"DCR", 26U, 1U, 0x04000000U},
    {"MBI", 27U, 1U, 0x08000000U},
    {"CMD", 28U, 4U, 0xF0000000U}
};

inline constexpr BitField kIpuCscFields[] = {
    {"MBC", 0U, 11U, 0x000007FFU},
    {"UN2", 11U, 15U, 0x03FFF800U},
    {"DTE", 26U, 1U, 0x04000000U},
    {"OFM", 27U, 1U, 0x08000000U},
    {"CMD", 28U, 4U, 0xF0000000U}
};

inline constexpr EnumValue kIpuCommandCodes[] = {
    {"BCLR", 0U}, {"IDEC", 1U}, {"BDEC", 2U}, {"VDEC", 3U},
    {"FDEC", 4U}, {"SETIQ", 5U}, {"SETVQ", 6U}, {"CSC", 7U},
    {"PACK", 8U}, {"SETTH", 9U}
};

inline constexpr RegisterAddress kGifRegisters[] = {
    {"GIF_CTRL", 0x10003000U}, {"GIF_MODE", 0x10003010U},
    {"GIF_STAT", 0x10003020U}, {"GIF_TAG0", 0x10003040U},
    {"GIF_TAG1", 0x10003050U}, {"GIF_TAG2", 0x10003060U},
    {"GIF_TAG3", 0x10003070U}, {"GIF_CNT", 0x10003080U},
    {"GIF_P3CNT", 0x10003090U}, {"GIF_P3TAG", 0x100030A0U}
};

inline constexpr RegisterAddress kVif0Registers[] = {
    {"VIF0_STAT", 0x10003800U}, {"VIF0_FBRST", 0x10003810U},
    {"VIF0_ERR", 0x10003820U}, {"VIF0_MARK", 0x10003830U},
    {"VIF0_CYCLE", 0x10003840U}, {"VIF0_MODE", 0x10003850U},
    {"VIF0_NUM", 0x10003860U}, {"VIF0_MASK", 0x10003870U},
    {"VIF0_CODE", 0x10003880U}, {"VIF0_ITOPS", 0x10003890U},
    {"VIF0_ITOP", 0x100038D0U}, {"VIF0_TOP", 0x100038E0U},
    {"VIF0_ROW0", 0x10003900U}, {"VIF0_ROW1", 0x10003910U},
    {"VIF0_ROW2", 0x10003920U}, {"VIF0_ROW3", 0x10003930U},
    {"VIF0_COL0", 0x10003940U}, {"VIF0_COL1", 0x10003950U},
    {"VIF0_COL2", 0x10003960U}, {"VIF0_COL3", 0x10003970U}
};

inline constexpr RegisterAddress kVif1Registers[] = {
    {"VIF1_STAT", 0x10003C00U}, {"VIF1_FBRST", 0x10003C10U},
    {"VIF1_ERR", 0x10003C20U}, {"VIF1_MARK", 0x10003C30U},
    {"VIF1_CYCLE", 0x10003C40U}, {"VIF1_MODE", 0x10003C50U},
    {"VIF1_NUM", 0x10003C60U}, {"VIF1_MASK", 0x10003C70U},
    {"VIF1_CODE", 0x10003C80U}, {"VIF1_ITOPS", 0x10003C90U},
    {"VIF1_BASE", 0x10003CA0U}, {"VIF1_OFST", 0x10003CB0U},
    {"VIF1_TOPS", 0x10003CC0U}, {"VIF1_ITOP", 0x10003CD0U},
    {"VIF1_TOP", 0x10003CE0U}, {"VIF1_MSKPATH3", 0x10003CF0U},
    {"VIF1_ROW0", 0x10003D00U},
    {"VIF1_ROW1", 0x10003D10U}, {"VIF1_ROW2", 0x10003D20U},
    {"VIF1_ROW3", 0x10003D30U}, {"VIF1_COL0", 0x10003D40U},
    {"VIF1_COL1", 0x10003D50U}, {"VIF1_COL2", 0x10003D60U},
    {"VIF1_COL3", 0x10003D70U}
};

inline constexpr std::uint32_t kVif0FifoQwordCapacity = 8U;
inline constexpr std::uint32_t kVif1FifoQwordCapacity = 16U;
inline constexpr std::uint32_t kVifUnpackNumWhenZero = 256U;
inline constexpr std::uint32_t kVif0UnpackAddressMask = 0x000000FFU;
inline constexpr std::uint32_t kVif1UnpackAddressMask = 0x000003FFU;
inline constexpr std::uint32_t kVif1CodeFlagMask = 0x00008000U;
inline constexpr std::uint32_t kVifUnpackUnsignedMask = 0x00004000U;

inline constexpr BitField kVifCodeFields[] = {
    {"IMM", 0U, 16U, 0x0000FFFFU},
    {"NUM", 16U, 8U, 0x00FF0000U},
    {"CMD", 24U, 7U, 0x7F000000U},
    {"IRQ", 31U, 1U, 0x80000000U}
};

inline constexpr BitField kVifUnpackFields[] = {
    {"VL", 0U, 2U, 0x00000003U},
    {"VN", 2U, 2U, 0x0000000CU},
    {"MASK", 4U, 1U, 0x00000010U},
    {"USN", 14U, 1U, 0x00004000U},
    {"FLG", 15U, 1U, 0x00008000U},
    {"NUM", 16U, 8U, 0x00FF0000U},
    {"CMD", 24U, 7U, 0x7F000000U},
    {"IRQ", 31U, 1U, 0x80000000U}
};

inline constexpr BitField kVif0StatusFields[] = {
    {"VPS", 0U, 2U, 0x00000003U},
    {"VEW", 2U, 1U, 0x00000004U},
    {"MRK", 6U, 1U, 0x00000040U},
    {"DBF", 7U, 1U, 0x00000080U},
    {"VSS", 8U, 1U, 0x00000100U},
    {"VFS", 9U, 1U, 0x00000200U},
    {"VIS", 10U, 1U, 0x00000400U},
    {"INT", 11U, 1U, 0x00000800U},
    {"ER0", 12U, 1U, 0x00001000U},
    {"ER1", 13U, 1U, 0x00002000U},
    {"FQC", 24U, 4U, 0x0F000000U}
};

inline constexpr BitField kVif1StatusFields[] = {
    {"VPS", 0U, 2U, 0x00000003U},
    {"VEW", 2U, 1U, 0x00000004U},
    {"VGW", 3U, 1U, 0x00000008U},
    {"MRK", 6U, 1U, 0x00000040U},
    {"DBF", 7U, 1U, 0x00000080U},
    {"VSS", 8U, 1U, 0x00000100U},
    {"VFS", 9U, 1U, 0x00000200U},
    {"VIS", 10U, 1U, 0x00000400U},
    {"INT", 11U, 1U, 0x00000800U},
    {"ER0", 12U, 1U, 0x00001000U},
    {"ER1", 13U, 1U, 0x00002000U},
    {"FDR", 23U, 1U, 0x00800000U},
    {"FQC", 24U, 5U, 0x1F000000U}
};

inline constexpr BitField kVifFbrstFields[] = {
    {"RST", 0U, 1U, 0x00000001U},
    {"FBK", 1U, 1U, 0x00000002U},
    {"STP", 2U, 1U, 0x00000004U},
    {"STC", 3U, 1U, 0x00000008U}
};

inline constexpr BitField kVifErrorFields[] = {
    {"MII", 0U, 1U, 0x00000001U},
    {"ME0", 1U, 1U, 0x00000002U},
    {"ME1", 2U, 1U, 0x00000004U}
};

inline constexpr BitField kVifCycleFields[] = {
    {"CL", 0U, 8U, 0x000000FFU},
    {"WL", 8U, 8U, 0x0000FF00U}
};

inline constexpr EnumValue kVifStatusModes[] = {
    {"IDLE", 0U}, {"WAITING", 1U}, {"DECODING", 2U}, {"TRANSFERRING", 3U}
};
inline constexpr EnumValue kVifStallReasons[] = {
    {"TIMING_BREAK", 1U}, {"IRQ_STALL", 2U}
};
// ARMSX2 exposes the two-bit STMOD value; names are kept numeric here
// because the consulted register source does not define symbolic labels.
inline constexpr EnumValue kVifStModeValues[] = {
    {"MODE_0", 0U}, {"MODE_1", 1U}, {"MODE_2", 2U}, {"MODE_3", 3U}
};

inline constexpr VifCommandCode kVifCommandCodes[] = {
    {"NOP", 0x00U, true, true},
    {"STCYCL", 0x01U, true, true},
    {"OFFSET", 0x02U, false, true},
    {"BASE", 0x03U, false, true},
    {"ITOP", 0x04U, true, true},
    {"STMOD", 0x05U, true, true},
    {"MSKPATH3", 0x06U, false, true},
    {"MARK", 0x07U, true, true},
    {"FLUSHE", 0x10U, true, true},
    {"FLUSH", 0x11U, false, true},
    {"FLUSHA", 0x13U, false, true},
    {"MSCAL", 0x14U, true, true},
    {"MSCALF", 0x15U, true, true},
    {"MSCNT", 0x17U, true, true},
    {"STMASK", 0x20U, true, true},
    {"STROW", 0x30U, true, true},
    {"STCOL", 0x31U, true, true},
    {"MPG", 0x4AU, true, true},
    {"DIRECT", 0x50U, false, true},
    {"DIRECTHL", 0x51U, false, true}
};

inline constexpr AddressRange kVifUnpackCommandRanges[] = {
    {"UNPACK", 0x60U, 0x67U},
    {"UNPACK_V3", 0x68U, 0x6CU},
    {"UNPACK", 0x6CU, 0x77U},
    {"UNPACK_V3", 0x78U, 0x7BU},
    {"UNPACK", 0x7CU, 0x80U}
};
inline constexpr EnumValue kVifUnpackReservedCodes[] = {
    {"UNPACK_RESERVED_67", 0x67U},
    {"UNPACK_RESERVED_77", 0x77U},
    {"UNPACK_RESERVED_7B", 0x7BU}
};

inline constexpr VifUnpackFormat kVifUnpackFormats[] = {
    {"S_32", 0x0U, 4U}, {"S_16", 0x1U, 2U},
    {"S_8", 0x2U, 1U}, {"INVALID_3", 0x3U, 0U},
    {"V2_32", 0x4U, 8U}, {"V2_16", 0x5U, 4U},
    {"V2_8", 0x6U, 2U}, {"INVALID_7", 0x7U, 0U},
    {"V3_32", 0x8U, 12U}, {"V3_16", 0x9U, 6U},
    {"V3_8", 0xAU, 3U}, {"INVALID_B", 0xBU, 0U},
    {"V4_32", 0xCU, 16U}, {"V4_16", 0xDU, 8U},
    {"V4_8", 0xEU, 4U}, {"V4_5", 0xFU, 2U}
};

inline constexpr EnumValue kVuSpecialRegisterFlags[] = {
    {"STATUS_FLAG", 16U}, {"MAC_FLAG", 17U}, {"CLIP_FLAG", 18U},
    {"ACC_FLAG", 19U}, {"R", 20U}, {"I", 21U}, {"Q", 22U},
    {"P", 23U}, {"VF0_FLAG", 24U}, {"TPC", 26U}, {"CMSAR0", 27U},
    {"FBRST", 28U}, {"VPU_STAT", 29U}, {"CMSAR1", 31U}
};

inline constexpr EnumValue kVuStatusValues[] = {
    {"READY", 0U}, {"RUN", 1U}, {"STOP", 2U}
};

inline constexpr EnumValue kVuPipeStateValues[] = {
    {"NONE", 0U}, {"FMAC", 1U}, {"FDIV", 2U}, {"EFU", 3U},
    {"IALU", 4U}, {"BRANCH", 5U}, {"XGKICK", 6U}
};

inline constexpr std::uint32_t kVuFlagMFlagSet = 0x00000002U;
inline constexpr std::uint32_t kVuFlagIntcInterrupt = 0x00000004U;

inline constexpr DmaChannel kEeDmaChannels[] = {
    {0U, "VIF0", 0x10008000U, 0x10008010U, 0x10008020U, 0x10008030U, 0x10008040U, 0x10008050U, 0U},
    {1U, "VIF1", 0x10009000U, 0x10009010U, 0x10009020U, 0x10009030U, 0x10009040U, 0x10009050U, 0U},
    {2U, "GIF",  0x1000A000U, 0x1000A010U, 0x1000A020U, 0x1000A030U, 0x1000A040U, 0x1000A050U, 0U},
    {3U, "IPU_FROM", 0x1000B000U, 0x1000B010U, 0x1000B020U, 0U, 0U, 0U, 0U},
    {4U, "IPU_TO",   0x1000B400U, 0x1000B410U, 0x1000B420U, 0x1000B430U, 0U, 0U, 0U},
    {5U, "SIF0", 0x1000C000U, 0x1000C010U, 0x1000C020U, 0U, 0U, 0U, 0U},
    {6U, "SIF1", 0x1000C400U, 0x1000C410U, 0x1000C420U, 0x1000C430U, 0U, 0U, 0U},
    {7U, "SIF2", 0x1000C800U, 0x1000C810U, 0x1000C820U, 0U, 0U, 0U, 0U},
    {8U, "SPR_FROM", 0x1000D000U, 0x1000D010U, 0x1000D020U, 0U, 0U, 0U, 0x1000D080U},
    {9U, "SPR_TO",   0x1000D400U, 0x1000D410U, 0x1000D420U, 0x1000D430U, 0U, 0U, 0x1000D480U}
};

inline constexpr RegisterAddress kDmacGlobalRegisters[] = {
    {"DMAC_CTRL", 0x1000E000U}, {"DMAC_STAT", 0x1000E010U},
    {"DMAC_PCR", 0x1000E020U}, {"DMAC_SQWC", 0x1000E030U},
    {"DMAC_RBSR", 0x1000E040U}, {"DMAC_RBOR", 0x1000E050U},
    {"DMAC_STADR", 0x1000E060U}, {"DMAC_FAKESTAT", 0x1000E100U},
    {"INTC_STAT", 0x1000F000U}, {"INTC_MASK", 0x1000F010U},
    {"DMAC_ENABLER", 0x1000F520U}, {"DMAC_ENABLEW", 0x1000F590U}
};

inline constexpr BitField kDmacCtrlFields[] = {
    {"DMAE", 0U, 1U, 0x00000001U},
    {"RELE", 1U, 1U, 0x00000002U},
    {"MFD", 2U, 2U, 0x0000000CU},
    {"STS", 4U, 2U, 0x00000030U},
    {"STD", 6U, 2U, 0x000000C0U},
    {"RCYC", 8U, 3U, 0x00000700U}
};

inline constexpr BitField kDmacPcrFields[] = {
    {"CPCOND", 0U, 10U, 0x000003FFU},
    {"CDE", 16U, 10U, 0x03FF0000U},
    {"PCE", 31U, 1U, 0x80000000U}
};

inline constexpr BitField kDmacSqwcFields[] = {
    {"SQWC", 0U, 8U, 0x000000FFU},
    {"TQWC", 16U, 8U, 0x00FF0000U}
};

inline constexpr BitField kDmacRbsrFields[] = {
    {"RMSK", 0U, 31U, 0x7FFFFFFFU}
};

inline constexpr BitField kDmacRborFields[] = {
    {"ADDR", 0U, 31U, 0x7FFFFFFFU}
};

inline constexpr BitField kDmacAddressFields[] = {
    {"ADDR", 0U, 31U, 0x7FFFFFFFU},
    {"SPR", 31U, 1U, 0x80000000U}
};

inline constexpr std::uint32_t kDmaQwordBytes = 0x10U;
inline constexpr std::uint32_t kDmaQwordAlignmentMask = 0x0FU;
inline constexpr std::uint32_t kDmaPhysicalAddressMask = 0x1FFFFFF0U;
inline constexpr std::uint32_t kDmacMasterDisableMask = 0x00010000U;
inline constexpr std::uint32_t kDmacNormalZeroQwcTransferCount = 0x00010000U;
inline constexpr std::uint32_t kDmacGlobalRegisterStride = 0x10U;
inline constexpr std::uint32_t kDmacStatusChannelFlagsMask = 0x000003FFU;
inline constexpr std::uint32_t kDmacStatusChannelMaskMask = 0x03FF0000U;
inline constexpr std::uint32_t kDmacEnablerSuspendCheckOffset = 2U;

inline constexpr BitField kDmaChcrFields[] = {
    {"DIR", 0U, 1U, 0x00000001U},
    {"MOD", 2U, 2U, 0x0000000CU},
    {"ASP", 4U, 2U, 0x00000030U},
    {"TTE", 6U, 1U, 0x00000040U},
    {"TIE", 7U, 1U, 0x00000080U},
    {"STR", 8U, 1U, 0x00000100U},
    {"TAG", 16U, 16U, 0xFFFF0000U}
};

inline constexpr BitField kDmaTagFields[] = {
    {"QWC", 0U, 16U, 0x0000FFFFU},
    {"PCE", 26U, 2U, 0x0C000000U},
    {"ID", 28U, 3U, 0x70000000U},
    {"IRQ", 31U, 1U, 0x80000000U},
    {"ADDR", 0U, 31U, 0x7FFFFFFFU},
    {"SPR", 31U, 1U, 0x80000000U}
};

inline constexpr EnumValue kIntcIrqSources[] = {
    {"GS", 0U}, {"SBUS", 1U}, {"VBLANK_START", 2U}, {"VBLANK_END", 3U},
    {"VIF0", 4U}, {"VIF1", 5U}, {"VU0", 6U}, {"VU1", 7U}, {"IPU", 8U},
    {"TIMER0", 9U}, {"TIMER1", 10U}, {"TIMER2", 11U}, {"TIMER3", 12U},
    {"SFIFO", 13U}, {"VU0_WATCHDOG", 14U}
};

inline constexpr EnumValue kDmaTagIds[] = {
    {"REFE", 0U}, {"CNT", 1U}, {"NEXT", 2U}, {"REF", 3U},
    {"REFS", 4U}, {"CALL", 5U}, {"RET", 6U}, {"END", 7U}
};

inline constexpr EnumValue kDmaTransferModes[] = {
    {"NORMAL", 0U}, {"CHAIN", 1U}, {"INTERLEAVE", 2U}, {"UNDEFINED", 3U}
};

inline constexpr EnumValue kDmaPriorityControlValues[] = {
    {"NOTHING", 0U}, {"RESERVED", 1U}, {"DISABLED", 2U}, {"ENABLED", 3U}
};
inline constexpr EnumValue kDmaStallSourceValues[] = {
    {"NONE", 0U}, {"SIF0", 1U}, {"FROM_SPR", 2U}, {"FROM_IPU", 3U}
};
inline constexpr EnumValue kDmaStallDestinationValues[] = {
    {"NONE", 0U}, {"VIF1", 1U}, {"GIF", 2U}, {"SIF1", 3U}
};
inline constexpr BitField kDmacStatusFields[] = {
    {"CIS", 0U, 10U, 0x000003FFU},
    {"SIS", 13U, 1U, 0x00002000U},
    {"MEIS", 14U, 1U, 0x00004000U},
    {"BEIS", 15U, 1U, 0x00008000U},
    {"CIM", 16U, 10U, 0x03FF0000U},
    {"SIM", 29U, 1U, 0x20000000U},
    {"MEIM", 30U, 1U, 0x40000000U}
};

inline constexpr EnumValue kDmacMfdModes[] = {
    {"NONE", 0U}, {"RESERVED", 1U}, {"VIF1", 2U}, {"GIF", 3U}
};

inline constexpr EnumValue kDmacReleaseCycleEncodings[] = {
    {"8_CYCLES", 0U}, {"16_CYCLES", 1U}, {"32_CYCLES", 2U},
    {"64_CYCLES", 3U}, {"128_CYCLES", 4U}, {"256_CYCLES", 5U},
    {"RESERVED_6", 6U}, {"RESERVED_7", 7U}
};

inline constexpr EnumValue kDmacInterruptFlags[] = {
    {"BUS_ERROR", 0x00008000U},
    {"VIF0", 0x00010001U}, {"VIF1", 0x00020002U},
    {"GIF", 0x00040004U}, {"IPU0", 0x00080008U},
    {"IPU1", 0x00100010U}, {"SIF0", 0x00200020U},
    {"SIF1", 0x00400040U}, {"SIF2", 0x00800080U},
    {"SPR0", 0x01000100U}, {"SPR1", 0x02000200U},
    {"STALL", 0x20002000U}, {"MFIFO_EMPTY", 0x40004000U}
};
} // namespace ee

namespace gif {
inline constexpr std::uint32_t kRegisterBase = 0x10003000U;
inline constexpr std::uint32_t kRegisterEnd = 0x10003800U;
inline constexpr std::uint32_t kFifoBase = 0x10006000U;
inline constexpr std::uint32_t kFifoEnd = 0x10007000U;
inline constexpr std::uint32_t kFifoCapacityQwords = 16U;
inline constexpr std::uint8_t kTagNloopShift = 0U;
inline constexpr std::uint8_t kTagEopShift = 15U;
inline constexpr std::uint8_t kTagFormatShift = 58U;
inline constexpr std::uint8_t kTagNregShift = 60U;
inline constexpr std::uint64_t kTagNloopMask = 0x7FFFULL;
inline constexpr std::uint64_t kTagFormatMask = 0x03ULL;
inline constexpr std::uint64_t kTagNregMask = 0x0FULL;

inline constexpr std::uint32_t kRegisterControl = 0x000U;
inline constexpr std::uint32_t kRegisterMode = 0x010U;
inline constexpr std::uint32_t kRegisterStatus = 0x020U;
inline constexpr std::uint32_t kRegisterTag0 = 0x040U;
inline constexpr std::uint32_t kRegisterTag1 = 0x050U;
inline constexpr std::uint32_t kRegisterTag2 = 0x060U;
inline constexpr std::uint32_t kRegisterTag3 = 0x070U;
inline constexpr std::uint32_t kRegisterCount = 0x080U;
inline constexpr std::uint32_t kRegisterPath3Count = 0x090U;
inline constexpr std::uint32_t kRegisterPath3Tag = 0x0A0U;

inline constexpr RegisterOffset kRegisters[] = {
    {"CTRL", kRegisterControl}, {"MODE", kRegisterMode},
    {"STAT", kRegisterStatus}, {"TAG0", kRegisterTag0},
    {"TAG1", kRegisterTag1}, {"TAG2", kRegisterTag2},
    {"TAG3", kRegisterTag3}, {"CNT", kRegisterCount},
    {"P3CNT", kRegisterPath3Count}, {"P3TAG", kRegisterPath3Tag}
};

inline constexpr std::uint32_t kCtrlResetMask = 0x00000001U;
inline constexpr std::uint32_t kCtrlPauseMask = 0x00000008U;
inline constexpr std::uint32_t kModeMaskPath3Mask = 0x00000001U;
inline constexpr std::uint32_t kModeIntermittentMask = 0x00000004U;

inline constexpr BitField kStatusFields[] = {
    {"M3R", 0U, 1U, 0x00000001U},
    {"M3P", 1U, 1U, 0x00000002U},
    {"IMT", 2U, 1U, 0x00000004U},
    {"PSE", 3U, 1U, 0x00000008U},
    {"IP3", 5U, 1U, 0x00000020U},
    {"P3Q", 6U, 1U, 0x00000040U},
    {"P2Q", 7U, 1U, 0x00000080U},
    {"P1Q", 8U, 1U, 0x00000100U},
    {"OPH", 9U, 1U, 0x00000200U},
    {"APATH", 10U, 2U, 0x00000C00U},
    {"DIR", 12U, 1U, 0x00001000U},
    {"FQC", 24U, 5U, 0x1F000000U}
};

inline constexpr BitField kTag0Fields[] = {
    {"NLOOP", 0U, 15U, 0x00007FFFU},
    {"EOP", 15U, 1U, 0x00008000U},
    {"TAG", 16U, 16U, 0xFFFF0000U}
};

inline constexpr BitField kTag1Fields[] = {
    {"TAG", 0U, 14U, 0x00003FFFU},
    {"PRE", 14U, 1U, 0x00004000U},
    {"PRIM", 15U, 11U, 0x03FF8000U},
    {"FLG", 26U, 2U, 0x0C000000U},
    {"NREG", 28U, 4U, 0xF0000000U}
};

inline constexpr BitField64 kGifTagQwordFields[] = {
    {"NLOOP", 0U, 15U, 0x0000000000007FFFULL},
    {"EOP", 15U, 1U, 0x0000000000008000ULL},
    {"FLG", 58U, 2U, 0x0C00000000000000ULL},
    {"NREG", 60U, 4U, 0xF000000000000000ULL}
};

inline constexpr EnumValue kTagFormats[] = {
    {"PACKED", 0U}, {"REGLIST", 1U}, {"IMAGE", 2U}, {"IMAGE2", 3U}
};

inline constexpr std::uint8_t kDescriptorReserved = 0x0BU;
inline constexpr std::uint8_t kDescriptorAd = 0x0EU;
inline constexpr std::uint8_t kDescriptorNop = 0x0FU;
inline constexpr EnumValue kRegisterDescriptors[] = {
    {"PRIM", 0U}, {"RGBAQ", 1U}, {"ST", 2U}, {"UV", 3U},
    {"XYZF2", 4U}, {"XYZ2", 5U}, {"TEX0_1", 6U}, {"TEX0_2", 7U},
    {"CLAMP_1", 8U}, {"CLAMP_2", 9U}, {"FOG", 10U},
    {"RESERVED", 11U}, {"XYZF3", 12U}, {"XYZ3", 13U},
    {"A_D", 14U}, {"NOP", 15U}
};
} // namespace gif

namespace gs {
inline constexpr std::uint32_t kRegisterPage0Base = 0x12000000U;
inline constexpr std::uint32_t kRegisterPage0End = 0x12001000U;
inline constexpr std::uint32_t kRegisterPage1Base = 0x12001000U;
inline constexpr std::uint32_t kRegisterPage1End = 0x12002000U;
inline constexpr std::uint32_t kRegisterPageBytes = 0x00001000U;
inline constexpr std::uint32_t kCsrOffset = 0x000U;
inline constexpr std::uint32_t kImrOffset = 0x010U;
inline constexpr std::uint32_t kBusDirOffset = 0x040U;
inline constexpr std::uint32_t kSigLblIdOffset = 0x080U;
inline constexpr std::uint32_t kCsrResetReadback = 0x551B4000U;
inline constexpr std::uint32_t kImrResetValue = 0x00007F00U;
inline constexpr std::uint32_t kCsrWriteOneToClearMask = 0x0000001FU;
inline constexpr std::uint8_t kGifAdRegisterId = 0x0EU;
inline constexpr BitField kCsrFields[] = {
    {"SIGNAL", 0U, 1U, 0x00000001U},
    {"FINISH", 1U, 1U, 0x00000002U},
    {"HSINT", 2U, 1U, 0x00000004U},
    {"VSINT", 3U, 1U, 0x00000008U},
    {"EDWINT", 4U, 1U, 0x00000010U},
    {"FLUSH", 8U, 1U, 0x00000100U},
    {"RESET", 9U, 1U, 0x00000200U},
    {"NFIELD", 12U, 1U, 0x00001000U},
    {"FIELD", 13U, 1U, 0x00002000U},
    {"FIFO", 14U, 2U, 0x0000C000U},
    {"REV", 16U, 8U, 0x00FF0000U},
    {"ID", 24U, 8U, 0xFF000000U}
};
inline constexpr BitField kImrFields[] = {
    {"SIGMSK", 8U, 1U, 0x00000100U},
    {"FINISHMSK", 9U, 1U, 0x00000200U},
    {"HSMSK", 10U, 1U, 0x00000400U},
    {"VSMSK", 11U, 1U, 0x00000800U},
    {"EDWMSK", 12U, 1U, 0x00001000U}
};
inline constexpr std::uint32_t kCsrFlushMask = 0x00000100U;
inline constexpr std::uint32_t kCsrResetMask = 0x00000200U;
inline constexpr std::uint32_t kBusDirToEeMask = 0x00000001U;
inline constexpr std::uint8_t kAdRegisterSignal = 0x60U;
inline constexpr std::uint8_t kAdRegisterFinish = 0x61U;
inline constexpr std::uint8_t kAdRegisterLabel = 0x62U;
inline constexpr std::uint32_t kImrWritableMask = 0x00001F00U;
inline constexpr std::uint32_t kImrUndefinedOneMask = 0x00006000U;
inline constexpr std::uint32_t kLocalMemoryBytes = 0x00400000U;
inline constexpr std::uint8_t kRegisterTex0_1 = 0x06U;
inline constexpr std::uint8_t kRegisterTex0_2 = 0x07U;
inline constexpr std::uint8_t kRegisterTex2_1 = 0x16U;
inline constexpr std::uint8_t kRegisterTex2_2 = 0x17U;
inline constexpr std::uint8_t kRegisterTexclut = 0x1CU;
inline constexpr std::uint8_t kRegisterTexa = 0x3BU;
inline constexpr std::uint8_t kRegisterTexflush = 0x3FU;
inline constexpr std::uint64_t kTex2RegisterUpdateMask =
    (0x3FULL << 20U) | (0x3FFFULL << 37U) | (0x0FULL << 51U) |
    (0x01ULL << 55U) | (0x1FULL << 56U) | (0x07ULL << 61U);
inline constexpr std::uint8_t kClutPsmct32 = 0x00U;
inline constexpr std::uint8_t kClutPsmct24 = 0x01U;
inline constexpr std::uint8_t kClutPsmct16 = 0x02U;
inline constexpr std::uint8_t kClutPsmct16s = 0x0AU;
inline constexpr std::uint8_t kRegisterBitbltbuf = 0x50U;
inline constexpr std::uint8_t kRegisterTrxpos = 0x51U;
inline constexpr std::uint8_t kRegisterTrxreg = 0x52U;
inline constexpr std::uint8_t kRegisterTrxdir = 0x53U;
inline constexpr std::uint8_t kRegisterHwreg = 0x54U;
inline constexpr std::uint8_t kPsmct32 = 0x00U;
inline constexpr std::uint8_t kPsmct24 = 0x01U;
inline constexpr std::uint8_t kPsmct16 = 0x02U;
inline constexpr std::uint8_t kPsmct16s = 0x0AU;
inline constexpr std::uint8_t kPsmt8 = 0x13U;
inline constexpr std::uint8_t kPsmt4 = 0x14U;
inline constexpr std::uint8_t kPsmt8h = 0x1BU;
inline constexpr std::uint8_t kPsmt4hl = 0x24U;
inline constexpr std::uint8_t kPsmt4hh = 0x2CU;

inline constexpr RegisterOffset kRegisterOffsets[] = {
    {"PMODE", 0x0000U}, {"SMODE1", 0x0010U},
    {"SMODE2", 0x0020U}, {"SRFSH", 0x0030U},
    {"SYNCH1", 0x0040U}, {"SYNCH2", 0x0050U},
    {"SYNCV", 0x0060U}, {"DISPFB1", 0x0070U},
    {"DISPLAY1", 0x0080U}, {"DISPFB2", 0x0090U},
    {"DISPLAY2", 0x00A0U}, {"EXTBUF", 0x00B0U},
    {"EXTDATA", 0x00C0U}, {"EXTWRITE", 0x00D0U},
    {"BGCOLOR", 0x00E0U}, {"CSR", 0x1000U},
    {"IMR", 0x1010U}, {"BUSDIR", 0x1040U},
    {"SIGLBLID", 0x1080U}
};

inline constexpr EnumValue kA_DRegisters[] = {
    {"PRIM", 0x00U}, {"RGBAQ", 0x01U}, {"ST", 0x02U},
    {"UV", 0x03U}, {"XYZF2", 0x04U}, {"XYZ2", 0x05U},
    {"TEX0_1", 0x06U}, {"TEX0_2", 0x07U}, {"CLAMP_1", 0x08U},
    {"CLAMP_2", 0x09U}, {"FOG", 0x0AU}, {"XYZF3", 0x0CU},
    {"XYZ3", 0x0DU}, {"NOP", 0x0FU}, {"TEX1_1", 0x14U},
    {"TEX1_2", 0x15U}, {"TEX2_1", 0x16U}, {"TEX2_2", 0x17U},
    {"XYOFFSET_1", 0x18U}, {"XYOFFSET_2", 0x19U},
    {"PRMODECONT", 0x1AU}, {"PRMODE", 0x1BU}, {"TEXCLUT", 0x1CU},
    {"SCANMSK", 0x22U}, {"MIPTBP1_1", 0x34U}, {"MIPTBP1_2", 0x35U},
    {"MIPTBP2_1", 0x36U}, {"MIPTBP2_2", 0x37U},
    {"TEXA", 0x3BU}, {"FOGCOL", 0x3DU}, {"TEXFLUSH", 0x3FU},
    {"SCISSOR_1", 0x40U}, {"SCISSOR_2", 0x41U},
    {"ALPHA_1", 0x42U}, {"ALPHA_2", 0x43U}, {"DIMX", 0x44U},
    {"DTHE", 0x45U}, {"COLCLAMP", 0x46U}, {"TEST_1", 0x47U},
    {"TEST_2", 0x48U}, {"PABE", 0x49U}, {"FBA_1", 0x4AU},
    {"FBA_2", 0x4BU}, {"FRAME_1", 0x4CU}, {"FRAME_2", 0x4DU},
    {"ZBUF_1", 0x4EU}, {"ZBUF_2", 0x4FU}, {"BITBLTBUF", 0x50U},
    {"TRXPOS", 0x51U}, {"TRXREG", 0x52U}, {"TRXDIR", 0x53U},
    {"HWREG", 0x54U}, {"SIGNAL", 0x60U}, {"FINISH", 0x61U},
    {"LABEL", 0x62U}
};

inline constexpr EnumValue kPrimitiveTypes[] = {
    {"POINTLIST", 0U}, {"LINELIST", 1U}, {"LINESTRIP", 2U},
    {"TRIANGLELIST", 3U}, {"TRIANGLESTRIP", 4U},
    {"TRIANGLEFAN", 5U}, {"SPRITE", 6U}, {"INVALID", 7U}
};

inline constexpr EnumValue kPixelStorageModes[] = {
    {"PSMCT32", 0U}, {"PSMCT24", 1U}, {"PSMCT16", 2U},
    {"PSMCT16S", 10U}, {"PSGPU24", 18U}, {"PSMT8", 19U},
    {"PSMT4", 20U}, {"PSMT8H", 27U}, {"PSMT4HL", 36U},
    {"PSMT4HH", 44U}, {"PSMZ32", 48U}, {"PSMZ24", 49U},
    {"PSMZ16", 50U}, {"PSMZ16S", 58U}
};
} // namespace gs

namespace spu2 {
inline constexpr std::uint32_t kIopWindowBase = 0x1F801C00U;
inline constexpr std::uint32_t kIopWindowBytes = 0x00000200U;
inline constexpr std::uint32_t kCore0Base = 0x00000000U;
inline constexpr std::uint32_t kCore1Base = 0x00000400U;
inline constexpr std::uint32_t kCoreRegisterStride = 0x00000400U;
inline constexpr std::uint32_t kRegisterFileBytes = 0x00010000U;
inline constexpr std::uint32_t kSoundRamBytes = 0x00200000U;
inline constexpr std::uint32_t kCoreCount = 2U;
inline constexpr std::uint32_t kVoicesPerCore = 24U;
inline constexpr std::uint32_t kVoiceParameterStride = 0x10U;
inline constexpr std::uint32_t kVoiceAddressStride = 0x0CU;
inline constexpr std::uint32_t kSampleRate = 48000U;
inline constexpr std::uint32_t kPsxModeSampleRate = 44100U;
inline constexpr std::uint32_t kAdpcmWordsPerBlock = 8U;
inline constexpr std::uint32_t kAdpcmSamplesPerBlock = 28U;

inline constexpr RegisterOffset kVoiceParameterRegisters[] = {
    {"VOLL", 0x0000U}, {"VOLR", 0x0002U},
    {"PITCH", 0x0004U}, {"ADSR1", 0x0006U},
    {"ADSR2", 0x0008U}, {"ENVX", 0x000AU},
    {"VOLXL", 0x000CU}, {"VOLXR", 0x000EU}
};

inline constexpr RegisterOffset kVoiceAddressRegisters[] = {
    {"SSA", 0x0000U}, {"LSAX", 0x0004U}, {"NAX", 0x0008U}
};

inline constexpr RegisterOffset kCoreRegisters[] = {
    {"PMON", 0x0180U}, {"NON", 0x0184U},
    {"VMIXL", 0x0188U}, {"VMIXEL", 0x018CU},
    {"VMIXR", 0x0190U}, {"VMIXER", 0x0194U},
    {"MMIX", 0x0198U}, {"ATTR", 0x019AU},
    {"IRQA", 0x019CU}, {"KON", 0x01A0U},
    {"KOFF", 0x01A4U}, {"TSA", 0x01A8U},
    {"ADMAS", 0x01B0U}, {"ESA", 0x02E0U},
    {"EEA", 0x033CU}, {"ENDX", 0x0340U},
    {"STATX", 0x0344U}
};

inline constexpr RegisterOffset kMasterAndEffectsRegisters[] = {
    {"MVOLL", 0x0760U}, {"MVOLR", 0x0762U},
    {"EVOLL", 0x0764U}, {"EVOLR", 0x0766U},
    {"AVOLL", 0x0768U}, {"AVOLR", 0x076AU},
    {"BVOLL", 0x076CU}, {"BVOLR", 0x076EU},
    {"MVOLXL", 0x0770U}, {"MVOLXR", 0x0772U},
    {"IIR_VOL", 0x0774U}, {"COMB1_VOL", 0x0776U},
    {"COMB2_VOL", 0x0778U}, {"COMB3_VOL", 0x077AU},
    {"COMB4_VOL", 0x077CU}, {"WALL_VOL", 0x077EU},
    {"APF1_VOL", 0x0780U}, {"APF2_VOL", 0x0782U},
    {"IN_COEF_L", 0x0784U}, {"IN_COEF_R", 0x0786U}
};

inline constexpr RegisterOffset kSpdifRegisters[] = {
    {"OUT", 0x07C0U}, {"IRQINFO", 0x07C2U},
    {"MODE", 0x07C6U}, {"MEDIA", 0x07C8U},
    {"PROTECT", 0x07CCU}
};

inline constexpr EnumValue kSpdifOutputValues[] = {
    {"OFF", 0x0000U}, {"PCM", 0x0020U}, {"BYPASS", 0x0100U}
};
inline constexpr EnumValue kSpdifModeValues[] = {
    {"PCM", 0x0000U}, {"BYPASS_BITSTREAM", 0x0002U}
};
inline constexpr EnumValue kSpdifMediaValues[] = {
    {"DVD", 0x0000U}, {"CD", 0x0800U}, {"CDVD_MEDIA", 0x0200U}
};
inline constexpr EnumValue kSpdifProtectionValues[] = {
    {"NORMAL", 0x0000U}, {"PROHIBIT", 0x8000U}
};

inline constexpr EnumValue kAdsrPhaseValues[] = {
    {"STOPPED", 0U}, {"ATTACK", 1U}, {"DECAY", 2U},
    {"SUSTAIN", 3U}, {"RELEASE", 4U}
};
} // namespace spu2

namespace iop {
inline constexpr std::uint32_t kIopRamBase = 0x00000000U;
inline constexpr std::uint32_t kIopBiosBase = memory::kBiosRomBase;
inline constexpr std::uint32_t kIopBiosBytes = memory::kBiosRomBytes;
inline constexpr std::uint32_t kIopHardwarePageBytes = 0x1000U;
inline constexpr std::uint32_t kHardwarePage1Base = 0x1F801000U;
inline constexpr std::uint32_t kHardwarePage3Base = 0x1F803000U;
inline constexpr std::uint32_t kHardwarePage3End = 0x1F804000U;
inline constexpr std::uint32_t kCdvdRegisterBase = 0x1F402000U;
inline constexpr AddressRange kCdvdRegisterWindow = {
    "CDVD IOP register window", kCdvdRegisterBase, 0x1F402100U
};

inline constexpr RegisterAddress kCdvdRegisters[] = {
    {"NCMD", 0x1F402004U}, {"NREADY_READ_NDATAIN_WRITE", 0x1F402005U},
    {"ERROR_READ_HOWTO_WRITE", 0x1F402006U}, {"BREAK", 0x1F402007U},
    {"INTR_STAT", 0x1F402008U}, {"WHERE_SELECT", 0x1F402009U},
    {"STATUS", 0x1F40200AU}, {"STATUS_STICKY", 0x1F40200BU},
    {"RTC_MINUTE", 0x1F40200CU}, {"RTC_SECOND", 0x1F40200DU},
    {"RTC_FRAME", 0x1F40200EU}, {"DISC_TYPE", 0x1F40200FU},
    {"SPEED", 0x1F402013U}, {"SCMD", 0x1F402016U},
    {"SREADY", 0x1F402017U}, {"SDATA", 0x1F402018U},
    {"KEY_VALID", 0x1F402038U}, {"KEY_XOR", 0x1F402039U},
    {"DEC_SET", 0x1F40203AU}
};

inline constexpr AddressRange kCdvdKeyRegisterRanges[] = {
    {"KEY0-KEY4", 0x1F402020U, 0x1F402025U},
    {"KEY5-KEY9", 0x1F402028U, 0x1F40202DU},
    {"KEY10-KEY14", 0x1F402030U, 0x1F402035U}
};

inline constexpr BitField kCdvdReadyFields[] = {
    {"ERROR", 0U, 1U, 0x01U},
    {"DEV9_CONNECTED", 2U, 1U, 0x04U},
    {"MECHA_INIT", 3U, 1U, 0x08U},
    {"POWER_OFF_READY", 5U, 1U, 0x20U},
    {"READY", 6U, 1U, 0x40U},
    {"BUSY", 7U, 1U, 0x80U}
};

inline constexpr BitField kCdvdSpindleControlFields[] = {
    {"SPEED", 0U, 3U, 0x07U},
    {"NOMINAL", 6U, 1U, 0x40U},
    {"CAV", 7U, 1U, 0x80U}
};

inline constexpr EnumValue kCdvdNcmdCodes[] = {
    {"NOP", 0x00U}, {"RESET", 0x01U}, {"STANDBY", 0x02U},
    {"STOP", 0x03U}, {"PAUSE", 0x04U}, {"SEEK", 0x05U},
    {"READ", 0x06U}, {"READ_CDDA", 0x07U}, {"DVD_READ", 0x08U},
    {"GET_TOC", 0x09U}, {"CMD_B", 0x0BU}, {"READ_KEY", 0x0CU},
    {"READ_XCDDA", 0x0EU}, {"CHANGE_SPINDLE_CONTROL", 0x0FU}
};

inline constexpr EnumValue kCdvdStatusValues[] = {
    {"STOP", 0x00U}, {"TRAY_OPEN", 0x01U}, {"SPIN", 0x02U},
    {"READ", 0x06U}, {"PAUSE", 0x0AU}, {"SEEK", 0x12U},
    {"EMERGENCY", 0x20U}
};
inline constexpr EnumValue kCdvdInterruptValues[] = {
    {"NONE", 0U}, {"COMMAND_COMPLETE", 0U},
    {"POWER_OFF_READY", 2U}, {"EJECT", 3U}, {"BS_POWER", 4U}
};
inline constexpr EnumValue kCdvdTrayStateValues[] = {
    {"ENGAGED", 0U}, {"DETECTING", 1U}, {"SEEKING", 2U},
    {"EJECT", 3U}, {"OPEN", 4U}
};
inline constexpr EnumValue kCdvdDiscTypeValues[] = {
    {"NO_DISC", 0x00U}, {"DETECTING", 0x01U},
    {"DETECTING_CD", 0x02U}, {"DETECTING_DVD_SINGLE", 0x03U},
    {"DETECTING_DVD_DUAL", 0x04U}, {"UNKNOWN", 0x05U},
    {"PS1_DISC", 0x10U}, {"PS1_CDDA", 0x11U},
    {"PS2_CD", 0x12U}, {"PS2_CDDA", 0x13U},
    {"PS2_DVD", 0x14U}, {"DVD_VIDEO", 0xFEU},
    {"CDDA", 0xFDU}, {"ILLEGAL", 0xFFU}
};
inline constexpr EnumValue kCdvdDiscModeValues[] = {
    {"CDROM", 0U}, {"DVDROM", 1U}
};
inline constexpr EnumValue kCdvdReadSectorModeValues[] = {
    {"MODE_2352", 0U}, {"MODE_2340", 1U}, {"MODE_2328", 2U},
    {"MODE_2048", 3U}, {"MODE_2368", 4U}
};

inline constexpr std::uint32_t kHardwarePage8Base = 0x1F808000U;
inline constexpr std::uint32_t kToolConfigSwitches = 0x1F803100U;
inline constexpr std::uint32_t kToolBoardId = 0x1F803204U;
inline constexpr std::uint8_t kToolConfigSwitchesReadback = 0x00U;
inline constexpr std::uint8_t kToolBoardIdReadback = 0x7CU;

inline constexpr RegisterAddress kCoreRegisters[] = {
    {"SSBUS_SPD_ADDR", 0x1F801000U}, {"SSBUS_PIO_ADDR", 0x1F801004U},
    {"SSBUS_SPD_DELAY", 0x1F801008U}, {"SSBUS_DEV1_DELAY", 0x1F80100CU},
    {"SSBUS_ROM_DELAY", 0x1F801010U}, {"SSBUS_SPU_DELAY", 0x1F801014U},
    {"SSBUS_DEV5_DELAY", 0x1F801018U}, {"SSBUS_PIO_DELAY", 0x1F80101CU},
    {"SSBUS_COM_DELAY", 0x1F801020U}, {"SIO_DATA", 0x1F801040U},
    {"SIO_STAT", 0x1F801044U}, {"SIO_MODE", 0x1F801048U},
    {"SIO_CTRL", 0x1F80104AU}, {"SIO_BAUD", 0x1F80104EU},
    {"RAM_SIZE", 0x1F801060U}, {"ISTAT", 0x1F801070U},
    {"IMASK", 0x1F801074U}, {"ICTRL", 0x1F801078U},
    {"ICFG", 0x1F801450U}, {"DEV9_DATA", 0x1F80146EU},
    {"CDR_DATA0", 0x1F801800U}, {"CDR_DATA1", 0x1F801801U},
    {"CDR_DATA2", 0x1F801802U}, {"CDR_DATA3", 0x1F801803U},
    {"SIO2_TX", 0x1F808260U}, {"SIO2_RX", 0x1F808264U},
    {"SIO2_CTRL", 0x1F808268U}, {"SIO2_CMD_STAT", 0x1F80826CU},
    {"SIO2_PORT_STAT", 0x1F808270U}, {"SIO2_FIFO_STAT", 0x1F808274U},
    {"SIO2_FIFO_TX", 0x1F808278U}, {"SIO2_FIFO_RX", 0x1F80827CU},
    {"SIO2_INTR", 0x1F808280U}
};

inline constexpr IopDmaChannel kIopDmaChannels[] = {
    {0U, 0x1F801080U, 0x1F801084U, 0x1F801088U, 0x1F80108CU},
    {1U, 0x1F801090U, 0x1F801094U, 0x1F801098U, 0x1F80109CU},
    {2U, 0x1F8010A0U, 0x1F8010A4U, 0x1F8010A8U, 0x1F8010ACU},
    {3U, 0x1F8010B0U, 0x1F8010B4U, 0x1F8010B8U, 0x1F8010BCU},
    {4U, 0x1F8010C0U, 0x1F8010C4U, 0x1F8010C8U, 0x1F8010CCU},
    {5U, 0x1F8010D0U, 0x1F8010D4U, 0x1F8010D8U, 0x1F8010DCU},
    {6U, 0x1F8010E0U, 0x1F8010E4U, 0x1F8010E8U, 0x1F8010ECU},
    {7U, 0x1F801500U, 0x1F801504U, 0x1F801508U, 0x1F80150CU},
    {8U, 0x1F801510U, 0x1F801514U, 0x1F801518U, 0x1F80151CU},
    {9U, 0x1F801520U, 0x1F801524U, 0x1F801528U, 0x1F80152CU},
    {10U, 0x1F801530U, 0x1F801534U, 0x1F801538U, 0x1F80153CU},
    {11U, 0x1F801540U, 0x1F801544U, 0x1F801548U, 0x1F80154CU},
    {12U, 0x1F801550U, 0x1F801554U, 0x1F801558U, 0x1F80155CU}
};

inline constexpr RegisterAddress kTimerRegisters[] = {
    {"T0_COUNT", 0x1F801100U}, {"T1_COUNT", 0x1F801110U},
    {"T2_COUNT", 0x1F801120U}, {"T3_COUNT", 0x1F801480U},
    {"T4_COUNT", 0x1F801490U}, {"T5_COUNT", 0x1F8014A0U}
};
} // namespace iop

} // namespace droidsx2::core::ps2::hardware_data
