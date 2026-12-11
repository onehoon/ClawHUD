#pragma once

#include "SupportedHardware.h"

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

constexpr PresentMonInitializationPolicy PresentMonInitializationPolicyFor(
    TelemetrySourcePolicy telemetrySource) noexcept
{
    return telemetrySource == TelemetrySourcePolicy::DesktopLibre
        ? PresentMonInitializationPolicy::FpsOnlyDesktop
        : PresentMonInitializationPolicy::FullClaw;
}
}
