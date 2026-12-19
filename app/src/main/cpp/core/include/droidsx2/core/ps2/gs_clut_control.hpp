#pragma once

#include <cstdint>

namespace droidsx2::core::ps2 {

enum class GsClutLoadAction : std::uint8_t {
    None,
    Load,
    LoadAndUpdateCbp0,
    LoadAndUpdateCbp1
};

struct GsClutLoadDecision final {
    GsClutLoadAction action = GsClutLoadAction::None;
    std::uint16_t basePointer = 0U;

    constexpr bool loads() const noexcept {
        return action != GsClutLoadAction::None;
    }
};

/**
 * Decodes TEX0's CLD policy without mutating the CBP caches.
 * Commit a decision only after its palette row has been loaded successfully.
 */
class GsClutControl final {
public:
    constexpr void reset() noexcept {
        cbp0_ = 0U;
        cbp1_ = 0U;
    }

    constexpr std::uint16_t cachedCbp0() const noexcept { return cbp0_; }
    constexpr std::uint16_t cachedCbp1() const noexcept { return cbp1_; }

    constexpr GsClutLoadDecision evaluate(std::uint64_t tex0) const noexcept {
        const auto psm = static_cast<std::uint8_t>((tex0 >> 20U) & 0x3FU);
        if (!isIndexedPsm(psm)) {
            return {};
        }

        const auto cbp = static_cast<std::uint16_t>((tex0 >> 37U) & 0x3FFFU);
        const auto cld = static_cast<std::uint8_t>((tex0 >> 61U) & 0x07U);
        switch (cld) {
        case 0U:
        case 6U:
        case 7U:
            return {};
        case 1U:
            return {GsClutLoadAction::Load, cbp};
        case 2U:
            return {GsClutLoadAction::LoadAndUpdateCbp0, cbp};
        case 3U:
            return {GsClutLoadAction::LoadAndUpdateCbp1, cbp};
        case 4U:
            return cbp != cbp0_
                ? GsClutLoadDecision{GsClutLoadAction::LoadAndUpdateCbp0, cbp}
                : GsClutLoadDecision{};
        case 5U:
            return cbp != cbp1_
                ? GsClutLoadDecision{GsClutLoadAction::LoadAndUpdateCbp1, cbp}
                : GsClutLoadDecision{};
        default:
            return {};
        }
    }

    constexpr void commit(const GsClutLoadDecision& decision) noexcept {
        switch (decision.action) {
        case GsClutLoadAction::LoadAndUpdateCbp0:
            cbp0_ = decision.basePointer;
            break;
        case GsClutLoadAction::LoadAndUpdateCbp1:
            cbp1_ = decision.basePointer;
            break;
        case GsClutLoadAction::None:
        case GsClutLoadAction::Load:
        default:
            break;
        }
    }

private:
    static constexpr bool isIndexedPsm(std::uint8_t psm) noexcept {
        return psm == 0x13U || psm == 0x14U || psm == 0x1BU ||
               psm == 0x24U || psm == 0x2CU;
    }

    std::uint16_t cbp0_ = 0U;
    std::uint16_t cbp1_ = 0U;
};

} // namespace droidsx2::core::ps2
