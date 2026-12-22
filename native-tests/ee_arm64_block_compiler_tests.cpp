#include "droidsx2/core/ps2/ee_arm64_block_compiler.hpp"
#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) { ++failures; std::cerr << "[FAIL] " << message << std::endl; }
}
std::uint32_t special(std::uint32_t rs, std::uint32_t rt, std::uint32_t rd,
                      std::uint32_t function) {
    return (rs << 21U) | (rt << 16U) | (rd << 11U) | function;
}

void testCompilesSafePrefixAndPreservesBranchForInterpreter() {
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80100000U;
    block.instructionCount = 5U;
    block.pageStampCount = 1U;
    block.pageStamps[0] = {0x80100000U, 0x00100000U, 2U, 3U};
    block.hasDelaySlot = true;
    block.endsWithControlFlow = true;
    block.delaySlotIndex = 4U;
    block.instructions[0] = special(1U, 2U, 3U, 0x2DU);
    block.instructions[1] = (0x0EU << 26U) | (3U << 21U) | (4U << 16U) | 0x1234U;
    block.instructions[2] = (0x19U << 26U) | (4U << 21U) | (5U << 16U) | 0xFFFFU;
    block.instructions[3] = (0x05U << 26U) | (1U << 21U) | (2U << 16U) | 1U;
    block.instructions[4] = 0x24060007U;

    const EeArm64CodeImage image = EeArm64BlockCompiler{}.compile(block);
    check(image.status == EeArm64CompileStatus::Compiled,
          "compiler emits a supported straight-line prefix");
    check(image.compiledInstructionCount == 3U && image.sourceInstructionCount == 5U &&
              image.resumePc == 0x8010000CU && image.leavesControlFlowToInterpreter,
          "compiler resumes at the branch PC and leaves branch delay with interpreter");
    check(image.pageStampCount == 1U && image.pageStamps[0].generation == 2U,
          "compiled image retains source page stamp");

    const std::uint32_t expected[] = {
        0xF9400809U, 0xF940100AU, 0x8B0A012BU, 0xF900180BU,
        0xF9401809U, 0xD282468AU, 0xCA0A012BU, 0xF900200BU,
        0xF9402009U, 0x9280000AU, 0x8B0A012BU, 0xF900280BU,
        0xF9411809U, 0x91000D29U, 0xF9011809U,
        0x52800189U, 0x72B00209U, 0xB9022009U, 0xD65F03C0U
    };
    check(image.codeWordCount == sizeof(expected) / sizeof(expected[0]),
          "compiler emits fixed-size AArch64 instruction sequence");
    bool matches = image.codeWordCount == sizeof(expected) / sizeof(expected[0]);
    for (std::size_t index = 0U; matches && index < image.codeWordCount; ++index) {
        matches = image.words[index] == expected[index];
    }
    check(matches, "emitted words match independently assembled AArch64 instructions");
}

void testNorUsesOrThenBitwiseInvert() {
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80004000U;
    block.instructionCount = 1U;
    block.pageStampCount = 1U;
    block.pageStamps[0] = {0x80004000U, 0x00004000U, 7U, 3U};
    block.instructions[0] = special(1U, 2U, 3U, 0x27U); // NOR r3, r1, r2.

    const EeArm64CodeImage image = EeArm64BlockCompiler{}.compile(block);
    check(image.status == EeArm64CompileStatus::Compiled &&
              image.compiledInstructionCount == 1U,
          "NOR compiles as a single R5900 integer operation");
    check(image.codeWordCount > 4U &&
              image.words[2] == 0xAA0A012BU &&
              image.words[3] == 0xAA2B03EBU,
          "NOR emits AArch64 ORR followed by MVN instead of the non-equivalent ORN form");
}

void testLuiSignExtensionAndZeroRegister() {
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80001000U;
    block.instructionCount = 2U;
    block.pageStampCount = 1U;
    block.pageStamps[0] = {0x80001000U, 0x00001000U, 0U, 3U};
    block.instructions[0] = (0x0FU << 26U) | (2U << 16U) | 0xBFC0U;
    block.instructions[1] = special(2U, 0U, 0U, 0x2DU);
    const EeArm64CodeImage image = EeArm64BlockCompiler{}.compile(block);
    check(image.status == EeArm64CompileStatus::Compiled && image.compiledInstructionCount == 2U,
          "LUI and discarded writes to r0 are supported");
    check(image.words[0] == 0xD2B7F80BU && image.words[1] == 0x93407D6BU &&
              image.words[2] == 0xF900100BU,
          "LUI is sign-extended from 32 bits before storing");
    check(image.resumePc == 0x80001008U, "straight-line resume PC advances by two opcodes");
}

void testUnsupportedInstructionProducesInterpreterFallback() {
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80002000U;
    block.instructionCount = 2U;
    block.pageStampCount = 1U;
    block.pageStamps[0] = {0x80002000U, 0x00002000U, 4U, 3U};
    block.instructions[0] = 0x8C220000U;
    block.instructions[1] = 0x24030001U;
    const EeArm64CodeImage image = EeArm64BlockCompiler{}.compile(block);
    check(image.status == EeArm64CompileStatus::UnsupportedFirstInstruction &&
              image.codeWordCount == 0U,
          "unsupported first instruction yields no compiled image");
}

void testUnsupportedTailCompilesOnlyValidatedPrefix() {
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80003000U;
    block.instructionCount = 3U;
    block.pageStampCount = 1U;
    block.pageStamps[0] = {0x80003000U, 0x00003000U, 1U, 3U};
    block.instructions[0] = special(1U, 2U, 3U, 0x2DU);
    block.instructions[1] = 0x8C220000U;
    block.instructions[2] = special(3U, 4U, 5U, 0x2DU);
    const EeArm64CodeImage image = EeArm64BlockCompiler{}.compile(block);
    check(image.status == EeArm64CompileStatus::Partial &&
              image.compiledInstructionCount == 1U && image.resumePc == 0x80003004U,
          "unsupported tail resumes interpreter at the first omitted opcode");
}

void testCodeCacheReusesAndRejectsStaleDecodedSource() {
    EeMemory memory;
    EeCop0 cop0;
    cop0.reset();
    EeMemoryBus bus(memory, cop0);
    EeDecodedBlock block{};
    block.valid = true;
    block.startPc = 0x80104000U;
    block.instructionCount = 1U;
    block.pageStampCount = 1U;
    check(bus.getCodePageStamp(block.startPc, block.pageStamps[0]),
          "capture page stamp for ARM64 code cache test");
    block.instructions[0] = special(1U, 2U, 3U, 0x2DU);
    EeArm64CodeCache cache;

    const auto first = cache.acquire(block, bus, EeArm64BlockCompiler{});
    check(first.image != nullptr && first.status == EeArm64CompileStatus::Compiled,
          "first acquisition stores a generated AArch64 image");
    const auto second = cache.acquire(block, bus, EeArm64BlockCompiler{});
    check(second.image != nullptr && cache.stats().cacheHits == 1U,
          "second acquisition reuses the page-valid image");

    check(bus.write32(block.startPc, 0x00000000U).succeeded(),
          "modify source guest instruction page");
    const auto stale = cache.acquire(block, bus, EeArm64BlockCompiler{});
    check(stale.image == nullptr && stale.status == EeArm64CompileStatus::StaleSourceBlock &&
              cache.stats().invalidatedImages == 1U,
          "changed source page invalidates image and rejects stale decoded opcodes");

    check(bus.getCodePageStamp(block.startPc, block.pageStamps[0]),
          "refresh source stamp after guest code modification");
    block.instructions[0] = special(1U, 2U, 3U, 0x2FU);
    const auto rebuilt = cache.acquire(block, bus, EeArm64BlockCompiler{});
    check(rebuilt.image != nullptr && rebuilt.image->words[2] == 0xCB0A012BU,
          "freshly stamped source can produce a replacement image");
}
} // namespace

int main() {
    testCompilesSafePrefixAndPreservesBranchForInterpreter();
    testNorUsesOrThenBitwiseInvert();
    testLuiSignExtensionAndZeroRegister();
    testUnsupportedInstructionProducesInterpreterFallback();
    testUnsupportedTailCompilesOnlyValidatedPrefix();
    testCodeCacheReusesAndRejectsStaleDecodedSource();
    if (failures != 0) {
        std::cerr << failures << " EE ARM64 compiler test(s) failed." << std::endl;
        return 1;
    }
    std::cout << "All EE ARM64 compiler tests passed." << std::endl;
    return 0;
}
