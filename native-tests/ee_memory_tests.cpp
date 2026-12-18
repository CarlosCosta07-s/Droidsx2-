#include "droidsx2/core/ps2/ee_memory.hpp"
#include "droidsx2/core/ps2/ps2_system.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using droidsx2::core::ps2::EeMemory;

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

void testRamAliasesAndWidths() {
    EeMemory memory;
    std::uint32_t readBack = 0;
    check(memory.write32(0x00100000U, 0x78563412U), "write to physical EE RAM");
    check(memory.read32(0x00100000U, readBack) && readBack == 0x78563412U,
          "little-endian 32-bit RAM read/write");
    check(memory.read32(0x80100000U, readBack) && readBack == 0x78563412U,
          "cached alias resolves to the same RAM");
    check(memory.read32(0xA0100000U, readBack) && readBack == 0x78563412U,
          "uncached alias resolves to the same RAM");

    std::uint64_t wide = 0;
    check(memory.write64(0x00100008U, 0x0123456789ABCDEFULL), "64-bit RAM write");
    check(memory.read64(0x00100008U, wide) && wide == 0x0123456789ABCDEFULL,
          "64-bit RAM read");
}

void testScratchpad() {
    EeMemory memory;
    std::uint16_t readBack = 0;
    check(memory.write16(EeMemory::kScratchpadBase + 0x20U, 0xCAFEU), "scratchpad write");
    check(memory.read16(EeMemory::kScratchpadBase + 0x20U, readBack) && readBack == 0xCAFEU,
          "scratchpad read");
}

void testBiosReadOnlyAliases() {
    EeMemory memory;
    std::vector<std::uint8_t> bios(EeMemory::kBiosSize, 0U);
    bios[0] = 0x12U;
    bios[1] = 0x34U;
    bios[2] = 0x56U;
    bios[3] = 0x78U;
    std::string error;
    check(memory.loadBiosBytes(bios.data(), bios.size(), &error), "load a 4 MiB test BIOS");
    check(memory.hasBios(), "BIOS availability state");

    std::uint32_t value = 0;
    check(memory.read32(EeMemory::kBiosBase, value) && value == 0x78563412U,
          "physical BIOS window");
    check(memory.read32(EeMemory::kBiosCachedBase, value) && value == 0x78563412U,
          "cached BIOS alias");
    check(memory.read32(EeMemory::kBiosUncachedBase, value) && value == 0x78563412U,
          "uncached BIOS alias");
    check(!memory.write32(EeMemory::kBiosBase, 0U), "BIOS ROM must reject writes");

    check(!memory.loadBiosBytes(bios.data(), EeMemory::kBiosSize - 1U, &error),
          "reject an undersized BIOS image");
}

void testSystemLifecycle() {
    const std::string path = "/tmp/droidsx2-test-bios.bin";
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        std::vector<std::uint8_t> data(EeMemory::kBiosSize, 0x5AU);
        output.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()));
        check(output.good(), "create temporary BIOS fixture");
    }

    droidsx2::core::ps2::Ps2System system;
    std::string error;
    check(system.initialize(path, &error), "system initializes from a BIOS image");
    check(system.isInitialized(), "system enters the BIOS-loaded state");
    check(system.state() == droidsx2::core::ps2::SystemState::BiosLoaded,
          "system reports BIOS-loaded state");
    system.shutdown();
    check(!system.isInitialized(), "system leaves the initialized state on shutdown");
    check(!system.hasBios(), "shutdown releases the loaded BIOS image");
    std::remove(path.c_str());
}

void testUnmappedAndReset() {
    EeMemory memory;
    std::uint8_t byte = 0;
    check(!memory.read8(0x10000000U, byte), "MMIO is not exposed as ordinary RAM");
    check(!memory.write8(0x10000000U, 0xFFU), "unimplemented MMIO writes fail explicitly");

    check(memory.write8(0x00100000U, 0xA5U), "RAM setup before reset");
    check(memory.write8(EeMemory::kScratchpadBase, 0x5AU), "scratchpad setup before reset");
    memory.reset();
    check(memory.read8(0x00100000U, byte) && byte == 0U, "reset clears EE RAM");
    check(memory.read8(EeMemory::kScratchpadBase, byte) && byte == 0U,
          "reset clears scratchpad");
}
} // namespace

int main() {
    testRamAliasesAndWidths();
    testScratchpad();
    testBiosReadOnlyAliases();
    testSystemLifecycle();
    testUnmappedAndReset();

    if (failures != 0) {
        std::cerr << failures << " native test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 EE memory tests passed.\n";
    return 0;
}
