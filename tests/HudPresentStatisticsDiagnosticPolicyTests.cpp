#include "HudPresentStatisticsDiagnosticPolicy.h"

#include <iostream>

using namespace clawhud;

int main()
{
    bool ok = true;
    bool desktopFailureActive = false;
    const auto desktop = HudPresentStatisticsDiagnosticPolicy::Desktop;
    ok &= ShouldLogPresentStatisticsReadFailure(desktop, true,
        desktopFailureActive);
    ok &= !ShouldLogPresentStatisticsReadFailure(desktop, true,
        desktopFailureActive);
    ok &= !ShouldLogPresentStatisticsReadFailure(desktop, false,
        desktopFailureActive);
    ok &= !desktopFailureActive;
    ok &= ShouldLogPresentStatisticsReadFailure(desktop, true,
        desktopFailureActive);

    bool clawFailureActive = false;
    const auto claw = HudPresentStatisticsDiagnosticPolicy::LegacyClaw;
    ok &= ShouldLogPresentStatisticsReadFailure(claw, true, clawFailureActive);
    ok &= ShouldLogPresentStatisticsReadFailure(claw, true, clawFailureActive);
    ok &= !ShouldLogPresentStatisticsReadFailure(claw, false, clawFailureActive);

    if (!ok)
        std::cerr << "Present statistics diagnostic policy regression\n";
    return ok ? 0 : 1;
}
