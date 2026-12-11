#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <dwrite.h>
#include <dcomp.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <string>

#include "Config.h"
#include "MediaManager.h"
#include "SystemMonitor.h"
#include "Pomodoro.h"

enum class PowerHudMode : int {
    None = 0,
    Charging = 1,
    LowBattery = 2
};

enum class EventHudKind : int {
    None = 0,
    PowerCharging,
    PowerUnplugged,
    PowerOptimal80,
    PowerFull100,
    PowerLowBattery,
    BluetoothConnected,
    BluetoothDisconnected,
    WiredAudioConnected,
    WiredAudioDisconnected,
    UsbConnected,
    UsbRemoved,
    CapsLockOn,
    CapsLockOff,
    MicMuted,
    MicActive
};

struct EventHudState {
    bool active = false;
    EventHudKind kind = EventHudKind::None;
    std::wstring title;
    std::wstring subtitle;
    D2D1_COLOR_F accentColor = D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f);
    D2D1_COLOR_F secondaryColor = D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f);
    int batteryPercent = -1;
    float durationSec = 2.0f;
    float elapsedSec = 0.0f;
};

struct RenderState {
    BarStyle style = BarStyle::MacBookNotch;
    float dt = 0.016f;
    float width = 230.0f;
    float height = 34.0f;
    float topOffset = 0.0f;
    float opacity = 1.0f;
    float expandProgress = 0.0f; // 0 = compacto, 1 = expandido
    float marqueeOffset = 0.0f;
    float pixelShiftX = 0.0f;
    float pixelShiftY = 0.0f;

    float volumeHudAlpha = 0.0f;
    float volumeLevel = 0.5f;

    PowerHudMode powerMode = PowerHudMode::None;
    float powerHudAlpha = 0.0f;
    float powerPulseTime = 0.0f;

    EventHudState eventHud;
    float eventHudAlpha = 0.0f;

    // Micro-animaciones visuales
    std::wstring prevTitle;
    std::wstring prevArtist;
    float trackTransition = 1.0f;
    bool playWaveActive = false;
    float playWaveProgress = 0.0f;
    bool cursorInside = false;
    float cursorDipX = 0.0f;
    float cursorDipY = 0.0f;
    D2D1_POINT_2F cursorDip{ -1000.0f, -1000.0f };
    bool isMouseDown = false;

    MediaSnapshot media;
    SystemStatus sys;
    std::array<float, 7> bars{};
    PomodoroTimer pomodoro;
};

struct HitTargets {
    D2D1_RECT_F pillBounds{};
    D2D1_RECT_F prevBtn{};
    D2D1_RECT_F playBtn{};
    D2D1_RECT_F nextBtn{};
    D2D1_RECT_F progressBar{};
    D2D1_RECT_F pomoToggleBtn{};
    D2D1_RECT_F pomoResetBtn{};
};

class Renderer {
public:
    bool Initialize(HWND hwnd, UINT pixelWidth, UINT pixelHeight, float dpi);
    void Resize(UINT pixelWidth, UINT pixelHeight, float dpi);
    void Render(const RenderState& st);
    bool IsAnimating() const;

    const HitTargets& GetHitTargets() const { return m_hits; }

private:
    bool CreateDeviceResources();
    void DiscardDeviceDependentResources();
    void UpdateAlbumArtIfNeeded(const MediaSnapshot& media);
    void BuildAmbientGlowBitmap();
    void DrawTextWithEdgeFade(const D2D1_RECT_F& clipRect, bool fadeLeft, bool fadeRight,
                              const std::wstring& text, IDWriteTextFormat* fmt,
                              const D2D1_RECT_F& textRect, const D2D1_COLOR_F& color);
    void DrawTabularText(const std::wstring& text, IDWriteTextFormat* fmt,
                         const D2D1_RECT_F& rect, DWRITE_TEXT_ALIGNMENT align, const D2D1_COLOR_F& color);
    void DrawNotchShape(const RenderState& st, const D2D1_RECT_F& rect);
    void DrawCompactContent(const RenderState& st, const D2D1_RECT_F& rect);
    void DrawExpandedContent(const RenderState& st, const D2D1_RECT_F& rect);
    void DrawVolumeOverlay(const RenderState& st, const D2D1_RECT_F& rect);
    void DrawSpectrumBars(const std::array<float, 7>& bars, float x, float cy, float maxH, float alpha);
    void DrawPomodoroRing(float cx, float cy, float radius, float progress, bool isBreak, float alpha);
    void DrawLightningIcon(float cx, float cy, float scale, const D2D1_COLOR_F& color);
    void DrawBatteryIcon(float x, float cy, int percent, bool charging, const D2D1_COLOR_F& color, float alpha);
    void DrawPowerHudCompact(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawPowerWingBadge(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawEventHudCompact(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawEventHudWingBadge(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawEventHudIcon(EventHudKind kind, float cx, float cy, const D2D1_COLOR_F& col, float alpha);
    void DrawCompactClock(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawExpandedIdleContent(const RenderState& st, const D2D1_RECT_F& rect, float alpha);
    void DrawProgressArcRing(float cx, float cy, float radius, float strokeW, float progress,
                             const D2D1_COLOR_F& trackCol, const D2D1_COLOR_F& arcCol);

    HWND m_hwnd = nullptr;
    UINT m_pixelW = 0;
    UINT m_pixelH = 0;
    float m_dpi = 96.0f;

    Microsoft::WRL::ComPtr<ID3D11Device> m_d3dDevice;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> m_swapChain;
    Microsoft::WRL::ComPtr<IDCompositionDevice> m_dcompDevice;
    Microsoft::WRL::ComPtr<IDCompositionTarget> m_dcompTarget;
    Microsoft::WRL::ComPtr<IDCompositionVisual> m_dcompVisual;

    Microsoft::WRL::ComPtr<ID2D1Factory1> m_d2dFactory;
    Microsoft::WRL::ComPtr<ID2D1Device> m_d2dDevice;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> m_dc;
    Microsoft::WRL::ComPtr<IDWriteFactory> m_dwrite;
    Microsoft::WRL::ComPtr<IWICImagingFactory> m_wic;

    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontTitle;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontSub;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontSmall;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontIcon;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontClockTime;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontClockDate;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontHeroTime;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontHeroSec;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_fontHeroDate;
    Microsoft::WRL::ComPtr<IDWriteTypography> m_tabularTypography;

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> m_brush;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> m_clockAccentBrush;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> m_glassRimBrush;
    Microsoft::WRL::ComPtr<ID2D1Effect> m_blurEffect;
    Microsoft::WRL::ComPtr<ID2D1Effect> m_shadowEffect;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> m_albumBitmap;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> m_ambientGlowBitmap;
    uint64_t m_cachedArtHash = 0;
    D2D1_COLOR_F m_accentColor = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
    D2D1_COLOR_F m_targetAccentColor = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
    float m_artScale = 1.0f;
    float m_artScaleTarget = 1.0f;
    float m_artAlpha = 1.0f;

    HitTargets m_hits{};
};
