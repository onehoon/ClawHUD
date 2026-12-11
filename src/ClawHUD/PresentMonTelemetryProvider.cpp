#include "PresentMonTelemetryProvider.h"
#include "RuntimeLogger.h"

namespace clawhud
{
PresentMonProcessLease& PresentMonProcessLease::operator=(
    PresentMonProcessLease&& other) noexcept
{
    if (this != &other)
    {
        Release();
        provider_ = std::exchange(other.provider_, nullptr);
        processId_ = std::exchange(other.processId_, 0);
    }
    return *this;
}
PresentMonProcessLease::~PresentMonProcessLease() { Release(); }
void PresentMonProcessLease::Release() noexcept
{
    if (provider_)
        provider_->ReleaseProcess(processId_);
    provider_ = nullptr;
    processId_ = 0;
}

namespace
{
std::wstring ApiStatusText(PM_STATUS status)
{
    const char* name = PresentMonApi2StatusName(status);
    return std::to_wstring(static_cast<int>(status)) + L" (" +
        std::wstring(name, name + std::char_traits<char>::length(name)) + L")";
}

template<class T> const T* Entry(const PM_INTROSPECTION_OBJARRAY* a, size_t i)
{ return !a || !a->pData || i >= a->size ? nullptr : static_cast<const T*>(a->pData[i]); }
std::string Name(const PM_INTROSPECTION_STRING* s) { return s && s->pData ? s->pData : ""; }
}
PresentMonTelemetryCapabilities BuildPresentMonTelemetryCapabilities(const PM_INTROSPECTION_ROOT* root)
{
    PresentMonTelemetryCapabilities result; if (!root) return result;
    if (root->pDevices) for (size_t i = 0; i < root->pDevices->size; ++i)
    { const auto* d = Entry<PM_INTROSPECTION_DEVICE>(root->pDevices, i); if (d) result.devices.push_back({ d->id, d->type, d->vendor, Name(d->pName) }); }
    if (!root->pMetrics) return result;
    for (size_t i = 0; i < root->pMetrics->size; ++i)
    {
        const auto* m = Entry<PM_INTROSPECTION_METRIC>(root->pMetrics, i); if (!m) continue;
        PresentMonMetricCapability copy{ m->id, m->type, m->unit, m->preferredUnitHint, m->pTypeInfo ? m->pTypeInfo->polledType : PM_DATA_TYPE_VOID, m->pTypeInfo ? m->pTypeInfo->frameType : PM_DATA_TYPE_VOID, m->pTypeInfo ? m->pTypeInfo->enumId : PM_ENUM_NULL_ENUM };
        if (m->pStatInfo) for (size_t s = 0; s < m->pStatInfo->size; ++s) { const auto* stat = Entry<PM_INTROSPECTION_STAT_INFO>(m->pStatInfo, s); if (stat) copy.statistics.push_back(stat->stat); }
        if (m->pDeviceMetricInfo) for (size_t d = 0; d < m->pDeviceMetricInfo->size; ++d) { const auto* info = Entry<PM_INTROSPECTION_DEVICE_METRIC_INFO>(m->pDeviceMetricInfo, d); if (info) copy.devices.push_back({ info->deviceId, info->availability, info->arraySize }); }
        result.metrics.push_back(std::move(copy));
    }
    return result;
}
PresentMonTelemetryProvider::~PresentMonTelemetryProvider() { Shutdown(); }
bool PresentMonTelemetryProvider::ConfigureExpectedGpuVendor(
    HudGpuVendor vendor) noexcept
{
    std::scoped_lock lock(apiMutex_);
    if (ready_ || gpuVendorConfigured_)
        return false;
    expectedGpuVendor_ = vendor;
    gpuVendorConfigured_ = true;
    return true;
}
bool PresentMonTelemetryProvider::Initialize(
    PresentMonInitializationPolicy policy)
{
    bool frameReady{};
    bool debugFrameReady{};
    std::optional<std::wstring> frameInitDiagnostic;
    {
        std::scoped_lock lock(apiMutex_);
        ShutdownUnlocked();
        initializationPolicy_ = policy;
        if (!client_.Initialize())
        {
            const auto status = client_.InitStatus();
            const char* failureName = PresentMonApi2InitFailureName(status.failure);
            RuntimeLogger::Log(RuntimeLogLevel::Error,
                L"[PresentMon] provider initialization failed: loader=" +
                std::wstring(failureName, failureName +
                    std::char_traits<char>::length(failureName)) +
                L" path=" + client_.LoaderPath().wstring() +
                L" win32=" + std::to_wstring(status.win32Error) +
                (status.failure == PresentMonApi2InitFailure::VersionQueryFailed
                    ? L" versionStatus=" + ApiStatusText(status.apiStatus) : L"") +
                (status.missingEndpoint ? L" endpoint=" + std::wstring(
                    status.missingEndpoint, status.missingEndpoint +
                    std::char_traits<char>::length(status.missingEndpoint)) : L""));
            ShutdownUnlocked();
            return false;
        }
        const PM_STATUS openStatus = client_.OpenSession();
        if (openStatus != PM_STATUS_SUCCESS || !client_.SessionOpen())
        {
            RuntimeLogger::Log(RuntimeLogLevel::Error,
                L"[PresentMon] provider initialization failed: pmOpenSession=" +
                ApiStatusText(openStatus) + L" session=" +
                (client_.SessionOpen() ? L"non-null" : L"null"));
            ShutdownUnlocked();
            return false;
        }
        const PM_INTROSPECTION_ROOT* root{};
        const PM_STATUS rootStatus = client_.GetIntrospectionRoot(&root);
        if (rootStatus != PM_STATUS_SUCCESS || !root)
        {
            RuntimeLogger::Log(RuntimeLogLevel::Error,
                L"[PresentMon] provider initialization failed: pmGetIntrospectionRoot=" +
                ApiStatusText(rootStatus) + L" root=" +
                (root ? L"non-null" : L"null"));
            if (root)
                client_.FreeIntrospectionRoot(root);
            ShutdownUnlocked();
            return false;
        }
        auto copied = BuildPresentMonTelemetryCapabilities(root);
        const PM_STATUS freeStatus = client_.FreeIntrospectionRoot(root);
        if (freeStatus != PM_STATUS_SUCCESS)
        {
            RuntimeLogger::Log(RuntimeLogLevel::Error,
                L"[PresentMon] provider initialization failed: pmFreeIntrospectionRoot=" +
                ApiStatusText(freeStatus));
            ShutdownUnlocked();
            return false;
        }
        capabilities_ = std::move(copied);
        ready_ = true;
        // Apply the official PresentMon UI ETW flush period once for the shared
        // session. If it cannot be configured, leave process FPS telemetry
        // unavailable rather than sampling with the wrong ETW timing.
        if (client_.SetEtwFlushPeriod(kPresentMonEtwFlushPeriodMs) == PM_STATUS_SUCCESS)
            processTelemetry_.Initialize(client_, capabilities_);
        if (ShouldInitializePresentMonSystemTelemetry(initializationPolicy_))
            systemTelemetry_.Initialize(client_, capabilities_, expectedGpuVendor_);
        frameReady = frameTelemetry_.Initialize(client_, capabilities_);
        debugFrameReady = debugFrameTelemetry_.Initialize(client_, capabilities_);
        frameInitDiagnostic = frameTelemetry_.TakePendingDiagnostic();
    }
    RuntimeLogger::Log(RuntimeLogLevel::Debug,
        L"[PresentMonFrameVerify] init ready=1 frameReady=" +
        std::to_wstring(frameReady ? 1 : 0) + L" debugFrameReady=" +
        std::to_wstring(debugFrameReady ? 1 : 0));
    if (frameInitDiagnostic)
        RuntimeLogger::Log(RuntimeLogLevel::Debug, *frameInitDiagnostic);
    return true;
}
void PresentMonTelemetryProvider::Shutdown() noexcept
{
    std::scoped_lock lock(apiMutex_);
    ShutdownUnlocked();
}
void PresentMonTelemetryProvider::ShutdownUnlocked() noexcept
{
    debugFrameTelemetry_.Shutdown(client_);
    frameTelemetry_.Shutdown(client_);
    processTelemetry_.Shutdown(client_);
    systemTelemetry_.Shutdown(client_);
    ready_ = false;
    capabilities_ = {};
    client_.Shutdown();
}
std::optional<PresentMonProcessSnapshot> PresentMonTelemetryProvider::ReadProcess(
    std::uint32_t processId)
{
    std::scoped_lock lock(apiMutex_);
    if (!ready_)
        return std::nullopt;
    return processTelemetry_.Read(client_, processId);
}
bool PresentMonTelemetryProvider::SystemReady() const noexcept
{ std::scoped_lock lock(apiMutex_); return ready_ && systemTelemetry_.Ready(); }
PresentMonProcessLease PresentMonTelemetryProvider::AcquireProcess(std::uint32_t processId)
{
    std::scoped_lock lock(apiMutex_);
    if (!ready_ || processId == 0 ||
        client_.StartTrackingProcess(processId) != PM_STATUS_SUCCESS)
        return {};
    return PresentMonProcessLease(this, processId);
}
PresentMonProcessLease PresentMonTelemetryProvider::BeginGameRenderVerification(
    std::uint32_t processId)
{
    std::vector<std::wstring> diagnostics;
    PresentMonProcessLease lease;
    {
        std::scoped_lock lock(apiMutex_);
        const bool frameReady = frameTelemetry_.Ready();
        const bool validPid = processId != 0;
        if (!ready_ || !frameReady || !validPid)
            diagnostics.push_back(L"[PresentMonFrameVerify] begin pid=" +
                std::to_wstring(processId) + L" ready=" +
                std::to_wstring(ready_ ? 1 : 0) + L" frameReady=" +
                std::to_wstring(frameReady ? 1 : 0) + L" validPid=" +
                std::to_wstring(validPid ? 1 : 0) + L" result=not-ready");
        else
        {
            const PM_STATUS trackingStatus = client_.StartTrackingProcess(processId);
            diagnostics.push_back(L"[PresentMonFrameVerify] begin pid=" +
                std::to_wstring(processId) + L" ready=1 frameReady=1 validPid=1" +
                L" stage=start-tracking status=" +
                std::to_wstring(static_cast<int>(trackingStatus)));
            if (trackingStatus == PM_STATUS_SUCCESS)
            {
                const bool armed = frameTelemetry_.BeginVerification(client_, processId);
                if (auto pending = frameTelemetry_.TakePendingDiagnostic())
                    diagnostics.push_back(std::move(*pending));
                if (!armed)
                    client_.StopTrackingProcess(processId);
                else
                {
                    lease = PresentMonProcessLease(this, processId);
                    diagnostics.push_back(L"[PresentMonFrameVerify] begin pid=" +
                        std::to_wstring(processId) + L" result=armed");
                }
            }
        }
    }
    for (const auto& diagnostic : diagnostics)
        RuntimeLogger::Log(RuntimeLogLevel::Debug, diagnostic);
    return lease;
}
void PresentMonTelemetryProvider::ReleaseProcess(std::uint32_t processId) noexcept
{
    std::scoped_lock lock(apiMutex_);
    if (ready_ && processId != 0)
        client_.StopTrackingProcess(processId);
}
std::optional<bool> PresentMonTelemetryProvider::PollGameRenderDisplayedFrame(
    std::uint32_t processId)
{
    std::optional<bool> result;
    std::optional<std::wstring> diagnostic;
    std::unique_lock lock(apiMutex_);
    if (ready_)
        result = frameTelemetry_.PollDisplayedFrame(client_, processId);
    diagnostic = frameTelemetry_.TakePendingDiagnostic();
    lock.unlock();
    if (diagnostic)
        RuntimeLogger::Log(RuntimeLogLevel::Debug, *diagnostic);
    return result;
}
bool PresentMonTelemetryProvider::FrameReady() const noexcept
{ std::scoped_lock lock(apiMutex_); return ready_ && frameTelemetry_.Ready(); }
std::optional<PresentMonDebugFrame> PresentMonTelemetryProvider::ReadDebugFrameActivity(
    std::uint32_t processId)
{
    std::optional<PresentMonDebugFrame> result;
    std::unique_lock lock(apiMutex_);
    if (ready_)
        result = debugFrameTelemetry_.ReadLatest(client_, processId);
    auto diagnostics = debugFrameTelemetry_.TakePendingDiagnostics();
    lock.unlock();
    for (const auto& diagnostic : diagnostics)
        RuntimeLogger::Log(RuntimeLogLevel::Debug, diagnostic);
    return result;
}
std::optional<PresentMonSystemSnapshot> PresentMonTelemetryProvider::ReadSystem()
{
    std::scoped_lock lock(apiMutex_);
    return ready_ ? systemTelemetry_.Read(client_) : std::nullopt;
}
const PresentMonMetricCapability* PresentMonTelemetryProvider::FindMetric(PM_METRIC metric) const noexcept { for (const auto& m : capabilities_.metrics) if (m.id == metric) return &m; return nullptr; }
const PresentMonDeviceCapability* PresentMonTelemetryProvider::FindDevice(std::uint32_t id) const noexcept { for (const auto& d : capabilities_.devices) if (d.id == id) return &d; return nullptr; }
const PresentMonDeviceCapability* PresentMonTelemetryProvider::FindFirstDevice(PM_DEVICE_TYPE type, std::optional<PM_DEVICE_VENDOR> vendor) const noexcept { for (const auto& d : capabilities_.devices) if (d.type == type && (!vendor || d.vendor == *vendor)) return &d; return nullptr; }
bool PresentMonTelemetryProvider::MetricAvailable(PM_METRIC metric, std::uint32_t id) const noexcept { const auto* m = FindMetric(metric); if (!m) return false; for (const auto& d : m->devices) if (d.deviceId == id) return d.availability == PM_METRIC_AVAILABILITY_AVAILABLE; return false; }
bool PresentMonTelemetryProvider::SupportsStatistic(PM_METRIC metric, PM_STAT stat) const noexcept { const auto* m = FindMetric(metric); if (!m) return false; for (const auto s : m->statistics) if (s == stat) return true; return false; }
}
