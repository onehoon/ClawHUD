#pragma once

namespace clawhud
{
enum class HudPresentStatisticsDiagnosticPolicy
{
    LegacyClaw,
    Desktop
};

inline bool ShouldLogPresentStatisticsReadFailure(
    HudPresentStatisticsDiagnosticPolicy policy, bool failed,
    bool& failureActive) noexcept
{
    if (!failed)
    {
        failureActive = false;
        return false;
    }
    if (policy == HudPresentStatisticsDiagnosticPolicy::LegacyClaw ||
        !failureActive)
    {
        failureActive = true;
        return true;
    }
    return false;
}
}
