# ClawHUD test targets. Relocated verbatim from the root CMakeLists.txt
# if(BUILD_TESTING) block (R8). The root file owns the BUILD_TESTING
# condition and includes this file; declarations here are unchanged.

include("${CMAKE_CURRENT_LIST_DIR}/Tma2027VrrTests.cmake")


    add_executable(ClawHUD.DesktopHudTests
        tests/DesktopHudTests.cpp
        src/ClawHUD/HudModel.cpp
        src/ClawHUD/DesktopHudFormatter.cpp
        src/ClawHUD/DesktopTelemetryController.cpp
        src/ClawHUD/LibreHttpClient.cpp
        src/ClawHUD/LibreSensorParser.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.DesktopHudTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DesktopHudTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.DesktopHudTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.DesktopHudTests PRIVATE
        nlohmann_json::nlohmann_json winhttp shell32 ole32 user32)
    set_target_properties(ClawHUD.DesktopHudTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DesktopHudTests COMMAND ClawHUD.DesktopHudTests)

    add_executable(ClawHUD.LibreTelemetryTests
        tests/LibreTelemetryTests.cpp
        src/ClawHUD/LibreHttpClient.cpp
        src/ClawHUD/LibreSensorParser.cpp)
    target_compile_features(ClawHUD.LibreTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.LibreTelemetryTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.LibreTelemetryTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.LibreTelemetryTests PRIVATE nlohmann_json::nlohmann_json winhttp)
    set_target_properties(ClawHUD.LibreTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.LibreTelemetryTests COMMAND ClawHUD.LibreTelemetryTests)

    add_executable(ClawHUD.HudModelTests
        tests/HudModelTests.cpp
        src/ClawHUD/HudModel.cpp)
    target_compile_features(ClawHUD.HudModelTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.HudModelTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.HudModelTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudModelTests COMMAND ClawHUD.HudModelTests)

    add_executable(ClawHUD.LaunchModeTests
        tests/LaunchModeTests.cpp
        src/ClawHUD/LaunchMode.cpp)
    target_compile_features(ClawHUD.LaunchModeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.LaunchModeTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.LaunchModeTests PRIVATE src/ClawHUD src/shared)
    set_target_properties(ClawHUD.LaunchModeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.LaunchModeTests COMMAND ClawHUD.LaunchModeTests)

    add_executable(ClawHUD.EcHelperLifetimePolicyTests
        tests/EcHelperLifetimePolicyTests.cpp)
    target_compile_features(ClawHUD.EcHelperLifetimePolicyTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.EcHelperLifetimePolicyTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.EcHelperLifetimePolicyTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.EcHelperLifetimePolicyTests
        COMMAND ClawHUD.EcHelperLifetimePolicyTests)

    add_executable(ClawHUD.EcHelperClientLifetimeTests
        tests/EcHelperClientLifetimeTests.cpp
        src/ClawHUD/EcHelperClient.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.EcHelperClientLifetimeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.EcHelperClientLifetimeTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
        CLAWHUD_RUNTIME_LOGGER_TESTS CLAWHUD_EC_HELPER_CLIENT_TESTS)
    target_include_directories(ClawHUD.EcHelperClientLifetimeTests PRIVATE
        src/ClawHUD src/shared)
    target_link_libraries(ClawHUD.EcHelperClientLifetimeTests PRIVATE shell32 ole32)
    set_target_properties(ClawHUD.EcHelperClientLifetimeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.EcHelperClientLifetimeTests
        COMMAND ClawHUD.EcHelperClientLifetimeTests)

    add_executable(ClawHUD.ControlProtocolTests
        tests/ClawHudControlCodecTests.cpp
        src/shared/ClawHudControlCodec.cpp)
    target_compile_features(ClawHUD.ControlProtocolTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.ControlProtocolTests PRIVATE src/shared)
    set_target_properties(ClawHUD.ControlProtocolTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.ControlProtocolTests COMMAND ClawHUD.ControlProtocolTests)

    add_executable(ClawHUD.RuntimeControlDispatchTests
        tests/RuntimeControlDispatchTests.cpp
        src/ClawHUD/RuntimeControlDispatchBridge.cpp
        src/ClawHUD/RuntimeControlWireMapping.cpp
        src/ClawHUD/HudModel.cpp
        src/shared/ClawHudControlCodec.cpp)
    target_compile_features(ClawHUD.RuntimeControlDispatchTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.RuntimeControlDispatchTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.RuntimeControlDispatchTests PRIVATE src/ClawHUD src/shared)
    set_target_properties(ClawHUD.RuntimeControlDispatchTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.RuntimeControlDispatchTests COMMAND ClawHUD.RuntimeControlDispatchTests)

    add_executable(ClawHUD.RuntimeControlPipeServerTests
        tests/RuntimeControlPipeServerTests.cpp
        src/ClawHUD/RuntimeControlPipeServer.cpp
        src/ClawHUD/RuntimeControlPipeSecurity.cpp
        src/ClawHUD/RuntimeControlDispatchBridge.cpp
        src/ClawHUD/RuntimeControlWireMapping.cpp
        src/ClawHUD/HudModel.cpp
        src/ClawHUD/RuntimeLogger.cpp
        src/shared/ClawHudControlCodec.cpp)
    target_compile_features(ClawHUD.RuntimeControlPipeServerTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.RuntimeControlPipeServerTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.RuntimeControlPipeServerTests PRIVATE src/ClawHUD src/shared)
    target_link_libraries(ClawHUD.RuntimeControlPipeServerTests PRIVATE advapi32 shell32 ole32)
    set_target_properties(ClawHUD.RuntimeControlPipeServerTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.RuntimeControlPipeServerTests COMMAND ClawHUD.RuntimeControlPipeServerTests)
    set_tests_properties(ClawHUD.RuntimeControlPipeServerTests PROPERTIES TIMEOUT 60)

    add_executable(ClawHUD.RuntimeLoggerTests
        tests/RuntimeLoggerTests.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.RuntimeLoggerTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.RuntimeLoggerTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.RuntimeLoggerTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.RuntimeLoggerTests PRIVATE shell32 ole32)
    set_target_properties(ClawHUD.RuntimeLoggerTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.RuntimeLoggerTests COMMAND ClawHUD.RuntimeLoggerTests)

    add_executable(ClawHUD.A8TelemetryEvidenceTests
        tests/A8TelemetryEvidenceTests.cpp
        src/ClawHUD/A8TelemetryEvidence.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.A8TelemetryEvidenceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.A8TelemetryEvidenceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.A8TelemetryEvidenceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.A8TelemetryEvidenceTests PRIVATE shell32 ole32)
    set_target_properties(ClawHUD.A8TelemetryEvidenceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.A8TelemetryEvidenceTests COMMAND ClawHUD.A8TelemetryEvidenceTests)

    add_executable(ClawHUD.AmdAdlxPowerTelemetryTests
        tests/AmdAdlxPowerTelemetryTests.cpp
        src/ClawHUD/AmdAdlxPowerTelemetry.cpp)
    target_compile_features(ClawHUD.AmdAdlxPowerTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.AmdAdlxPowerTelemetryTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_ADLX_POWER_TELEMETRY_TESTS)
    target_include_directories(ClawHUD.AmdAdlxPowerTelemetryTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.AmdAdlxPowerTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.AmdAdlxPowerTelemetryTests
        COMMAND ClawHUD.AmdAdlxPowerTelemetryTests)

    add_executable(ClawHUD.A8AdlxPowerSessionStateTests
        tests/A8AdlxPowerSessionStateTests.cpp)
    target_compile_features(ClawHUD.A8AdlxPowerSessionStateTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.A8AdlxPowerSessionStateTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.A8AdlxPowerSessionStateTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.A8AdlxPowerSessionStateTests COMMAND ClawHUD.A8AdlxPowerSessionStateTests)

    add_executable(ClawHUD.EcHelperClientRuntimeLoggingTests
        tests/EcHelperClientRuntimeLoggingTests.cpp
        src/ClawHUD/EcHelperClient.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.EcHelperClientRuntimeLoggingTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.EcHelperClientRuntimeLoggingTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.EcHelperClientRuntimeLoggingTests PRIVATE
        src/ClawHUD src/shared)
    target_link_libraries(ClawHUD.EcHelperClientRuntimeLoggingTests PRIVATE shell32 ole32)
    set_target_properties(ClawHUD.EcHelperClientRuntimeLoggingTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.EcHelperClientRuntimeLoggingTests
        COMMAND ClawHUD.EcHelperClientRuntimeLoggingTests)

    add_executable(ClawHUD.HudRendererTests
        tests/HudRendererTests.cpp
        src/ClawHUD/HudRenderer.cpp
        src/ClawHUD/DesktopHudFormatter.cpp
        src/ClawHUD/RuntimeLogger.cpp
        src/ClawHUD/HudWindowGeometry.cpp
        src/ClawHUD/HudModel.cpp)
    target_compile_features(ClawHUD.HudRendererTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.HudRendererTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
        CLAWHUD_TEST_UNISPACE_PATH=L"${CMAKE_SOURCE_DIR}/third_party/unispace/Unispace.otf")
    target_include_directories(ClawHUD.HudRendererTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.HudRendererTests PRIVATE d2d1 dwrite d3d11 dxgi shell32 ole32)
    set_target_properties(ClawHUD.HudRendererTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudRendererTests COMMAND ClawHUD.HudRendererTests)

    add_executable(ClawHUD.FpsStaleHoldTests
        tests/FpsStaleHoldTests.cpp
        src/ClawHUD/FpsStaleHold.cpp)
    target_compile_features(ClawHUD.FpsStaleHoldTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.FpsStaleHoldTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.FpsStaleHoldTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.FpsStaleHoldTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.FpsStaleHoldTests COMMAND ClawHUD.FpsStaleHoldTests)

    add_executable(ClawHUD.Win32FormatTests
        tests/Win32FormatTests.cpp
        src/ClawHUD/Win32Format.cpp)
    target_compile_features(ClawHUD.Win32FormatTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.Win32FormatTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.Win32FormatTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.Win32FormatTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.Win32FormatTests COMMAND ClawHUD.Win32FormatTests)

    add_executable(ClawHUD.ProcessLivenessTests
        tests/ProcessLivenessTests.cpp
        src/ClawHUD/ProcessLiveness.cpp)
    target_compile_features(ClawHUD.ProcessLivenessTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.ProcessLivenessTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.ProcessLivenessTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.ProcessLivenessTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.ProcessLivenessTests COMMAND ClawHUD.ProcessLivenessTests)

    add_executable(ClawHUD.HudTelemetryAggregatorTests
        tests/HudTelemetryAggregatorTests.cpp
        src/ClawHUD/HudTelemetryAggregator.cpp
        src/ClawHUD/HudModel.cpp)
    target_compile_features(ClawHUD.HudTelemetryAggregatorTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.HudTelemetryAggregatorTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.HudTelemetryAggregatorTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.HudTelemetryAggregatorTests PRIVATE user32)
    set_target_properties(ClawHUD.HudTelemetryAggregatorTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudTelemetryAggregatorTests COMMAND ClawHUD.HudTelemetryAggregatorTests)

    add_executable(ClawHUD.HudSettingsStoreTests
        tests/HudSettingsStoreTests.cpp
        src/ClawHUD/HudSettingsStore.cpp
        src/ClawHUD/HudSize.cpp
        src/ClawHUD/HudModel.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.HudSettingsStoreTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.HudSettingsStoreTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_RUNTIME_LOGGER_TESTS)
    target_include_directories(ClawHUD.HudSettingsStoreTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.HudSettingsStoreTests PRIVATE shell32 ole32 user32)
    set_target_properties(ClawHUD.HudSettingsStoreTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudSettingsStoreTests COMMAND ClawHUD.HudSettingsStoreTests)

    add_executable(ClawHUD.AlwaysModeFpsTargetTests
        tests/AlwaysModeFpsTargetTests.cpp
        src/ClawHUD/AlwaysModeFpsTarget.cpp
        src/ClawHUD/HudModel.cpp)
    target_compile_features(ClawHUD.AlwaysModeFpsTargetTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.AlwaysModeFpsTargetTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.AlwaysModeFpsTargetTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.AlwaysModeFpsTargetTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.AlwaysModeFpsTargetTests COMMAND ClawHUD.AlwaysModeFpsTargetTests)

    add_executable(ClawHUD.ProductionTargetPolicyTests
        tests/ProductionTargetPolicyTests.cpp
        src/ClawHUD/ProductionTargetPolicy.cpp)
    target_compile_features(ClawHUD.ProductionTargetPolicyTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.ProductionTargetPolicyTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.ProductionTargetPolicyTests PRIVATE user32)
    set_target_properties(ClawHUD.ProductionTargetPolicyTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.ProductionTargetPolicyTests COMMAND ClawHUD.ProductionTargetPolicyTests)

    add_executable(ClawHUD.AffectedPanelDetectorTests
        tests/AffectedPanelDetectorTests.cpp
        src/ClawHUD/Tweaks/IntelVrr/AffectedPanelDetector.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelDisplayPathProbe.cpp
        src/ClawHUD/Tweaks/IntelVrr/Lg27gs65fVrrRangeTweak.cpp)
    target_compile_features(ClawHUD.AffectedPanelDetectorTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.AffectedPanelDetectorTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.AffectedPanelDetectorTests PRIVATE
        src/ClawHUD)
    target_link_libraries(ClawHUD.AffectedPanelDetectorTests PRIVATE
        user32 wbemuuid ole32 oleaut32)
    set_target_properties(ClawHUD.AffectedPanelDetectorTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.AffectedPanelDetectorTests
        COMMAND ClawHUD.AffectedPanelDetectorTests)

    add_executable(ClawHUD.IntelVrrRangeTweakTests
        tests/IntelVrrRangeTweakTests.cpp
        src/ClawHUD/Tweaks/IntelVrr/AffectedPanelDetector.cpp
        src/ClawHUD/Tweaks/IntelVrr/Tma2027VrrPolicy.cpp
        src/ClawHUD/Tweaks/IntelVrr/Tma2027VrrEvidence.cpp
        src/ClawHUD/Tweaks/IntelVrr/IntelVrrRangeTweak.cpp
        src/ClawHUD/Tweaks/IntelVrr/Lg27gs65fVrrRangeTweak.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelDisplayPathProbe.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelVrrTargetStateProbe.cpp
        src/ClawHUD/Tweaks/IntelVrr/IntelVrrResultStore.cpp
        src/ClawHUD/Tweaks/IntelVrr/IntelVrrRunResult.cpp)
    target_compile_features(ClawHUD.IntelVrrRangeTweakTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.IntelVrrRangeTweakTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.IntelVrrRangeTweakTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.IntelVrrRangeTweakTests PRIVATE wbemuuid ole32 oleaut32 shell32 user32 gdi32 bcrypt)
    set_target_properties(ClawHUD.IntelVrrRangeTweakTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.IntelVrrRangeTweakTests COMMAND ClawHUD.IntelVrrRangeTweakTests)

    add_executable(ClawHUD.VrrDiagnosticLoggerTests
        tests/VrrDiagnosticLoggerTests.cpp
        src/ClawHUD/Tweaks/VrrDiagnosticLogger.cpp)
    target_compile_features(ClawHUD.VrrDiagnosticLoggerTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.VrrDiagnosticLoggerTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_VRR_DIAGNOSTIC_LOGGER_TESTS)
    target_include_directories(ClawHUD.VrrDiagnosticLoggerTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.VrrDiagnosticLoggerTests PRIVATE shell32 ole32)
    set_target_properties(ClawHUD.VrrDiagnosticLoggerTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.VrrDiagnosticLoggerTests COMMAND ClawHUD.VrrDiagnosticLoggerTests)

    add_executable(ClawHUD.TweakStartupCoordinatorTests tests/TweakStartupCoordinatorTests.cpp)
    target_compile_features(ClawHUD.TweakStartupCoordinatorTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.TweakStartupCoordinatorTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.TweakStartupCoordinatorTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.TweakStartupCoordinatorTests COMMAND ClawHUD.TweakStartupCoordinatorTests)

    add_executable(ClawHUD.WindowsDrrDisableTests
        tests/WindowsDrrDisableTests.cpp
        src/ClawHUD/Tweaks/WindowsDrr/WindowsDrrDisable.cpp
        src/ClawHUD/Tweaks/VrrDiagnosticLogger.cpp)
    target_compile_features(ClawHUD.WindowsDrrDisableTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowsDrrDisableTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_VRR_DIAGNOSTIC_LOGGER_TESTS)
    target_include_directories(ClawHUD.WindowsDrrDisableTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowsDrrDisableTests PRIVATE user32 shell32 ole32)
    set_target_properties(ClawHUD.WindowsDrrDisableTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowsDrrDisableTests COMMAND ClawHUD.WindowsDrrDisableTests)

    add_executable(ClawHUD.WindowsMaxRefreshRateTests
        tests/WindowsMaxRefreshRateTests.cpp
        src/ClawHUD/Tweaks/WindowsDrr/WindowsMaxRefreshRate.cpp
        src/ClawHUD/Tweaks/VrrDiagnosticLogger.cpp)
    target_compile_features(ClawHUD.WindowsMaxRefreshRateTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowsMaxRefreshRateTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CLAWHUD_VRR_DIAGNOSTIC_LOGGER_TESTS)
    target_include_directories(ClawHUD.WindowsMaxRefreshRateTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowsMaxRefreshRateTests PRIVATE user32 shell32 ole32)
    set_target_properties(ClawHUD.WindowsMaxRefreshRateTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowsMaxRefreshRateTests COMMAND ClawHUD.WindowsMaxRefreshRateTests)
    add_executable(ClawHUD.SuspendResumeRecoveryTests tests/SuspendResumeRecoveryTests.cpp)
    target_compile_features(ClawHUD.SuspendResumeRecoveryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.SuspendResumeRecoveryTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.SuspendResumeRecoveryTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.SuspendResumeRecoveryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.SuspendResumeRecoveryTests COMMAND ClawHUD.SuspendResumeRecoveryTests)

    add_executable(ClawHUD.EcHelperProtocolTests tests/EcHelperProtocolTests.cpp)
    target_compile_features(ClawHUD.EcHelperProtocolTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.EcHelperProtocolTests PRIVATE src/shared)
    set_target_properties(ClawHUD.EcHelperProtocolTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.EcHelperProtocolTests COMMAND ClawHUD.EcHelperProtocolTests)

    add_executable(ClawHUD.MsiEcHudTelemetryTests
        tests/MsiEcHudTelemetryTests.cpp
        src/ClawHUD/MsiEcHudTelemetry.cpp)
    target_compile_features(ClawHUD.MsiEcHudTelemetryTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.MsiEcHudTelemetryTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.MsiEcHudTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.MsiEcHudTelemetryTests COMMAND ClawHUD.MsiEcHudTelemetryTests)

    add_executable(ClawHUD.PresentMonFrameTelemetryTests
        tests/PresentMonFrameTelemetryTests.cpp
        src/ClawHUD/PresentMonFrameTelemetry.cpp
        src/ClawHUD/PresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.PresentMonFrameTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonFrameTelemetryTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonFrameTelemetryTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.PresentMonFrameTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonFrameTelemetryTests COMMAND ClawHUD.PresentMonFrameTelemetryTests)

    add_executable(ClawHUD.WindowsPowerTelemetryTests
        tests/WindowsPowerTelemetryTests.cpp
        src/ClawHUD/WindowsPowerTelemetry.cpp
        src/ClawHUD/BatteryPowerEstimator.cpp
        src/ClawHUD/MsiEcHudTelemetry.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.WindowsPowerTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowsPowerTelemetryTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.WindowsPowerTelemetryTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowsPowerTelemetryTests PRIVATE
        powrprof shell32 ole32)
    set_target_properties(ClawHUD.WindowsPowerTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowsPowerTelemetryTests COMMAND ClawHUD.WindowsPowerTelemetryTests)

    add_executable(ClawHUD.WindowsMemoryTelemetryTests
        tests/WindowsMemoryTelemetryTests.cpp
        src/ClawHUD/WindowsMemoryTelemetry.cpp)
    target_compile_features(ClawHUD.WindowsMemoryTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowsMemoryTelemetryTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.WindowsMemoryTelemetryTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowsMemoryTelemetryTests PRIVATE shell32)
    set_target_properties(ClawHUD.WindowsMemoryTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowsMemoryTelemetryTests COMMAND ClawHUD.WindowsMemoryTelemetryTests)

    add_executable(ClawHUD.TelemetryRetentionTests
        tests/TelemetryRetentionTests.cpp)
    target_compile_features(ClawHUD.TelemetryRetentionTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.TelemetryRetentionTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.TelemetryRetentionTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.TelemetryRetentionTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.TelemetryRetentionTests COMMAND ClawHUD.TelemetryRetentionTests)

    add_executable(ClawHUD.SupportedHardwareTests
        tests/SupportedHardwareTests.cpp
        src/ClawHUD/A8TelemetryEvidence.cpp
        src/ClawHUD/SupportedHardware.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.SupportedHardwareTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.SupportedHardwareTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.SupportedHardwareTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.SupportedHardwareTests PRIVATE wbemuuid ole32 oleaut32 shell32)
    set_target_properties(ClawHUD.SupportedHardwareTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.SupportedHardwareTests COMMAND ClawHUD.SupportedHardwareTests)

    add_executable(ClawHUD.HudSizeTests
        tests/HudSizeTests.cpp
        src/ClawHUD/HudSize.cpp)
    target_compile_features(ClawHUD.HudSizeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.HudSizeTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.HudSizeTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.HudSizeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudSizeTests COMMAND ClawHUD.HudSizeTests)

    add_executable(ClawHUD.SettingsFrontendLauncherTests
        tests/SettingsFrontendLauncherTests.cpp
        src/ClawHUD/SettingsFrontendLauncher.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.SettingsFrontendLauncherTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.SettingsFrontendLauncherTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.SettingsFrontendLauncherTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.SettingsFrontendLauncherTests PRIVATE shell32)
    set_target_properties(ClawHUD.SettingsFrontendLauncherTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.SettingsFrontendLauncherTests COMMAND ClawHUD.SettingsFrontendLauncherTests)

    add_executable(ClawHUD.HudPresentationContractTests
        tests/HudPresentationContractTests.cpp
        src/ClawHUD/HudPresentationContract.cpp)
    target_compile_features(ClawHUD.HudPresentationContractTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.HudPresentationContractTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.HudPresentationContractTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.HudPresentationContractTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudPresentationContractTests COMMAND ClawHUD.HudPresentationContractTests)

    add_executable(ClawHUD.HudPresentationLifecycleTests
        tests/HudPresentationLifecycleTests.cpp
        src/ClawHUD/HudPresentationLifecycle.cpp)
    target_compile_features(ClawHUD.HudPresentationLifecycleTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.HudPresentationLifecycleTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.HudPresentationLifecycleTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.HudPresentationLifecycleTests COMMAND ClawHUD.HudPresentationLifecycleTests)

    add_executable(ClawHUD.HudPresentStatisticsDiagnosticPolicyTests
        tests/HudPresentStatisticsDiagnosticPolicyTests.cpp)
    target_compile_features(ClawHUD.HudPresentStatisticsDiagnosticPolicyTests PRIVATE cxx_std_20)
    target_include_directories(ClawHUD.HudPresentStatisticsDiagnosticPolicyTests PRIVATE src/ClawHUD)
    add_test(NAME ClawHUD.HudPresentStatisticsDiagnosticPolicyTests
        COMMAND ClawHUD.HudPresentStatisticsDiagnosticPolicyTests)

    add_executable(ClawHUD.SteamRunningAppIdSourceTests
        tests/SteamRunningAppIdSourceTests.cpp
        src/ClawHUD/SteamRunningAppIdSource.cpp)
    target_compile_features(ClawHUD.SteamRunningAppIdSourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.SteamRunningAppIdSourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.SteamRunningAppIdSourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.SteamRunningAppIdSourceTests PRIVATE advapi32 user32)
    set_target_properties(ClawHUD.SteamRunningAppIdSourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.SteamRunningAppIdSourceTests COMMAND ClawHUD.SteamRunningAppIdSourceTests)

    add_executable(ClawHUD.WindowsGameIdentitySourceTests
        tests/WindowsGameIdentitySourceTests.cpp
        src/ClawHUD/GameDetection/WindowsGameIdentitySource.cpp
        src/ClawHUD/GameDetection/WindowsGameIdentityProbe.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.WindowsGameIdentitySourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowsGameIdentitySourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.WindowsGameIdentitySourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowsGameIdentitySourceTests PRIVATE shell32 propsys ole32)
    set_target_properties(ClawHUD.WindowsGameIdentitySourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowsGameIdentitySourceTests COMMAND ClawHUD.WindowsGameIdentitySourceTests)

    add_executable(ClawHUD.MicrosoftGameTriggerTests
        tests/MicrosoftGameTriggerTests.cpp
        src/ClawHUD/GameDetection/GameProcessInstance.cpp
        src/ClawHUD/GameDetection/KnownGameProcessCache.cpp
        src/ClawHUD/GameDetection/MicrosoftGameTrigger.cpp
        src/ClawHUD/GameDetection/WindowsGameIdentityProbe.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.MicrosoftGameTriggerTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.MicrosoftGameTriggerTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.MicrosoftGameTriggerTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.MicrosoftGameTriggerTests PRIVATE
        shell32 propsys ole32 user32)
    set_target_properties(ClawHUD.MicrosoftGameTriggerTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.MicrosoftGameTriggerTests
        COMMAND ClawHUD.MicrosoftGameTriggerTests)

    add_executable(ClawHUD.GameRenderVerifierTests
        tests/GameRenderVerifierTests.cpp
        src/ClawHUD/GameDetection/GameRenderVerifier.cpp
        src/ClawHUD/PresentMonTelemetryProvider.cpp
        src/ClawHUD/PresentMonFrameTelemetry.cpp
        src/ClawHUD/PresentMonDebugFrameTelemetry.cpp
        src/ClawHUD/PresentMonProcessTelemetry.cpp
        src/ClawHUD/PresentMonSystemTelemetry.cpp
        src/ClawHUD/PresentMonApi2Client.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.GameRenderVerifierTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.GameRenderVerifierTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.GameRenderVerifierTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.GameRenderVerifierTests PRIVATE
        advapi32 shell32 user32 ole32)
    set_target_properties(ClawHUD.GameRenderVerifierTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.GameRenderVerifierTests
        COMMAND ClawHUD.GameRenderVerifierTests)

    add_executable(ClawHUD.PresentActivitySourceTests
        tests/PresentActivitySourceTests.cpp
        src/ClawHUD/GameDetection/PresentActivitySource.cpp
        src/ClawHUD/PresentMonTelemetryProvider.cpp
        src/ClawHUD/PresentMonFrameTelemetry.cpp
        src/ClawHUD/PresentMonDebugFrameTelemetry.cpp
        src/ClawHUD/PresentMonProcessTelemetry.cpp
        src/ClawHUD/PresentMonSystemTelemetry.cpp
        src/ClawHUD/PresentMonApi2Client.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.PresentActivitySourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentActivitySourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentActivitySourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.PresentActivitySourceTests PRIVATE advapi32 shell32 ole32)
    set_target_properties(ClawHUD.PresentActivitySourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentActivitySourceTests COMMAND ClawHUD.PresentActivitySourceTests)

    add_executable(ClawHUD.PresentMonDebugFrameTelemetryTests
        tests/PresentMonDebugFrameTelemetryTests.cpp
        src/ClawHUD/PresentMonDebugFrameTelemetry.cpp
        src/ClawHUD/PresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.PresentMonDebugFrameTelemetryTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonDebugFrameTelemetryTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonDebugFrameTelemetryTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.PresentMonDebugFrameTelemetryTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonDebugFrameTelemetryTests COMMAND ClawHUD.PresentMonDebugFrameTelemetryTests)

    add_executable(ClawHUD.WindowLifecycleSourceTests
        tests/WindowLifecycleSourceTests.cpp
        src/ClawHUD/GameDetection/WindowLifecycleSource.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.WindowLifecycleSourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.WindowLifecycleSourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.WindowLifecycleSourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.WindowLifecycleSourceTests PRIVATE
        dwmapi shell32 user32 ole32)
    set_target_properties(ClawHUD.WindowLifecycleSourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.WindowLifecycleSourceTests COMMAND ClawHUD.WindowLifecycleSourceTests)

    add_executable(ClawHUD.ProductionGameWindowSourceTests
        tests/ProductionGameWindowSourceTests.cpp
        src/ClawHUD/GameDetection/ProductionGameWindowSource.cpp)
    target_compile_features(ClawHUD.ProductionGameWindowSourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.ProductionGameWindowSourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.ProductionGameWindowSourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.ProductionGameWindowSourceTests PRIVATE user32)
    set_target_properties(ClawHUD.ProductionGameWindowSourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.ProductionGameWindowSourceTests
        COMMAND ClawHUD.ProductionGameWindowSourceTests)

    add_executable(ClawHUD.PresentMonApi2ClientTests
        tests/PresentMonApi2ClientTests.cpp
        src/ClawHUD/PresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.PresentMonApi2ClientTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonApi2ClientTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonApi2ClientTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.PresentMonApi2ClientTests PRIVATE kernel32)
    set_target_properties(ClawHUD.PresentMonApi2ClientTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonApi2ClientTests COMMAND ClawHUD.PresentMonApi2ClientTests)

    add_executable(ClawHUD.PresentMonTelemetryProviderTests
        tests/PresentMonTelemetryProviderTests.cpp
        src/ClawHUD/PresentMonTelemetryProvider.cpp
        src/ClawHUD/PresentMonProcessTelemetry.cpp
        src/ClawHUD/PresentMonSystemTelemetry.cpp
        src/ClawHUD/PresentMonFrameTelemetry.cpp
        src/ClawHUD/PresentMonDebugFrameTelemetry.cpp
        src/ClawHUD/PresentMonApi2Client.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.PresentMonTelemetryProviderTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonTelemetryProviderTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonTelemetryProviderTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.PresentMonTelemetryProviderTests PRIVATE kernel32 shell32)
    set_target_properties(ClawHUD.PresentMonTelemetryProviderTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonTelemetryProviderTests
        COMMAND ClawHUD.PresentMonTelemetryProviderTests)

    add_executable(ClawHUD.PresentMonRuntimeBootstrapTests
        tests/PresentMonRuntimeBootstrapTests.cpp
        src/ClawHUD/PresentMonRuntimeBootstrap.cpp
        src/ClawHUD/PresentMonApi2Client.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.PresentMonRuntimeBootstrapTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonRuntimeBootstrapTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonRuntimeBootstrapTests PRIVATE
        src/ClawHUD "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(ClawHUD.PresentMonRuntimeBootstrapTests PRIVATE
        shell32 advapi32 version ole32)
    set_target_properties(ClawHUD.PresentMonRuntimeBootstrapTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonRuntimeBootstrapTests
        COMMAND ClawHUD.PresentMonRuntimeBootstrapTests)

    add_executable(ClawHUD.ClawHudUpdateUrlTests
        tests/ClawHudUpdateUrlTests.cpp
        src/ClawHUD/ClawHudUpdateUrl.cpp)
    target_compile_features(ClawHUD.ClawHudUpdateUrlTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.ClawHudUpdateUrlTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.ClawHudUpdateUrlTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.ClawHudUpdateUrlTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.ClawHudUpdateUrlTests
        COMMAND ClawHUD.ClawHudUpdateUrlTests)

    # Proves the VeloPack callback-facing overrides never let an exception escape
    # across the C/Rust FFI boundary: forced feed / download failures must return
    # normally (empty feed / false), not throw. No network.
    add_executable(ClawHUD.ClawHudUpdateSourceTests
        tests/ClawHudUpdateSourceTests.cpp
        src/ClawHUD/ClawHudUpdateSource.cpp
        src/ClawHUD/ClawHudUpdateUrl.cpp
        src/ClawHUD/RuntimeLogger.cpp)
    target_compile_features(ClawHUD.ClawHudUpdateSourceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.ClawHudUpdateSourceTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.ClawHudUpdateSourceTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.ClawHudUpdateSourceTests PRIVATE ClawHUD.Velopack winhttp)
    set_target_properties(ClawHUD.ClawHudUpdateSourceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_custom_command(TARGET ClawHUD.ClawHudUpdateSourceTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${VELOPACK_ROOT}/lib/velopack_libc_win_x64_msvc.dll"
            "$<TARGET_FILE_DIR:ClawHUD.ClawHudUpdateSourceTests>/velopack_libc.dll")
    add_test(NAME ClawHUD.ClawHudUpdateSourceTests
        COMMAND ClawHUD.ClawHudUpdateSourceTests)

    add_executable(ClawHUD.StartupExecutablePathTests
        tests/StartupExecutablePathTests.cpp
        src/ClawHUD/StartupExecutablePath.cpp)
    target_compile_features(ClawHUD.StartupExecutablePathTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.StartupExecutablePathTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.StartupExecutablePathTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.StartupExecutablePathTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.StartupExecutablePathTests
        COMMAND ClawHUD.StartupExecutablePathTests)

    add_executable(ClawHUD.StartupTaskRegistrationTests
        tests/StartupTaskRegistrationTests.cpp
        src/ClawHUD/StartupTaskRegistration.cpp
        src/ClawHUD/StartupExecutablePath.cpp)
    target_compile_features(ClawHUD.StartupTaskRegistrationTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.StartupTaskRegistrationTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.StartupTaskRegistrationTests PRIVATE src/ClawHUD)
    target_link_libraries(ClawHUD.StartupTaskRegistrationTests PRIVATE shell32 ole32 oleaut32 advapi32)
    set_target_properties(ClawHUD.StartupTaskRegistrationTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.StartupTaskRegistrationTests
        COMMAND ClawHUD.StartupTaskRegistrationTests)

    add_executable(ClawHUD.PresentMonRuntimeStartupPolicyTests
        tests/PresentMonRuntimeStartupPolicyTests.cpp)
    target_compile_features(ClawHUD.PresentMonRuntimeStartupPolicyTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.PresentMonRuntimeStartupPolicyTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.PresentMonRuntimeStartupPolicyTests PRIVATE src/ClawHUD)
    set_target_properties(ClawHUD.PresentMonRuntimeStartupPolicyTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.PresentMonRuntimeStartupPolicyTests
        COMMAND ClawHUD.PresentMonRuntimeStartupPolicyTests)

# --- ClawHUD.Diag standalone diagnostic test targets ---------------------
# Added with the diagnostic foundation (PR #190); kept here so the root
# CMakeLists.txt stays production-focused (R8).
    add_executable(ClawHUD.DiagApi2EvidenceTests
        tests/DiagApi2EvidenceTests.cpp
        src/ClawHUD.Diag/Api2Evidence.cpp
        src/ClawHUD.Diag/DiagPresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.DiagApi2EvidenceTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagApi2EvidenceTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagApi2EvidenceTests PRIVATE src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagApi2EvidenceTests PRIVATE kernel32)
    set_target_properties(ClawHUD.DiagApi2EvidenceTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagApi2EvidenceTests COMMAND ClawHUD.DiagApi2EvidenceTests)

    add_executable(ClawHUD.DiagVrrApi2FrameCaptureTests
        tests/VrrApi2FrameCaptureTests.cpp
        src/ClawHUD.Diag/VrrApi2FrameCapture.cpp
        src/ClawHUD.Diag/DiagPresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.DiagVrrApi2FrameCaptureTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagVrrApi2FrameCaptureTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagVrrApi2FrameCaptureTests PRIVATE src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagVrrApi2FrameCaptureTests PRIVATE kernel32)
    set_target_properties(ClawHUD.DiagVrrApi2FrameCaptureTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagVrrApi2FrameCaptureTests
        COMMAND ClawHUD.DiagVrrApi2FrameCaptureTests)

    add_executable(ClawHUD.DiagVrrTargetAcquisitionTests
        tests/DiagVrrTargetAcquisitionTests.cpp
        src/ClawHUD.Diag/VrrTargetAcquisition.cpp
        src/ClawHUD.Diag/VrrApi2FrameCapture.cpp
        src/ClawHUD.Diag/DiagPresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.DiagVrrTargetAcquisitionTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagVrrTargetAcquisitionTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagVrrTargetAcquisitionTests PRIVATE
        src/ClawHUD.Diag "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(ClawHUD.DiagVrrTargetAcquisitionTests PRIVATE kernel32 user32)
    set_target_properties(ClawHUD.DiagVrrTargetAcquisitionTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagVrrTargetAcquisitionTests
        COMMAND ClawHUD.DiagVrrTargetAcquisitionTests)

    add_executable(ClawHUD.DiagDisplayPathProbeTests
        tests/DiagDisplayPathProbeTests.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelDisplayPathProbe.cpp)
    target_compile_features(ClawHUD.DiagDisplayPathProbeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagDisplayPathProbeTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagDisplayPathProbeTests PRIVATE src/ClawHUD src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagDisplayPathProbeTests PRIVATE user32)
    set_target_properties(ClawHUD.DiagDisplayPathProbeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagDisplayPathProbeTests
        COMMAND ClawHUD.DiagDisplayPathProbeTests)

    add_executable(ClawHUD.DiagIntelVrrStateProbeTests
        tests/DiagIntelVrrStateProbeTests.cpp
        src/ClawHUD/Tweaks/IntelVrr/Tma2027VrrPolicy.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelVrrTargetStateProbe.cpp
        src/ClawHUD.Diag/Lg27gs65fVrrProfileCommand.cpp
        src/ClawHUD/Tweaks/IntelVrr/Probe/IntelDisplayPathProbe.cpp)
    target_compile_features(ClawHUD.DiagIntelVrrStateProbeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagIntelVrrStateProbeTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagIntelVrrStateProbeTests PRIVATE
        src/ClawHUD src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagIntelVrrStateProbeTests PRIVATE kernel32 user32)
    set_target_properties(ClawHUD.DiagIntelVrrStateProbeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagIntelVrrStateProbeTests
        COMMAND ClawHUD.DiagIntelVrrStateProbeTests)

    add_executable(ClawHUD.DiagVrrAnalysisTests
        tests/DiagVrrAnalysisTests.cpp
        src/ClawHUD.Diag/DiagD3dkmtCadenceAnalysis.cpp
        src/ClawHUD.Diag/VrrAnalysis.cpp)
    target_compile_features(ClawHUD.DiagVrrAnalysisTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagVrrAnalysisTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagVrrAnalysisTests PRIVATE
        src/ClawHUD src/ClawHUD.Diag)
    set_target_properties(ClawHUD.DiagVrrAnalysisTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagVrrAnalysisTests COMMAND ClawHUD.DiagVrrAnalysisTests)

    add_executable(ClawHUD.DiagD3dkmtCadenceProbeTests
        tests/DiagD3dkmtCadenceProbeTests.cpp
        src/ClawHUD.Diag/DiagD3dkmtCadenceProbe.cpp)
    target_compile_features(ClawHUD.DiagD3dkmtCadenceProbeTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagD3dkmtCadenceProbeTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagD3dkmtCadenceProbeTests PRIVATE
        src/ClawHUD src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagD3dkmtCadenceProbeTests PRIVATE gdi32 user32)
    set_target_properties(ClawHUD.DiagD3dkmtCadenceProbeTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagD3dkmtCadenceProbeTests
        COMMAND ClawHUD.DiagD3dkmtCadenceProbeTests)
    set_tests_properties(ClawHUD.DiagD3dkmtCadenceProbeTests PROPERTIES TIMEOUT 20)

    add_executable(ClawHUD.DiagVrrDiagnosticOutputTests
        tests/VrrDiagnosticOutputTests.cpp
        src/ClawHUD.Diag/VrrCaptureInvalidation.cpp
        src/ClawHUD.Diag/VrrReportWriter.cpp
        src/ClawHUD.Diag/DiagD3dkmtCadenceAnalysis.cpp
        src/ClawHUD.Diag/VrrAnalysis.cpp)
    target_compile_features(ClawHUD.DiagVrrDiagnosticOutputTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagVrrDiagnosticOutputTests PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagVrrDiagnosticOutputTests PRIVATE
        src/ClawHUD src/ClawHUD.Diag)
    target_link_libraries(ClawHUD.DiagVrrDiagnosticOutputTests PRIVATE user32)
    set_target_properties(ClawHUD.DiagVrrDiagnosticOutputTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagVrrDiagnosticOutputTests
        COMMAND ClawHUD.DiagVrrDiagnosticOutputTests)

    add_executable(ClawHUD.DiagProcessMetadataTests
        tests/DiagProcessMetadataTests.cpp
        src/ClawHUD.Diag/DiagnosticSession.cpp
        src/ClawHUD.Diag/Api2Evidence.cpp
        src/ClawHUD.Diag/DiagPresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.DiagProcessMetadataTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagProcessMetadataTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagProcessMetadataTests PRIVATE src/ClawHUD.Diag "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(ClawHUD.DiagProcessMetadataTests PRIVATE advapi32 dwmapi user32 pdh)
    set_target_properties(ClawHUD.DiagProcessMetadataTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagProcessMetadataTests COMMAND ClawHUD.DiagProcessMetadataTests)

    add_executable(ClawHUD.DiagWinEventTests
        tests/DiagWinEventTests.cpp
        src/ClawHUD.Diag/DiagnosticSession.cpp
        src/ClawHUD.Diag/Api2Evidence.cpp
        src/ClawHUD.Diag/DiagPresentMonApi2Client.cpp)
    target_compile_features(ClawHUD.DiagWinEventTests PRIVATE cxx_std_20)
    target_compile_definitions(ClawHUD.DiagWinEventTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(ClawHUD.DiagWinEventTests PRIVATE src/ClawHUD.Diag "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(ClawHUD.DiagWinEventTests PRIVATE advapi32 dwmapi user32 pdh)
    set_target_properties(ClawHUD.DiagWinEventTests PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME ClawHUD.DiagWinEventTests COMMAND ClawHUD.DiagWinEventTests)

    add_test(NAME ClawHUD.DiagJsonlSmoke
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
        "${CMAKE_SOURCE_DIR}/tests/DiagJsonlSmoke.ps1" "$<TARGET_FILE:ClawHUD.Diag>")
    set_tests_properties(ClawHUD.DiagJsonlSmoke PROPERTIES
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:ClawHUD.Diag>")
