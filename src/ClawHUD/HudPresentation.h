#pragma once

#include "HudPresentationContract.h"
#include "HudPresentationDiagnostics.h"
#include "HudPresentStatisticsDiagnosticPolicy.h"
#include "HudRenderer.h"
#include "HudWindowGeometry.h"

#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_6.h>
#include <presentation.h>
#include <wrl/client.h>

#include <array>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace clawhud
{
inline HudRenderOptions BuildEffectiveHudRenderOptions(
    const HudRenderOptions& requested,
    const HudRenderOptions& initialized,
    float dpi) noexcept
{
    HudRenderOptions effective = requested;
    effective.dpi = dpi;
    effective.barPixelHeight = initialized.barPixelHeight;
    return effective;
}

inline UINT CalculateHudContentWidthPixels(
    float contentWidthDip, float dpi, UINT monitorWidth) noexcept
{
    const double scale = dpi > 0.0f ? static_cast<double>(dpi) / 96.0 : 1.0;
    const double nonNegativeWidth = contentWidthDip > 0.0f ? contentWidthDip : 0.0f;
    const double pixels = std::ceil(nonNegativeWidth * scale);
    return static_cast<UINT>(std::clamp(
        pixels, 1.0, static_cast<double>(monitorWidth)));
}

inline D3D11_BOX HudAlphaSampleSourceBox(UINT x, UINT y) noexcept
{
    return D3D11_BOX{ x, y, 0, x + 1, y + 1, 1 };
}

class HudPresentation
{
public:
    ~HudPresentation();

    HRESULT Initialize(HINSTANCE instance, const HudRenderOptions& options = {},
        float opacityPercent = 100.0f,
        bool enablePresentStatisticsDiagnostics = false,
        HudPresentStatisticsDiagnosticPolicy statisticsDiagnosticPolicy =
            HudPresentStatisticsDiagnosticPolicy::LegacyClaw);
    HRESULT Render(const HudTelemetrySnapshot& snapshot, const HudRenderOptions& options);
    HRESULT Render(const std::vector<HudTextRun>& runs, const HudRenderOptions& options);
    HRESULT Show();
    HRESULT Hide();
    HRESULT SetHudOpacity(float opacityPercent);
    bool Visible() const noexcept { return visible_; }
    bool Initialized() const noexcept { return initialized_; }
    void Shutdown() noexcept;

private:
    static constexpr auto kHudPresentationContract = ProductionHudPresentationContract();
    struct HudFrameBuffer
    {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<IPresentationBuffer> presentationBuffer;
        Microsoft::WRL::ComPtr<ID2D1Bitmap1> bitmapTarget;
    };

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static void CALLBACK PresentStatisticsWaitCallback(
        PTP_CALLBACK_INSTANCE callbackInstance, void* context,
        PTP_WAIT wait, TP_WAIT_RESULT waitResult);
    HRESULT CreateWindowHost(HINSTANCE instance, float opacityPercent);
    HRESULT CreateGraphics();
    HRESULT CreatePresentationSurface();
    HRESULT CreateBitmapTargets();
    HRESULT ResizeContentWidth(UINT widthPx, HudAlignment alignment);
#ifdef _DEBUG
    HRESULT ValidatePresentedAlpha(
        ID3D11Texture2D* texture, UINT sampleX, UINT sampleY,
        BYTE expectedAlpha);
#endif
    HRESULT TryAcquireAvailableBuffer(HudFrameBuffer*& selected,
        UINT& availableMask) noexcept;
    HRESULT RefreshDisplayIfNeeded();
    HRESULT CommitVisibility(bool visible);
    HRESULT InitializePresentStatisticsDiagnostics() noexcept;
    void ShutdownPresentStatisticsDiagnostics() noexcept;
    void DisablePresentStatisticsKinds() noexcept;
    void ArmPresentStatisticsWait() noexcept;
    void DrainPresentStatistics() noexcept;
    void ProcessPresentStatistics(IPresentStatistics* statistics) noexcept;
    void LogPresentStatisticsFailure(
        std::wstring_view reason, std::wstring_view stage, HRESULT hr) const noexcept;
    void LogPresentStatisticsSummary(std::uint64_t observedTickMs,
        std::wstring_view reason = L"summary") noexcept;

    // Debug-only diagnostic: snapshots the real HUD HWND visibility / topmost /
    // Z-order state alongside the logical visible_ flag. Emits one
    // [HudWindowState] record at RuntimeLogLevel::Debug. Never changes HUD
    // behavior; on any probe failure it logs a neutral value and continues.
    void LogDebugWindowState(std::wstring_view reason,
        const WINDOWPOS* windowPos = nullptr) const noexcept;
    void LogPresentationState(std::wstring_view reason, UINT availableMask = 0,
        HudPresentationSubmissionStage stage = HudPresentationSubmissionStage::SetBuffer,
        HRESULT hr = S_OK, const HudPresentationDiagnosticRecovery* recovery = nullptr) const noexcept;
    void RecordSubmissionFailure(HudPresentationSubmissionStage stage, HRESULT hr,
        UINT availableMask) noexcept;

    HINSTANCE instance_{};
    HWND window_{};
    HANDLE surfaceHandle_{ INVALID_HANDLE_VALUE };
    int xPx_{};
    int yPx_{};
    RECT monitorRect_{};
    UINT widthPx_{};
    UINT surfaceWidthPx_{};
    UINT heightPx_{};
    float dpi_{ 96.0f };
    float barPixelHeight_{ 30.0f };
    bool visible_{};
    bool initialized_{};
    bool initializationLogged_{};
    bool displayChangePending_{};
    bool presentStatisticsDiagnosticsEnabled_{};
    HudPresentStatisticsDiagnosticPolicy presentStatisticsDiagnosticPolicy_{
        HudPresentStatisticsDiagnosticPolicy::LegacyClaw};
    HudPresentStatisticsFailureLog presentStatisticsFailureLog_{};
    std::atomic_bool presentStatisticsDiagnosticsActive_{};
    std::atomic_bool presentStatisticsMessagePending_{};
    HANDLE presentStatisticsAvailableEvent_{};
    PTP_WAIT presentStatisticsWait_{};
    std::uint64_t presentStatisticsLastSummaryTickMs_{};
    std::optional<PresentStatisticsKind> lastDisplayStatisticsKind_;
    std::optional<CompositionFrameInstanceKind> lastCompositionInstanceKind_;
    std::optional<bool> lastCompositionCrossAdapterCopy_;
    std::optional<UINT64> lastCompositionDisplayUniqueId_;
    std::optional<LUID> lastCompositionDisplayAdapterLuid_;
    std::optional<UINT> lastCompositionDisplayVidPnSourceId_;
    std::uint64_t presentStatusQueuedCount_{};
    std::uint64_t presentStatusSkippedCount_{};
    std::uint64_t presentStatusCanceledCount_{};
    std::uint64_t composedOnScreenCount_{};
    std::uint64_t scanoutOnScreenCount_{};
    std::uint64_t composedToIntermediateCount_{};
    std::uint64_t independentFlipCount_{};
    std::uint64_t lastPresentStatisticsPresentId_{};
    std::uint64_t lastIndependentFlipDisplayedTime_{};
    std::uint64_t lastIndependentFlipPresentDuration_{};
    LUID lastIndependentFlipOutputAdapterLuid_{};
    UINT lastIndependentFlipOutputVidPnSourceId_{};
    bool independentFlipObserved_{};
    std::uint64_t presentationEpoch_{};
    HudPresentationDiagnosticState diagnosticState_{};
#ifdef _DEBUG
    int debugLastValidatedAlpha_{ -1 };
#endif
    float opacityPercent_{ 100.0f };
    HudRenderOptions initializationOptions_{};

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> deviceContext_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compositionDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
    Microsoft::WRL::ComPtr<IDCompositionSurface> compositionSurface_;
    Microsoft::WRL::ComPtr<IPresentationFactory> presentationFactory_;
    Microsoft::WRL::ComPtr<IPresentationManager> presentationManager_;
    Microsoft::WRL::ComPtr<IPresentationSurface> presentationSurface_;
    std::array<HudFrameBuffer, kHudPresentationContract.bufferCount> buffers_{};
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2dContext_;
    Microsoft::WRL::ComPtr<IDWriteFactory> writeFactory_;
    std::unique_ptr<HudRenderer> renderer_;
};
}
