#pragma once

#include <cstdint>

namespace clawhud
{
enum class HudPresentStatisticsDiagnosticPolicy
{
    LegacyClaw,
    Desktop
};

// E_FAIL is not assumed to mean an empty queue. Keep failures visible,
// but bound repeated identical warnings independently of successful reads.
struct HudPresentStatisticsFailureLog
{
    bool logged{};
    std::int32_t lastHr{};
    std::uint64_t lastLoggedAtMs{};

    bool ShouldLog(HudPresentStatisticsDiagnosticPolicy policy,
        std::int32_t hr, std::uint64_t nowMs) noexcept
    {
        if (policy == HudPresentStatisticsDiagnosticPolicy::LegacyClaw)
            return true;
        if (!logged || lastHr != hr || nowMs - lastLoggedAtMs >= 60000)
        {
            logged = true;
            lastHr = hr;
            lastLoggedAtMs = nowMs;
            return true;
        }
        return false;
    }
};
}
