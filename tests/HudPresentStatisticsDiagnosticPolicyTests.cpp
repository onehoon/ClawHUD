#include "HudPresentStatisticsDiagnosticPolicy.h"

#include <iostream>

using namespace clawhud;

int main()
{
    bool ok = true;
    constexpr std::int32_t eFail = -2147467259;
    constexpr std::int32_t eAccessDenied = -2147024891;
    const auto desktop = HudPresentStatisticsDiagnosticPolicy::Desktop;
    HudPresentStatisticsFailureLog log;
    ok &= log.ShouldLog(desktop, eFail, 0);
    // Each drain may read valid records before failing. Successful reads
    // deliberately do not touch the failure log.
    for (std::uint64_t tick = 1000; tick < 60000; tick += 1000)
    {
        ok &= !log.ShouldLog(desktop, eFail, tick);
        ok &= !log.ShouldLog(desktop, eFail, tick);
    }
    ok &= log.ShouldLog(desktop, eFail, 60000);
    ok &= !log.ShouldLog(desktop, eFail, 60001);
    ok &= log.ShouldLog(desktop, eAccessDenied, 60002);
    ok &= !log.ShouldLog(desktop, eAccessDenied, 60003);
    ok &= log.ShouldLog(desktop, eFail, 60004);
    log = {}; // diagnostic shutdown/recreation
    ok &= log.ShouldLog(desktop, eFail, 60005);

    HudPresentStatisticsFailureLog clawLog;
    const auto claw = HudPresentStatisticsDiagnosticPolicy::LegacyClaw;
    ok &= clawLog.ShouldLog(claw, eFail, 0);
    ok &= clawLog.ShouldLog(claw, eFail, 0);
    ok &= clawLog.ShouldLog(claw, eAccessDenied, 1);

    if (!ok)
        std::cerr << "Present statistics diagnostic policy regression\n";
    return ok ? 0 : 1;
}
