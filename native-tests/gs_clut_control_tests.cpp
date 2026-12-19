#include "droidsx2/core/ps2/gs_clut_control.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
using namespace droidsx2::core::ps2;

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::uint64_t makeTex0(std::uint8_t psm,
                       std::uint16_t cbp,
                       std::uint8_t cld) {
    return (static_cast<std::uint64_t>(psm) << 20U) |
           (static_cast<std::uint64_t>(cbp & 0x3FFFU) << 37U) |
           (static_cast<std::uint64_t>(cld & 0x07U) << 61U);
}

void testIndexedFormatsAreRecognized() {
    GsClutControl control;
    constexpr std::array<std::uint8_t, 5U> indexedPsms{
        0x13U, 0x14U, 0x1BU, 0x24U, 0x2CU
    };
    for (const std::uint8_t psm : indexedPsms) {
        const auto decision = control.evaluate(makeTex0(psm, 0x123U, 1U));
        check(decision.action == GsClutLoadAction::Load &&
                  decision.basePointer == 0x123U,
              "CLD 1 requests a load for each indexed GS PSM");
    }
}

void testCbpCacheUpdatesAreTransactional() {
    GsClutControl control;
    auto decision = control.evaluate(makeTex0(0x13U, 0x111U, 2U));
    check(decision.action == GsClutLoadAction::LoadAndUpdateCbp0 &&
              control.cachedCbp0() == 0U,
          "CLD 2 returns a CBP0 update decision without committing it");
    control.commit(decision);
    check(control.cachedCbp0() == 0x111U,
          "committing a CLD 2 load updates CBP0");

    decision = control.evaluate(makeTex0(0x14U, 0x222U, 3U));
    check(decision.action == GsClutLoadAction::LoadAndUpdateCbp1 &&
              control.cachedCbp1() == 0U,
          "CLD 3 returns a CBP1 update decision without committing it");
    control.commit(decision);
    check(control.cachedCbp1() == 0x222U,
          "committing a CLD 3 load updates CBP1");

    decision = control.evaluate(makeTex0(0x13U, 0x111U, 4U));
    check(!decision.loads(), "CLD 4 skips a CBP0 cache hit");
    decision = control.evaluate(makeTex0(0x13U, 0x112U, 4U));
    check(decision.action == GsClutLoadAction::LoadAndUpdateCbp0,
          "CLD 4 marks CBP0 for update on a miss");
    control.commit(decision);
    check(control.cachedCbp0() == 0x112U,
          "committing a CLD 4 miss updates CBP0");

    decision = control.evaluate(makeTex0(0x13U, 0x222U, 5U));
    check(!decision.loads(), "CLD 5 skips a CBP1 cache hit");
    decision = control.evaluate(makeTex0(0x13U, 0x223U, 5U));
    check(decision.action == GsClutLoadAction::LoadAndUpdateCbp1,
          "CLD 5 marks CBP1 for update on a miss");
    control.commit(decision);
    check(control.cachedCbp1() == 0x223U,
          "committing a CLD 5 miss updates CBP1");

    decision = control.evaluate(makeTex0(0x13U, 0x112U, 1U));
    control.commit(decision);
    check(control.cachedCbp0() == 0x112U && control.cachedCbp1() == 0x223U,
          "CLD 1 reloads without changing either CBP pointer");
}

void testNoLoadModesAndReset() {
    GsClutControl control;
    auto decision = control.evaluate(makeTex0(0x13U, 0x345U, 2U));
    control.commit(decision);
    decision = control.evaluate(makeTex0(0x13U, 0x456U, 3U));
    control.commit(decision);

    constexpr std::array<std::uint8_t, 3U> noLoadCld{0U, 6U, 7U};
    for (const std::uint8_t cld : noLoadCld) {
        check(!control.evaluate(makeTex0(0x13U, 0x777U, cld)).loads(),
              "CLD 0, 6 and 7 do not request a palette load");
    }
    constexpr std::array<std::uint8_t, 4U> nonIndexedPsms{
        0x00U, 0x02U, 0x0AU, 0x30U
    };
    for (const std::uint8_t psm : nonIndexedPsms) {
        check(!control.evaluate(makeTex0(psm, 0x777U, 2U)).loads(),
              "non-indexed PSM values do not request a CLUT load");
    }
    check(control.cachedCbp0() == 0x345U &&
              control.cachedCbp1() == 0x456U,
          "ignored writes preserve CBP cache state");
    control.reset();
    check(control.cachedCbp0() == 0U && control.cachedCbp1() == 0U,
          "reset clears both cached CLUT base pointers");
}
} // namespace

int main() {
    testIndexedFormatsAreRecognized();
    testCbpCacheUpdatesAreTransactional();
    testNoLoadModesAndReset();
    if (failures != 0) {
        std::cerr << failures << " CLUT control test(s) failed.\n";
        return 1;
    }
    std::cout << "All Droidsx2 GS CLUT control tests passed.\n";
    return 0;
}
