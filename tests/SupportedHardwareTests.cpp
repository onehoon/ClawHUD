#include "SupportedHardware.h"
#include "A8TelemetryEvidence.h"

#include <algorithm>
#include <iostream>

namespace
{
bool Check(bool condition, const char* message)
{
    if (condition)
        return true;
    std::cerr << "FAILED: " << message << '\n';
    return false;
}
}

int main()
{
    bool ok = true;
    using clawhud::HudDeviceCapabilities;
    using clawhud::HudDeviceModel;
    using clawhud::HudGpuVendor;
    using clawhud::HudDeviceModelCatalog;
    using clawhud::IsHudDeviceModelCatalogValid;
    using clawhud::IsHudDeviceSelectionAdmitted;
    using clawhud::ResolveHudDevice;
    using clawhud::SupportsIntelVrrFix;

    const auto productionModels = HudDeviceModelCatalog();
    ok &= Check(productionModels.size() == 5,
        "catalog retains all four exact MSI identities and the scoped desktop model");
    ok &= Check(IsHudDeviceModelCatalogValid(productionModels),
        "production catalog identities are unique");
    const auto legacyMsiCapabilitiesPreserved = [](const HudDeviceModel& model)
    {
        return model.vendorId == "msi" && model.admittedToProduction &&
            model.capabilities.telemetrySource == clawhud::TelemetrySourcePolicy::Claw &&
            model.capabilities.batterySampling;
    };
    const auto msiModelCount = std::count_if(productionModels.begin(), productionModels.end(),
        legacyMsiCapabilitiesPreserved);
    ok &= Check(msiModelCount == 4,
        "all four existing MSI profiles remain admitted with legacy telemetry and battery policy");
    const HudDeviceModel* a8Candidate = nullptr;
    for (const auto& model : productionModels)
    {
        if (model.modelId == "msi.claw.bz2em")
        {
            a8Candidate = &model;
            break;
        }
    }
    ok &= Check(a8Candidate && a8Candidate->modelId == "msi.claw.bz2em" &&
        a8Candidate->capabilities.expectedGpuVendor == HudGpuVendor::Amd &&
        a8Candidate->admittedToProduction &&
        a8Candidate->capabilities.sensors.msiCpuTemperature &&
        a8Candidate->capabilities.sensors.msiFanRpm &&
        !a8Candidate->capabilities.sensors.msiCpuPackagePower &&
        a8Candidate->capabilities.sensors.msiBatteryDischarge &&
        !a8Candidate->capabilities.intelVrrFix &&
        a8Candidate->capabilities.msiEcFanLayout == clawhud::MsiEcFanLayout::SingleTach &&
        a8Candidate->capabilities.msiEcBatteryCurrentEncoding ==
            clawhud::MsiEcBatteryCurrentEncoding::OnesComplement,
        "A8 exact model permits CPU temperature, single-tach, and its DC battery decoder without Intel VRR");
    ok &= Check(a8Candidate && clawhud::A8TelemetryEvidence::IsEnabledForModel(
            a8Candidate->modelId) &&
        !clawhud::A8TelemetryEvidence::IsEnabledForModel("msi.claw.a2vm.7") &&
        !clawhud::A8TelemetryEvidence::IsEnabledForModel("msi.claw.a2vm.8") &&
        !clawhud::A8TelemetryEvidence::IsEnabledForModel("msi.claw.cg3em") &&
        !clawhud::A8TelemetryEvidence::IsEnabledForModel("synthetic.amd.handheld") &&
        !clawhud::A8TelemetryEvidence::IsEnabledForModel("unknown.model"),
        "only the exact A8 model enables ADLX telemetry");

    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T42") == HardwareSupport::Supported, "MS-1T42 supported");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T52") == HardwareSupport::Supported, "MS-1T52 supported");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T91") == HardwareSupport::Supported, "MS-1T91 supported");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T8K") == HardwareSupport::Supported, "MS-1T8K supported");
    ok &= Check(ClassifyBaseBoardProduct(L"ms-1t42") == HardwareSupport::Supported, "case-insensitive match");
    ok &= Check(ClassifyBaseBoardProduct(L" MS-1T91 ") == HardwareSupport::Supported, "trimmed match");
    ok &= Check(ClassifyBaseBoardProduct(L" ms-1t8k ") == HardwareSupport::Supported,
        "A8 board ID matching ignores case and surrounding whitespace");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T41") == HardwareSupport::Unsupported, "MS-1T41 unsupported");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T92") == HardwareSupport::Unsupported, "MS-1T92 unsupported");
    ok &= Check(ClassifyBaseBoardProduct(L"OTHER-BOARD") == HardwareSupport::Unsupported, "other board unsupported");
    ok &= Check(ClassifyBaseBoardProduct(L"MS-1T420") == HardwareSupport::Unsupported, "fuzzy suffix rejected");
    ok &= Check(ClassifyBaseBoardProduct(L"") == HardwareSupport::Indeterminate, "empty product indeterminate");
    ok &= Check(ClassifyBaseBoardProduct(L"   \t\r\n") == HardwareSupport::Indeterminate, "blank product indeterminate");
    const auto missingProduct = ResolveHudDevice({ {}, {} });
    ok &= Check(missingProduct.status == HardwareSupport::Indeterminate && missingProduct.model == nullptr,
        "missing WMI product data yields no selected model");

    const auto claw7 = ResolveHudDevice({ L"MS-1T42", {} });
    const auto claw8 = ResolveHudDevice({ L"MS-1T52", {} });
    const auto clawcg = ResolveHudDevice({ L"MS-1T91", {} });
    ok &= Check(IsHudDeviceSelectionAdmitted(claw7) && claw7.model->modelId == "msi.claw.a2vm.7",
        "MS-1T42 resolves to its admitted canonical model");
    ok &= Check(IsHudDeviceSelectionAdmitted(claw8) && claw8.model->modelId == "msi.claw.a2vm.8",
        "MS-1T52 resolves to its admitted canonical model");
    ok &= Check(IsHudDeviceSelectionAdmitted(clawcg) && clawcg.model->modelId == "msi.claw.cg3em",
        "MS-1T91 resolves to its admitted canonical model");
    const auto hasExistingIntelPermissions = [](const HudDeviceModel* model)
    {
        return model && model->capabilities.expectedGpuVendor == HudGpuVendor::Intel &&
            model->capabilities.sensors.msiCpuTemperature &&
            model->capabilities.sensors.msiFanRpm &&
            model->capabilities.sensors.msiCpuPackagePower &&
            model->capabilities.sensors.msiBatteryDischarge &&
            model->capabilities.intelVrrFix &&
            model->capabilities.msiEcFanLayout == clawhud::MsiEcFanLayout::DualTach &&
            model->capabilities.msiEcBatteryCurrentEncoding ==
                clawhud::MsiEcBatteryCurrentEncoding::SignedTwosComplement;
    };
    ok &= Check(hasExistingIntelPermissions(claw7.model) &&
        hasExistingIntelPermissions(claw8.model) &&
        hasExistingIntelPermissions(clawcg.model),
        "all existing Intel model capabilities preserve their original permissions");
    ok &= Check(SupportsIntelVrrFix(claw7.model) &&
        SupportsIntelVrrFix(claw8.model) && SupportsIntelVrrFix(clawcg.model),
        "all currently admitted Intel models retain the same VRR eligibility");

    const auto a8 = ResolveHudDevice({ L"MS-1T8K", {} });
    ok &= Check(IsHudDeviceSelectionAdmitted(a8) && a8.model == a8Candidate &&
        a8.model->modelId == "msi.claw.bz2em" &&
        a8.model->capabilities.expectedGpuVendor == HudGpuVendor::Amd,
        "exact A8 board resolves to its admitted production model");
    const auto normalizedA8 = ResolveHudDevice({ L" ms-1t8k ", {} });
    ok &= Check(IsHudDeviceSelectionAdmitted(normalizedA8) &&
        normalizedA8.model->modelId == "msi.claw.bz2em",
        "normalized A8 board resolves to the same model");
    ok &= Check(!SupportsIntelVrrFix(a8.model) && !SupportsIntelVrrFix(nullptr),
        "A8 and missing model cannot enable Intel VRR");

    const auto desktop = ResolveHudDevice({
        L"B650M K", L"Gigabyte Technology Co., Ltd." });
    ok &= Check(IsHudDeviceSelectionAdmitted(desktop) &&
        desktop.model->modelId == "gigabyte.b650m-k.desktop" &&
        desktop.model->familyId == "desktop.gigabyte.am5" &&
        desktop.model->capabilities.expectedGpuVendor == HudGpuVendor::Nvidia &&
        desktop.model->capabilities.telemetrySource ==
            clawhud::TelemetrySourcePolicy::DesktopLibre &&
        !desktop.model->capabilities.batterySampling &&
        !desktop.model->capabilities.sensors.msiCpuTemperature &&
        !desktop.model->capabilities.sensors.msiFanRpm &&
        !desktop.model->capabilities.sensors.msiCpuPackagePower &&
        !desktop.model->capabilities.sensors.msiBatteryDischarge &&
        !desktop.model->capabilities.intelVrrFix &&
        !SupportsIntelVrrFix(desktop.model),
        "exact Gigabyte desktop profile disables Claw EC, battery, and Intel VRR policy");
    ok &= Check(!clawhud::IsHudDeviceSupportedInLaunchMode(desktop, true) &&
        clawhud::IsHudDeviceSupportedInLaunchMode(desktop, false),
        "desktop profile is standalone-only while existing model admission remains mode-agnostic");
    const auto wrongDesktopManufacturer = ResolveHudDevice({
        L"B650M K", L"Other Manufacturer" });
    const auto missingDesktopManufacturer = ResolveHudDevice({ L"B650M K", {} });
    const auto unknownDesktop = ResolveHudDevice({
        L"B650M K WIFI", L"Gigabyte Technology Co., Ltd." });
    ok &= Check(wrongDesktopManufacturer.status == HardwareSupport::Unsupported &&
        !wrongDesktopManufacturer.model &&
        missingDesktopManufacturer.status == HardwareSupport::Indeterminate &&
        unknownDesktop.status == HardwareSupport::Unsupported,
        "desktop rejects wrong/unknown boards and treats missing manufacturer as indeterminate");
    ok &= Check(clawhud::UsesClawHardwareTelemetry(
            clawhud::TelemetrySourcePolicy::Claw) &&
        !clawhud::UsesClawHardwareTelemetry(
            clawhud::TelemetrySourcePolicy::DesktopLibre),
        "desktop sampling policy blocks every Claw hardware telemetry path");

    constexpr HudDeviceCapabilities kSyntheticAmdCapabilities{
        HudGpuVendor::Amd, {}, false };
    constexpr HudDeviceModel kSyntheticAmd{
        "synthetic.amd.handheld", "synthetic", "synthetic.handheld", "Synthetic AMD",
        L"SYNTHETIC-AMD", L"Synthetic", true, kSyntheticAmdCapabilities};
    ok &= Check(!SupportsIntelVrrFix(&kSyntheticAmd),
        "an admitted synthetic AMD model without the capability cannot schedule Intel VRR work");

    constexpr HudDeviceCapabilities kSyntheticVendorCapabilities{
        HudGpuVendor::Nvidia, {}, false };
    constexpr HudDeviceModel kSyntheticVendors[] =
    {
        { "vendor-a.handheld.sameboard", "vendor-a", "vendor-a.handheld", "Vendor A",
            L"SHARED-BOARD", L"Vendor A", true, kSyntheticVendorCapabilities },
        { "vendor-b.handheld.sameboard", "vendor-b", "vendor-b.handheld", "Vendor B",
            L"SHARED-BOARD", L"Vendor B", true, kSyntheticVendorCapabilities },
    };
    ok &= Check(IsHudDeviceModelCatalogValid(kSyntheticVendors),
        "synthetic cross-vendor rules can share a board product when manufacturers differ");
    const auto vendorA = ResolveHudDevice({ L"shared-board", L" vendor a " }, kSyntheticVendors);
    const auto vendorB = ResolveHudDevice({ L"SHARED-BOARD", L"VENDOR B" }, kSyntheticVendors);
    ok &= Check(IsHudDeviceSelectionAdmitted(vendorA) && vendorA.model->vendorId == "vendor-a",
        "exact synthetic manufacturer admits only Vendor A model");
    ok &= Check(IsHudDeviceSelectionAdmitted(vendorB) && vendorB.model->vendorId == "vendor-b",
        "exact synthetic manufacturer admits only Vendor B model");
    const auto missingManufacturer = ResolveHudDevice({ L"SHARED-BOARD", {} }, kSyntheticVendors);
    ok &= Check(missingManufacturer.status == HardwareSupport::Indeterminate &&
        missingManufacturer.model == nullptr,
        "missing required manufacturer fails closed as indeterminate");
    const auto wrongManufacturer = ResolveHudDevice({ L"SHARED-BOARD", L"Other Vendor" }, kSyntheticVendors);
    ok &= Check(wrongManufacturer.status == HardwareSupport::Unsupported && wrongManufacturer.model == nullptr,
        "wrong required manufacturer cannot admit a model");

    constexpr HudDeviceModel kAmbiguousRules[] =
    {
        { "ambiguous.one", "vendor-a", "vendor-a.family", "One",
            L"AMBIGUOUS-BOARD", L"Vendor A", true, kSyntheticVendorCapabilities },
        { "ambiguous.two", "vendor-b", "vendor-b.family", "Two",
            L"AMBIGUOUS-BOARD", L"Vendor A", true, kSyntheticVendorCapabilities },
    };
    const auto ambiguous = ResolveHudDevice({ L"AMBIGUOUS-BOARD", L"Vendor A" }, kAmbiguousRules);
    ok &= Check(ambiguous.status == HardwareSupport::Indeterminate && ambiguous.model == nullptr,
        "ambiguous exact matches fail closed without choosing the first row");
    ok &= Check(!IsHudDeviceModelCatalogValid(kAmbiguousRules),
        "catalog validation rejects overlapping matching rules");

    constexpr HudDeviceModel kBroadAndScopedRules[] =
    {
        { "legacy.board-only", "vendor-a", "vendor-a.family", "Legacy",
            L"SHARED-RULE-BOARD", {}, true, kSyntheticVendorCapabilities },
        { "scoped.vendor-a", "vendor-a", "vendor-a.family", "Scoped",
            L"SHARED-RULE-BOARD", L"Vendor A", true, kSyntheticVendorCapabilities },
    };
    const auto overlapping = ResolveHudDevice(
        { L"SHARED-RULE-BOARD", L"Vendor B" }, kBroadAndScopedRules);
    ok &= Check(overlapping.status == HardwareSupport::Indeterminate && overlapping.model == nullptr,
        "overlapping board-only and manufacturer rules fail closed even on a mismatch");

    const auto gpuOnly = ResolveHudDevice({ L"UNREGISTERED-BOARD", L"NVIDIA" });
    ok &= Check(gpuOnly.status == HardwareSupport::Unsupported && gpuOnly.model == nullptr,
        "GPU vendor alone never admits an unregistered board");
    ok &= Check(!IsHudDeviceSelectionAdmitted({ HardwareSupport::Supported, nullptr }),
        "supported status without a model cannot pass startup admission");
    const auto unregistered = ResolveHudDevice({ L"UNKNOWN-BOARD", L"Unknown Maker" });
    ok &= Check(unregistered.status == HardwareSupport::Unsupported && unregistered.model == nullptr,
        "unknown vendor and board remain unsupported");
    return ok ? 0 : 1;
}
