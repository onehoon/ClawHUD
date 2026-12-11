#pragma once

namespace clawhud
{
enum class PresentMonInitializationPolicy
{
    FullClaw,
    FpsOnlyDesktop
};

constexpr bool ShouldInitializePresentMonSystemTelemetry(
    PresentMonInitializationPolicy policy) noexcept
{
    return policy == PresentMonInitializationPolicy::FullClaw;
}
}
