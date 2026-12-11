#include "Renderer.h"
#include <cmath>
#include <algorithm>
#include <ctime>

using Microsoft::WRL::ComPtr;

bool Renderer::Initialize(HWND hwnd, UINT pixelWidth, UINT pixelHeight, float dpi) {
    m_hwnd = hwnd;
    m_pixelW = pixelWidth;
    m_pixelH = pixelHeight;
    m_dpi = dpi;

    D2D1_FACTORY_OPTIONS opts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opts,
                                 reinterpret_cast<void**>(m_d2dFactory.GetAddressOf())))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(m_dwrite.GetAddressOf())))) return false;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&m_wic)))) return false;

    m_dwrite->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.5f, L"es-PE", &m_fontTitle);
    m_dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"es-PE", &m_fontSub);
    m_dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.5f, L"es-PE", &m_fontSmall);
    m_dwrite->CreateTextFormat(L"Segoe MDL2 Assets", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 15.0f, L"es-PE", &m_fontIcon);
    m_dwrite->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f, L"es-PE", &m_fontClockTime);
    m_dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"es-PE", &m_fontClockDate);
    m_dwrite->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 26.0f, L"es-PE", &m_fontHeroTime);
    m_dwrite->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 15.0f, L"es-PE", &m_fontHeroSec);
    m_dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                               DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.0f, L"es-PE", &m_fontHeroDate);
    if (SUCCEEDED(m_dwrite->CreateTypography(&m_tabularTypography)) && m_tabularTypography) {
        m_tabularTypography->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1 });
    }

    if (m_fontTitle) {
        m_fontTitle->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontTitle->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontSub) {
        m_fontSub->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontSub->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontSmall) {
        m_fontSmall->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontSmall->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontIcon) {
        m_fontIcon->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_fontIcon->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontClockTime) {
        m_fontClockTime->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontClockTime->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontClockDate) {
        m_fontClockDate->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontClockDate->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (m_fontHeroTime) {
        m_fontHeroTime->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontHeroTime->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    }
    if (m_fontHeroSec) {
        m_fontHeroSec->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontHeroSec->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    }
    if (m_fontHeroDate) {
        m_fontHeroDate->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        m_fontHeroDate->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    return CreateDeviceResources();
}

bool Renderer::CreateDeviceResources() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                 levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
                                 &m_d3dDevice, nullptr, nullptr))) return false;

    ComPtr<IDXGIDevice> dxgiDevice;
    m_d3dDevice.As(&dxgiDevice);

    ComPtr<IDXGIAdapter> adapter;
    dxgiDevice->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> factory;
    adapter->GetParent(IID_PPV_ARGS(&factory));

    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.Width = m_pixelW;
    scDesc.Height = m_pixelH;
    scDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scDesc.SampleDesc.Count = 1;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = 2;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    scDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    if (FAILED(factory->CreateSwapChainForComposition(dxgiDevice.Get(), &scDesc, nullptr, &m_swapChain)))
        return false;

    if (FAILED(m_d2dFactory->CreateDevice(dxgiDevice.Get(), &m_d2dDevice))) return false;
    if (FAILED(m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_dc))) return false;
    m_dc->SetDpi(m_dpi, m_dpi);
    m_dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    m_dc->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &m_brush);
    m_dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f), &m_clockAccentBrush);
    m_dc->CreateEffect(CLSID_D2D1GaussianBlur, &m_blurEffect);

    if (FAILED(DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&m_dcompDevice)))) return false;
    if (FAILED(m_dcompDevice->CreateTargetForHwnd(m_hwnd, TRUE, &m_dcompTarget))) return false;
    if (FAILED(m_dcompDevice->CreateVisual(&m_dcompVisual))) return false;

    m_dcompVisual->SetContent(m_swapChain.Get());
    m_dcompTarget->SetRoot(m_dcompVisual.Get());
    m_dcompDevice->Commit();

    Resize(m_pixelW, m_pixelH, m_dpi);
    return true;
}

void Renderer::Resize(UINT pixelWidth, UINT pixelHeight, float dpi) {
    if (!m_dc || !m_swapChain) return;
    m_pixelW = std::max<UINT>(1, pixelWidth);
    m_pixelH = std::max<UINT>(1, pixelHeight);
    m_dpi = dpi;

    m_dc->SetTarget(nullptr);
    m_swapChain->ResizeBuffers(2, m_pixelW, m_pixelH, DXGI_FORMAT_B8G8R8A8_UNORM, 0);

    ComPtr<IDXGISurface> surface;
    if (SUCCEEDED(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&surface)))) {
        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            m_dpi, m_dpi);
        ComPtr<ID2D1Bitmap1> target;
        if (SUCCEEDED(m_dc->CreateBitmapFromDxgiSurface(surface.Get(), &props, &target))) {
            m_dc->SetTarget(target.Get());
        }
    }
    m_dc->SetDpi(m_dpi, m_dpi);
}

void Renderer::DiscardDeviceDependentResources() {
    m_albumBitmap.Reset();
    m_ambientGlowBitmap.Reset();
    m_blurEffect.Reset();
    m_shadowEffect.Reset();
    m_glassRimBrush.Reset();
    m_cachedArtHash = 0;
    m_brush.Reset();
    m_clockAccentBrush.Reset();
    m_dc.Reset();
    m_d2dDevice.Reset();
    m_swapChain.Reset();
    m_dcompVisual.Reset();
    m_dcompTarget.Reset();
    m_dcompDevice.Reset();
    m_d3dDevice.Reset();
}

bool Renderer::IsAnimating() const {
    float dc = std::max({
        std::fabs(m_accentColor.r - m_targetAccentColor.r),
        std::fabs(m_accentColor.g - m_targetAccentColor.g),
        std::fabs(m_accentColor.b - m_targetAccentColor.b)
    });
    if (dc >= 0.005f) return true;
    if (std::fabs(m_artScale - m_artScaleTarget) >= 0.005f) return true;
    if (std::fabs(1.0f - m_artAlpha) >= 0.005f) return true;
    return false;
}

void Renderer::BuildAmbientGlowBitmap() {
    m_ambientGlowBitmap.Reset();
    if (!m_dc || !m_albumBitmap || !m_blurEffect) return;

    const UINT glowSize = 128;
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    ComPtr<ID2D1Bitmap1> glowTarget;
    if (FAILED(m_dc->CreateBitmap(D2D1::SizeU(glowSize, glowSize), nullptr, 0, &bp, &glowTarget)) || !glowTarget) {
        return;
    }

    D2D1_SIZE_F srcSz = m_albumBitmap->GetSize();
    if (srcSz.width <= 0.0f || srcSz.height <= 0.0f) return;

    m_blurEffect->SetInput(0, m_albumBitmap.Get());
    m_blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 28.0f);
    m_blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);

    ComPtr<ID2D1Image> prevTarget;
    m_dc->GetTarget(&prevTarget);
    float prevDpiX = m_dpi, prevDpiY = m_dpi;
    m_dc->GetDpi(&prevDpiX, &prevDpiY);

    m_dc->SetTarget(glowTarget.Get());
    m_dc->SetDpi(96.0f, 96.0f);
    m_dc->BeginDraw();
    m_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    float sx = static_cast<float>(glowSize) / srcSz.width;
    float sy = static_cast<float>(glowSize) / srcSz.height;
    m_dc->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy));
    m_dc->DrawImage(m_blurEffect.Get(), D2D1_INTERPOLATION_MODE_LINEAR);
    m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    HRESULT hr = m_dc->EndDraw();

    m_dc->SetTarget(prevTarget.Get());
    m_dc->SetDpi(prevDpiX, prevDpiY);
    m_blurEffect->SetInput(0, nullptr);

    if (SUCCEEDED(hr)) {
        m_ambientGlowBitmap = glowTarget;
    }
}

static uint64_t ComputeFnv1a64(const std::vector<uint8_t>& data) {
    if (data.empty()) return 0;
    uint64_t h = 14695981039346656037ULL;
    for (uint8_t b : data) {
        h ^= b;
        h *= 1099511628211ULL;
    }
    h ^= static_cast<uint64_t>(data.size());
    h *= 1099511628211ULL;
    return (h == 0) ? 1 : h;
}

void Renderer::UpdateAlbumArtIfNeeded(const MediaSnapshot& media) {
    uint64_t newHash = ComputeFnv1a64(media.thumbnailBytes);
    if (newHash == 0) {
        if (m_cachedArtHash != 0 || m_albumBitmap) {
            m_cachedArtHash = 0;
            m_albumBitmap.Reset();
            m_ambientGlowBitmap.Reset();
            m_targetAccentColor = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
            m_artAlpha = 1.0f;
        }
        return;
    }
    if (newHash == m_cachedArtHash && m_albumBitmap != nullptr) return;

    m_albumBitmap.Reset();
    m_ambientGlowBitmap.Reset();
    m_cachedArtHash = 0;
    m_targetAccentColor = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);

    if (!m_wic || !m_dc) return;

    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;

    if (FAILED(m_wic->CreateStream(&stream))) return;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(media.thumbnailBytes.data()),
                                            static_cast<DWORD>(media.thumbnailBytes.size())))) return;
    if (FAILED(m_wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder))) return;
    if (FAILED(decoder->GetFrame(0, &frame))) return;
    if (FAILED(m_wic->CreateFormatConverter(&converter))) return;
    if (FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) return;

    if (SUCCEEDED(m_dc->CreateBitmapFromWicBitmap(converter.Get(), nullptr, &m_albumBitmap)) && m_albumBitmap) {
        m_cachedArtHash = newHash;
        m_artAlpha = 0.0f;
        BuildAmbientGlowBitmap();
    } else {
        m_albumBitmap.Reset();
        m_ambientGlowBitmap.Reset();
        m_cachedArtHash = 0;
        return;
    }

    // Extraer color dominante vibrante para el borde ambiental y las barras de espectro
    UINT w = 0, h = 0;
    if (SUCCEEDED(converter->GetSize(&w, &h)) && w > 0 && h > 0) {
        std::vector<BYTE> px(w * h * 4);
        if (SUCCEEDED(converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(px.size()), px.data()))) {
            double rSum = 0, gSum = 0, bSum = 0, weightSum = 0;
            UINT step = std::max<UINT>(1, (w * h) / 400);
            for (UINT i = 0; i < w * h; i += step) {
                float b = px[i * 4 + 0] / 255.0f;
                float g = px[i * 4 + 1] / 255.0f;
                float r = px[i * 4 + 2] / 255.0f;
                float mx = std::max({ r, g, b }), mn = std::min({ r, g, b });
                float sat = (mx > 0.05f) ? (mx - mn) / mx : 0.0f;
                float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                if (lum > 0.15f && lum < 0.90f) {
                    double weight = 0.2 + sat * 2.5;
                    rSum += r * weight; gSum += g * weight; bSum += b * weight;
                    weightSum += weight;
                }
            }
            if (weightSum > 0.0) {
                float r = static_cast<float>(rSum / weightSum);
                float g = static_cast<float>(gSum / weightSum);
                float b = static_cast<float>(bSum / weightSum);
                // Elevar luminosidad mínima para visibilidad sobre negro puro
                float boost = std::max(1.0f, 0.65f / std::max(0.15f, std::max({ r, g, b })));
                m_targetAccentColor = D2D1::ColorF(std::min(1.0f, r * boost),
                                                   std::min(1.0f, g * boost),
                                                   std::min(1.0f, b * boost), 1.0f);
            }
        }
    }
}

void Renderer::DrawTabularText(const std::wstring& text, IDWriteTextFormat* fmt,
                               const D2D1_RECT_F& rect, DWRITE_TEXT_ALIGNMENT align, const D2D1_COLOR_F& color) {
    if (!m_dc || !m_dwrite || !m_brush || !fmt || text.empty()) return;
    float w = rect.right - rect.left;
    float h = rect.bottom - rect.top;
    if (w <= 0.0f || h <= 0.0f) return;

    ComPtr<IDWriteTextLayout> layout;
    UINT32 len = static_cast<UINT32>(text.size());
    if (SUCCEEDED(m_dwrite->CreateTextLayout(text.c_str(), len, fmt, w, h, &layout)) && layout) {
        if (m_tabularTypography) {
            layout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, len });
        }
        layout->SetTextAlignment(align);
        layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_brush->SetColor(color);
        m_dc->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout.Get(), m_brush.Get());
    }
}

void Renderer::DrawTextWithEdgeFade(const D2D1_RECT_F& clipRect, bool fadeLeft, bool fadeRight,
                                    const std::wstring& text, IDWriteTextFormat* fmt,
                                    const D2D1_RECT_F& textRect, const D2D1_COLOR_F& color) {
    if (!m_dc || !m_brush || !fmt || text.empty()) return;
    float w = clipRect.right - clipRect.left;
    float h = clipRect.bottom - clipRect.top;
    if (w <= 1.0f || h <= 1.0f) return;

    if (!fadeLeft && !fadeRight) {
        m_dc->PushAxisAlignedClip(clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_brush->SetColor(color);
        m_dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt, textRect, m_brush.Get());
        m_dc->PopAxisAlignedClip();
        return;
    }

    float fadeFrac = std::clamp(10.0f / w, 0.02f, 0.28f);
    D2D1_GRADIENT_STOP stops[4] = {
        { 0.0f,             D2D1::ColorF(1.0f, 1.0f, 1.0f, fadeLeft  ? 0.0f : 1.0f) },
        { fadeFrac,         D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
        { 1.0f - fadeFrac,  D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
        { 1.0f,             D2D1::ColorF(1.0f, 1.0f, 1.0f, fadeRight ? 0.0f : 1.0f) }
    };
    ComPtr<ID2D1GradientStopCollection> stopCol;
    ComPtr<ID2D1LinearGradientBrush> maskBrush;
    if (SUCCEEDED(m_dc->CreateGradientStopCollection(stops, 4, &stopCol)) &&
        SUCCEEDED(m_dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(clipRect.left, clipRect.top),
                                                D2D1::Point2F(clipRect.right, clipRect.top)),
            stopCol.Get(), &maskBrush))) {
        m_dc->PushLayer(D2D1::LayerParameters(clipRect, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                              D2D1::IdentityMatrix(), 1.0f, maskBrush.Get()), nullptr);
        m_brush->SetColor(color);
        m_dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt, textRect, m_brush.Get());
        m_dc->PopLayer();
    } else {
        m_dc->PushAxisAlignedClip(clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_brush->SetColor(color);
        m_dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt, textRect, m_brush.Get());
        m_dc->PopAxisAlignedClip();
    }
}

static D2D1_COLOR_F GetPowerColor(PowerHudMode mode) {
    if (mode == PowerHudMode::Charging) {
        // Verde #22C55E
        return D2D1::ColorF(34.0f / 255.0f, 197.0f / 255.0f, 94.0f / 255.0f, 1.0f);
    }
    if (mode == PowerHudMode::LowBattery) {
        // Ámbar / naranja #F59E0B
        return D2D1::ColorF(245.0f / 255.0f, 158.0f / 255.0f, 11.0f / 255.0f, 1.0f);
    }
    return D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
}

static D2D1_COLOR_F LerpColor(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t, float alpha = 1.0f) {
    t = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        alpha);
}

void Renderer::DrawNotchShape(const RenderState& st, const D2D1_RECT_F& rect) {
    if (!m_dc || !m_brush || !m_d2dFactory) return;
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    float pt = (st.powerMode != PowerHudMode::None) ? std::clamp(st.powerHudAlpha, 0.0f, 1.0f) : 0.0f;
    float et = st.eventHud.active ? std::clamp(st.eventHudAlpha, 0.0f, 1.0f) : 0.0f;
    D2D1_COLOR_F pCol = (et > pt) ? st.eventHud.accentColor : GetPowerColor(st.powerMode);
    float activeT = std::max(pt, et);
    float activePulseTime = (et > pt) ? st.eventHud.elapsedSec : st.powerPulseTime;

    float pulse = 0.5f + 0.5f * std::sin(activePulseTime * 6.0f);
    float burst = (st.powerMode == PowerHudMode::Charging || et > 0.05f)
        ? std::max(0.0f, 1.0f - activePulseTime / 0.65f)
        : 0.0f;
    D2D1_COLOR_F borderCol = LerpColor(m_accentColor, pCol, activeT, 1.0f);

    auto drawSpotlight = [&](ID2D1Geometry* geo, const D2D1_ROUNDED_RECT* rr) {
        if (!st.cursorInside || !std::isfinite(st.cursorDipX) || !std::isfinite(st.cursorDipY)) return;
        D2D1_GRADIENT_STOP sStops[2] = {
            { 0.0f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.13f * st.opacity) },
            { 1.0f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.0f) }
        };
        ComPtr<ID2D1GradientStopCollection> stopCol;
        ComPtr<ID2D1RadialGradientBrush> radBrush;
        D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES props = D2D1::RadialGradientBrushProperties(
            D2D1::Point2F(st.cursorDipX, st.cursorDipY), D2D1::Point2F(0.0f, 0.0f), 95.0f, 95.0f);
        if (SUCCEEDED(m_dc->CreateGradientStopCollection(sStops, 2, &stopCol)) &&
            SUCCEEDED(m_dc->CreateRadialGradientBrush(props, stopCol.Get(), &radBrush))) {
            if (geo) m_dc->FillGeometry(geo, radBrush.Get());
            else if (rr) m_dc->FillRoundedRectangle(*rr, radBrush.Get());
        }
    };

    auto drawPlayWave = [&](ID2D1Geometry* geo, const D2D1_ROUNDED_RECT* rr) {
        if (!st.playWaveActive || st.playWaveProgress <= 0.0f || st.playWaveProgress >= 1.0f) return;
        float w = rect.right - rect.left;
        float pos = std::clamp(st.playWaveProgress, 0.0f, 1.0f);
        float waveFade = std::sin(pos * 3.14159265f) * st.opacity;
        float x0 = rect.left - 50.0f + (w + 100.0f) * pos;
        float x1 = x0 + 95.0f;
        D2D1_GRADIENT_STOP wStops[4] = {
            { 0.0f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.0f) },
            { 0.35f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.85f * waveFade) },
            { 0.70f, D2D1::ColorF(0.506f, 0.549f, 0.973f, 0.55f * waveFade) },
            { 1.0f, D2D1::ColorF(0.506f, 0.549f, 0.973f, 0.0f) }
        };
        ComPtr<ID2D1GradientStopCollection> stopCol;
        ComPtr<ID2D1LinearGradientBrush> waveBrush;
        if (SUCCEEDED(m_dc->CreateGradientStopCollection(wStops, 4, &stopCol)) &&
            SUCCEEDED(m_dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, rect.top), D2D1::Point2F(x1, rect.bottom)),
                stopCol.Get(), &waveBrush))) {
            if (geo) m_dc->DrawGeometry(geo, waveBrush.Get(), 1.9f);
            else if (rr) m_dc->DrawRoundedRectangle(*rr, waveBrush.Get(), 1.9f);
        }
    };

    if (st.style == BarStyle::MacBookNotch) {
        // Geometría orgánica MacBook: curvas cóncavas superiores fusionadas en Y=0 y esquinas inferiores redondeadas
        float rTop = 10.0f;
        float rBot = std::min(18.0f, (rect.bottom - rect.top) * 0.45f);

        ComPtr<ID2D1PathGeometry> geo;
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&geo)) && SUCCEEDED(geo->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(rect.left - rTop, rect.top), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(rect.left, rect.top + rTop),
                                          D2D1::SizeF(rTop, rTop), 0.0f,
                                          D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->AddLine(D2D1::Point2F(rect.left, rect.bottom - rBot));
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(rect.left + rBot, rect.bottom),
                                          D2D1::SizeF(rBot, rBot), 0.0f,
                                          D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->AddLine(D2D1::Point2F(rect.right - rBot, rect.bottom));
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(rect.right, rect.bottom - rBot),
                                          D2D1::SizeF(rBot, rBot), 0.0f,
                                          D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->AddLine(D2D1::Point2F(rect.right, rect.top + rTop));
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(rect.right + rTop, rect.top),
                                          D2D1::SizeF(rTop, rTop), 0.0f,
                                          D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();

            // Relleno negro puro (#050505) con tinte sutil durante alertas
            m_brush->SetColor(D2D1::ColorF(
                0.02f + pCol.r * (0.06f * activeT),
                0.02f + pCol.g * (0.06f * activeT),
                0.025f + pCol.b * (0.06f * activeT),
                0.98f * st.opacity));
            m_dc->FillGeometry(geo.Get(), m_brush.Get());
            drawSpotlight(geo.Get(), nullptr);

            if (activeT > 0.02f) {
                float haloAlpha = (0.14f + 0.12f * pulse + 0.20f * burst) * activeT * st.opacity;
                m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, haloAlpha));
                m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 3.0f + burst * 2.4f);
            }

            if (activeT <= 0.02f) {
                // Glass Rim: blanco especular sutil arriba -> color de acento/reloj abajo
                D2D1_COLOR_F botCol = (!st.media.isPlaying && !st.pomodoro.IsActiveOrStarted())
                    ? D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.34f * st.opacity)
                    : D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, 0.38f * st.opacity);
                D2D1_GRADIENT_STOP stops[2] = {
                    { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * st.opacity) },
                    { 1.0f, botCol }
                };
                ComPtr<ID2D1GradientStopCollection> stopCol;
                m_glassRimBrush.Reset();
                if (SUCCEEDED(m_dc->CreateGradientStopCollection(stops, 2, &stopCol)) &&
                    SUCCEEDED(m_dc->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top), D2D1::Point2F(rect.left, rect.bottom)),
                        stopCol.Get(), &m_glassRimBrush))) {
                    m_dc->DrawGeometry(geo.Get(), m_glassRimBrush.Get(), 1.05f);
                } else {
                    m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, 0.32f * st.opacity));
                    m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 1.0f);
                }
            } else {
                float activeBorderAlpha = 0.76f + 0.18f * pulse;
                float borderAlpha = (0.32f * (1.0f - activeT) + activeBorderAlpha * activeT) * st.opacity;
                m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, borderAlpha));
                m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 1.0f + 0.65f * activeT);
            }
            drawPlayWave(geo.Get(), nullptr);
        }
    } else {
        // Estilo iPhone: cápsula flotante completamente redondeada con Drop Shadow suave y Glass Rim
        float radius = std::min(22.0f, (rect.bottom - rect.top) * 0.5f);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rect, radius, radius);

        // Drop Shadow exterior debajo de la cápsula (offset Y +4 DIPs, expansión 3 DIPs)
        D2D1_RECT_F shOuter = D2D1::RectF(rect.left - 3.0f, rect.top + 1.0f, rect.right + 3.0f, rect.bottom + 7.0f);
        D2D1_RECT_F shInner = D2D1::RectF(rect.left - 1.2f, rect.top + 2.5f, rect.right + 1.2f, rect.bottom + 5.2f);
        m_brush->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.16f * st.opacity));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(shOuter, radius + 3.0f, radius + 3.0f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.26f * st.opacity));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(shInner, radius + 1.2f, radius + 1.2f), m_brush.Get());

        D2D1_COLOR_F baseTint = D2D1::ColorF(
            0.03f + m_accentColor.r * 0.04f,
            0.03f + m_accentColor.g * 0.04f,
            0.04f + m_accentColor.b * 0.04f,
            1.0f);
        D2D1_COLOR_F powerTint = D2D1::ColorF(
            0.03f + pCol.r * 0.08f,
            0.03f + pCol.g * 0.08f,
            0.04f + pCol.b * 0.08f,
            1.0f);
        m_brush->SetColor(LerpColor(baseTint, powerTint, activeT, 0.94f * st.opacity));
        m_dc->FillRoundedRectangle(rr, m_brush.Get());
        drawSpotlight(nullptr, &rr);

        if (activeT > 0.02f) {
            float haloAlpha = (0.14f + 0.12f * pulse + 0.20f * burst) * activeT * st.opacity;
            m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, haloAlpha));
            m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 3.0f + burst * 2.4f);
        }

        if (activeT <= 0.02f) {
            D2D1_COLOR_F botCol = (!st.media.isPlaying && !st.pomodoro.IsActiveOrStarted())
                ? D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.36f * st.opacity)
                : D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, 0.38f * st.opacity);
            D2D1_GRADIENT_STOP stops[2] = {
                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * st.opacity) },
                { 1.0f, botCol }
            };
            ComPtr<ID2D1GradientStopCollection> stopCol;
            m_glassRimBrush.Reset();
            if (SUCCEEDED(m_dc->CreateGradientStopCollection(stops, 2, &stopCol)) &&
                SUCCEEDED(m_dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top), D2D1::Point2F(rect.left, rect.bottom)),
                    stopCol.Get(), &m_glassRimBrush))) {
                m_dc->DrawRoundedRectangle(rr, m_glassRimBrush.Get(), 1.1f);
            } else {
                m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, 0.42f * st.opacity));
                m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 1.0f);
            }
        } else {
            float activeBorderAlpha = 0.76f + 0.18f * pulse;
            float borderAlpha = (0.42f * (1.0f - activeT) + activeBorderAlpha * activeT) * st.opacity;
            m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, borderAlpha));
            m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 1.1f + 0.6f * activeT);
        }
        drawPlayWave(nullptr, &rr);
    }
}

void Renderer::DrawLightningIcon(float cx, float cy, float scale, const D2D1_COLOR_F& color) {
    ComPtr<ID2D1PathGeometry> bolt;
    ComPtr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&bolt)) && SUCCEEDED(bolt->Open(&sink))) {
        sink->BeginFigure(D2D1::Point2F(cx + 1.4f * scale, cy - 6.0f * scale), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(cx - 3.8f * scale, cy + 0.4f * scale));
        sink->AddLine(D2D1::Point2F(cx - 0.3f * scale, cy + 0.4f * scale));
        sink->AddLine(D2D1::Point2F(cx - 1.4f * scale, cy + 6.0f * scale));
        sink->AddLine(D2D1::Point2F(cx + 3.8f * scale, cy - 0.4f * scale));
        sink->AddLine(D2D1::Point2F(cx + 0.3f * scale, cy - 0.4f * scale));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();

        m_brush->SetColor(color);
        m_dc->FillGeometry(bolt.Get(), m_brush.Get());
    }
}

void Renderer::DrawBatteryIcon(float x, float cy, int percent, bool charging, const D2D1_COLOR_F& color, float alpha) {
    float pct = std::clamp(static_cast<float>(percent) / 100.0f, 0.05f, 1.0f);
    D2D1_RECT_F body = D2D1::RectF(x, cy - 5.2f, x + 19.5f, cy + 5.2f);
    D2D1_RECT_F cap  = D2D1::RectF(x + 20.5f, cy - 2.1f, x + 22.3f, cy + 2.1f);

    m_brush->SetColor(D2D1::ColorF(color.r, color.g, color.b, 0.85f * alpha));
    m_dc->DrawRoundedRectangle(D2D1::RoundedRect(body, 2.4f, 2.4f), m_brush.Get(), 1.2f);
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(cap, 0.9f, 0.9f), m_brush.Get());

    float maxFillW = 15.1f;
    D2D1_RECT_F fill = D2D1::RectF(body.left + 2.2f, body.top + 2.2f,
                                    body.left + 2.2f + maxFillW * pct, body.bottom - 2.2f);
    m_brush->SetColor(D2D1::ColorF(color.r, color.g, color.b, 0.95f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(fill, 1.2f, 1.2f), m_brush.Get());

    if (charging) {
        DrawLightningIcon(body.left + 9.75f, cy, 0.65f, D2D1::ColorF(0.05f, 0.08f, 0.06f, alpha));
    }
}

void Renderer::DrawPowerHudCompact(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    if (st.powerMode == PowerHudMode::None || alpha <= 0.02f) return;

    D2D1_COLOR_F pCol = GetPowerColor(st.powerMode);
    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    float pulse = 0.5f + 0.5f * std::sin(st.powerPulseTime * 6.0f);

    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (st.powerMode == PowerHudMode::Charging) {
        float iconCx = rect.left + 26.0f + st.pixelShiftX;
        float haloR = 11.5f + 2.0f * pulse;
        m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, (0.20f + 0.14f * pulse) * alpha));
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCx, cy), haloR, haloR), m_brush.Get());
        DrawLightningIcon(iconCx, cy, 1.0f, D2D1::ColorF(pCol.r, pCol.g, pCol.b, alpha));

        D2D1_RECT_F labelR = D2D1::RectF(iconCx + 15.0f, rect.top, rect.right - 92.0f, rect.bottom);
        m_brush->SetColor(D2D1::ColorF(0.96f, 0.98f, 0.97f, alpha));
        if (m_fontTitle) {
            m_dc->DrawTextW(L"Cargando", 8, m_fontTitle.Get(), labelR, m_brush.Get());
        }

        DrawBatteryIcon(rect.right - 84.0f + st.pixelShiftX, cy, st.sys.batteryPercent, true, pCol, alpha);

        std::wstring pct = std::to_wstring(st.sys.batteryPercent) + L"%";
        D2D1_RECT_F pctR = D2D1::RectF(rect.right - 58.0f, rect.top, rect.right - 14.0f, rect.bottom);
        m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, alpha));
        if (m_fontTitle) {
            m_fontTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            m_dc->DrawTextW(pct.c_str(), static_cast<UINT32>(pct.size()), m_fontTitle.Get(), pctR, m_brush.Get());
            m_fontTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    } else {
        float iconX = rect.left + 16.0f + st.pixelShiftX;
        DrawBatteryIcon(iconX, cy, st.sys.batteryPercent, false, pCol, alpha);

        D2D1_RECT_F labelR = D2D1::RectF(iconX + 29.0f, rect.top, rect.right - 58.0f, rect.bottom);
        m_brush->SetColor(D2D1::ColorF(0.98f, 0.94f, 0.88f, alpha));
        if (m_fontSmall) {
            m_dc->DrawTextW(L"Batería baja", 12, m_fontSmall.Get(), labelR, m_brush.Get());
        }

        std::wstring pct = std::to_wstring(st.sys.batteryPercent) + L"%";
        D2D1_RECT_F pctR = D2D1::RectF(rect.right - 56.0f, rect.top, rect.right - 14.0f, rect.bottom);
        m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, alpha));
        if (m_fontTitle) {
            m_fontTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            m_dc->DrawTextW(pct.c_str(), static_cast<UINT32>(pct.size()), m_fontTitle.Get(), pctR, m_brush.Get());
            m_fontTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    }

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawPowerWingBadge(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    if (st.powerMode == PowerHudMode::None || alpha <= 0.02f) return;

    D2D1_COLOR_F pCol = GetPowerColor(st.powerMode);
    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    D2D1_RECT_F pill = D2D1::RectF(rect.right - 78.0f + st.pixelShiftX, cy - 10.5f,
                                    rect.right - 10.0f + st.pixelShiftX, cy + 10.5f);

    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, 0.16f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 10.5f, 10.5f), m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, 0.55f * alpha));
    m_dc->DrawRoundedRectangle(D2D1::RoundedRect(pill, 10.5f, 10.5f), m_brush.Get(), 1.0f);

    if (st.powerMode == PowerHudMode::Charging) {
        DrawLightningIcon(pill.left + 12.0f, cy, 0.78f, D2D1::ColorF(pCol.r, pCol.g, pCol.b, alpha));
    } else {
        DrawBatteryIcon(pill.left + 6.0f, cy, st.sys.batteryPercent, false, pCol, alpha);
    }

    std::wstring pct = std::to_wstring(st.sys.batteryPercent) + L"%";
    float textLeft = (st.powerMode == PowerHudMode::Charging) ? (pill.left + 20.0f) : (pill.left + 30.0f);
    D2D1_RECT_F pctR = D2D1::RectF(textLeft, pill.top, pill.right - 7.0f, pill.bottom);
    m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, alpha));
    if (m_fontSmall) {
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        m_dc->DrawTextW(pct.c_str(), static_cast<UINT32>(pct.size()), m_fontSmall.Get(), pctR, m_brush.Get());
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawSpectrumBars(const std::array<float, 7>& bars, float x, float cy, float maxH, float alpha) {
    float barW = 2.6f;
    float gap = 2.2f;
    m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, alpha));
    for (int i = 0; i < 7; ++i) {
        float h = std::max(3.0f, bars[i] * maxH);
        D2D1_RECT_F r = D2D1::RectF(x + i * (barW + gap), cy - h * 0.5f, x + i * (barW + gap) + barW, cy + h * 0.5f);
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(r, 1.3f, 1.3f), m_brush.Get());
    }
}

void Renderer::DrawProgressArcRing(float cx, float cy, float radius, float strokeW, float progress,
                                   const D2D1_COLOR_F& trackCol, const D2D1_COLOR_F& arcCol) {
    if (!m_d2dFactory || !m_dc || !m_brush || radius <= 0.0f || strokeW <= 0.0f) return;
    if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(radius)) return;
    if (!std::isfinite(progress)) progress = 0.0f;
    progress = std::clamp(progress, 0.0f, 1.0f);

    m_brush->SetColor(trackCol);
    m_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), m_brush.Get(), strokeW);

    if (progress >= 0.999f) {
        m_brush->SetColor(arcCol);
        m_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), m_brush.Get(), strokeW);
    } else if (progress > 0.01f) {
        float angle = progress * 6.2831853f;
        float startX = cx;
        float startY = cy - radius;
        float endX = cx + radius * std::sin(angle);
        float endY = cy - radius * std::cos(angle);
        if (!std::isfinite(endX) || !std::isfinite(endY)) return;

        ComPtr<ID2D1PathGeometry> arc;
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&arc)) && SUCCEEDED(arc->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(startX, startY), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(endX, endY), D2D1::SizeF(radius, radius), 0.0f,
                                          D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                          (progress > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();

            m_brush->SetColor(arcCol);
            m_dc->DrawGeometry(arc.Get(), m_brush.Get(), strokeW);
        }
    }
}

void Renderer::DrawPomodoroRing(float cx, float cy, float radius, float progress, bool isBreak, float alpha) {
    D2D1_COLOR_F trackCol = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f * alpha);
    D2D1_COLOR_F ringCol = isBreak ? D2D1::ColorF(0.25f, 0.88f, 0.55f, alpha)
                                   : D2D1::ColorF(1.0f, 0.42f, 0.35f, alpha);
    DrawProgressArcRing(cx, cy, radius, 2.0f, progress, trackCol, ringCol);
}

void Renderer::DrawCompactClock(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    SYSTEMTIME lt{};
    GetLocalTime(&lt);

    static constexpr const wchar_t* kDays[] = {
        L"DOM", L"LUN", L"MAR", L"MI\u00C9", L"JUE", L"VIE", L"S\u00C1B"
    };
    static constexpr const wchar_t* kMonths[] = {
        L"ENE", L"FEB", L"MAR", L"ABR", L"MAY", L"JUN",
        L"JUL", L"AGO", L"SEP", L"OCT", L"NOV", L"DIC"
    };

    wchar_t timeStr[8]{};
    swprintf_s(timeStr, L"%02u:%02u", lt.wHour, lt.wMinute);

    wchar_t dateStr[16]{};
    const wchar_t* dayName = (lt.wDayOfWeek < 7) ? kDays[lt.wDayOfWeek] : L"---";
    const wchar_t* monthName = (lt.wMonth >= 1 && lt.wMonth <= 12) ? kMonths[lt.wMonth - 1] : L"---";
    swprintf_s(dateStr, L"%s %u %s", dayName, lt.wDay, monthName);

    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    float rectH = rect.bottom - rect.top;

    ComPtr<IDWriteTextLayout> timeLayout;
    float timeW = 40.0f;
    if (m_dwrite && m_fontClockTime) {
        if (SUCCEEDED(m_dwrite->CreateTextLayout(timeStr, 5, m_fontClockTime.Get(), 100.0f, rectH, &timeLayout))) {
            if (m_tabularTypography) {
                timeLayout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, 5 });
            }
            if (m_clockAccentBrush) {
                m_clockAccentBrush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha));
                timeLayout->SetDrawingEffect(m_clockAccentBrush.Get(), DWRITE_TEXT_RANGE{ 2, 1 });
            }
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(timeLayout->GetMetrics(&tm))) {
                timeW = tm.widthIncludingTrailingWhitespace;
            }
        }
    }

    ComPtr<IDWriteTextLayout> dateLayout;
    float dateW = 54.0f;
    UINT32 dateLen = static_cast<UINT32>(wcslen(dateStr));
    if (m_dwrite && m_fontClockDate) {
        if (SUCCEEDED(m_dwrite->CreateTextLayout(dateStr, dateLen, m_fontClockDate.Get(), 120.0f, rectH, &dateLayout))) {
            DWRITE_TEXT_METRICS dm{};
            if (SUCCEEDED(dateLayout->GetMetrics(&dm))) {
                dateW = dm.widthIncludingTrailingWhitespace;
            }
        }
    }

    const float badgeSize = 18.0f;
    const float gap1 = 7.0f;
    const float gap2 = 8.0f;
    const float dotsW = 2.4f;
    const float gap3 = 8.0f;
    const float battGap = 8.0f;
    const float battW = 22.3f;
    const float pctGap = 4.0f;

    ComPtr<IDWriteTextLayout> pctLayout;
    float pctW = 0.0f;
    if (st.sys.hasBattery && m_dwrite && m_fontClockDate) {
        wchar_t pctStr[8]{};
        swprintf_s(pctStr, L"%d%%", st.sys.batteryPercent);
        UINT32 pctLen = static_cast<UINT32>(wcslen(pctStr));
        if (SUCCEEDED(m_dwrite->CreateTextLayout(pctStr, pctLen, m_fontClockDate.Get(), 48.0f, rectH, &pctLayout))) {
            if (m_tabularTypography) {
                pctLayout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, pctLen });
            }
            DWRITE_TEXT_METRICS pm{};
            if (SUCCEEDED(pctLayout->GetMetrics(&pm))) {
                pctW = pm.widthIncludingTrailingWhitespace;
            }
        }
    }

    float totalW = badgeSize + gap1 + timeW + gap2 + dotsW + gap3 + dateW;
    if (st.sys.hasBattery) {
        totalW += battGap + battW + pctGap + pctW;
    }

    float startX = (rect.left + rect.right - totalW) * 0.5f + st.pixelShiftX;
    float x = startX;

    // 1. Badge de reloj analógico vivo (18x18 DIPs)
    float badgeCx = x + badgeSize * 0.5f;
    D2D1_ELLIPSE badgeEllipse = D2D1::Ellipse(D2D1::Point2F(badgeCx, cy), 9.0f, 9.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.07f * alpha));
    m_dc->FillEllipse(badgeEllipse, m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f * alpha));
    m_dc->DrawEllipse(badgeEllipse, m_brush.Get(), 1.0f);

    constexpr float kPi = 3.14159265f;
    float minAngle = ((static_cast<float>(lt.wMinute) + static_cast<float>(lt.wSecond) / 60.0f) / 60.0f) * 2.0f * kPi - kPi * 0.5f;
    float hourAngle = ((static_cast<float>(lt.wHour % 12) + static_cast<float>(lt.wMinute) / 60.0f) / 12.0f) * 2.0f * kPi - kPi * 0.5f;

    m_brush->SetColor(D2D1::ColorF(0.973f, 0.980f, 0.988f, 0.92f * alpha));
    m_dc->DrawLine(
        D2D1::Point2F(badgeCx, cy),
        D2D1::Point2F(badgeCx + std::cos(hourAngle) * 4.2f, cy + std::sin(hourAngle) * 4.2f),
        m_brush.Get(), 1.4f);
    m_brush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.95f * alpha));
    m_dc->DrawLine(
        D2D1::Point2F(badgeCx, cy),
        D2D1::Point2F(badgeCx + std::cos(minAngle) * 6.2f, cy + std::sin(minAngle) * 6.2f),
        m_brush.Get(), 1.15f);
    m_brush->SetColor(D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(badgeCx, cy), 1.0f, 1.0f), m_brush.Get());

    x += badgeSize + gap1;

    // 2. Hora digital tabular con ':' luminoso (#38BDF8)
    if (timeLayout) {
        m_brush->SetColor(D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha));
        m_dc->DrawTextLayout(D2D1::Point2F(x, rect.top + st.pixelShiftY), timeLayout.Get(), m_brush.Get());
    }
    x += timeW + gap2;

    // 3. Separador de 3 puntos verticales
    float dotsCx = x + dotsW * 0.5f;
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f * alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotsCx, cy - 4.0f), 1.1f, 1.1f), m_brush.Get());
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotsCx, cy),        1.1f, 1.1f), m_brush.Get());
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotsCx, cy + 4.0f), 1.1f, 1.1f), m_brush.Get());
    x += dotsW + gap3;

    // 4. Fecha corta en español (#94A3B8)
    if (dateLayout) {
        m_brush->SetColor(D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha));
        m_dc->DrawTextLayout(D2D1::Point2F(x, rect.top + st.pixelShiftY), dateLayout.Get(), m_brush.Get());
    }
    x += dateW;

    // 5. Indicador de batería a la derecha (solo si hasBattery)
    if (st.sys.hasBattery) {
        x += battGap;
        D2D1_COLOR_F battCol = st.sys.isCharging
            ? D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f)
            : (st.sys.batteryPercent <= 20
                ? D2D1::ColorF(0.961f, 0.620f, 0.043f, 1.0f)
                : D2D1::ColorF(0.796f, 0.835f, 0.882f, 1.0f));
        DrawBatteryIcon(x, cy, st.sys.batteryPercent, st.sys.isCharging, battCol, alpha);
        x += battW + pctGap;
        if (pctLayout) {
            D2D1_COLOR_F txtCol = st.sys.isCharging
                ? D2D1::ColorF(0.204f, 0.827f, 0.600f, alpha)
                : D2D1::ColorF(0.796f, 0.835f, 0.882f, alpha);
            m_brush->SetColor(txtCol);
            m_dc->DrawTextLayout(D2D1::Point2F(x, rect.top + st.pixelShiftY), pctLayout.Get(), m_brush.Get());
        }
    }
}

void Renderer::DrawEventHudIcon(EventHudKind kind, float cx, float cy, const D2D1_COLOR_F& col, float alpha) {
    if (!m_dc || !m_brush) return;
    D2D1_COLOR_F c = D2D1::ColorF(col.r, col.g, col.b, alpha);
    m_brush->SetColor(c);

    switch (kind) {
    case EventHudKind::PowerCharging:
    case EventHudKind::PowerOptimal80:
    case EventHudKind::PowerFull100:
        DrawLightningIcon(cx, cy, 0.95f, c);
        break;
    case EventHudKind::PowerUnplugged:
    case EventHudKind::PowerLowBattery:
        DrawBatteryIcon(cx - 10.5f, cy, (kind == EventHudKind::PowerLowBattery) ? 15 : 70, false, col, alpha);
        break;
    case EventHudKind::BluetoothConnected:
    case EventHudKind::BluetoothDisconnected:
    case EventHudKind::WiredAudioConnected:
    case EventHudKind::WiredAudioDisconnected: {
        // Arco de auriculares + copas
        if (m_d2dFactory) {
            ComPtr<ID2D1PathGeometry> arc;
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&arc)) && SUCCEEDED(arc->Open(&sink))) {
                sink->BeginFigure(D2D1::Point2F(cx - 5.5f, cy + 1.5f), D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx + 5.5f, cy + 1.5f), D2D1::SizeF(5.5f, 6.2f),
                                              0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                m_dc->DrawGeometry(arc.Get(), m_brush.Get(), 1.6f);
            }
        }
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - 7.5f, cy - 0.5f, cx - 4.2f, cy + 5.0f), 1.4f, 1.4f), m_brush.Get());
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + 4.2f, cy - 0.5f, cx + 7.5f, cy + 5.0f), 1.4f, 1.4f), m_brush.Get());
        if (kind == EventHudKind::BluetoothConnected || kind == EventHudKind::BluetoothDisconnected) {
            // Micro-distintivo Bluetooth (runa B estilizada)
            m_brush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha));
            m_dc->DrawLine(D2D1::Point2F(cx, cy - 2.0f), D2D1::Point2F(cx, cy + 4.5f), m_brush.Get(), 1.1f);
            m_dc->DrawLine(D2D1::Point2F(cx, cy - 2.0f), D2D1::Point2F(cx + 2.2f, cy - 0.4f), m_brush.Get(), 1.0f);
            m_dc->DrawLine(D2D1::Point2F(cx + 2.2f, cy - 0.4f), D2D1::Point2F(cx - 1.5f, cy + 2.0f), m_brush.Get(), 1.0f);
            m_dc->DrawLine(D2D1::Point2F(cx, cy + 4.5f), D2D1::Point2F(cx + 2.2f, cy + 2.9f), m_brush.Get(), 1.0f);
            m_dc->DrawLine(D2D1::Point2F(cx + 2.2f, cy + 2.9f), D2D1::Point2F(cx - 1.5f, cy + 0.5f), m_brush.Get(), 1.0f);
        } else {
            // Distintivo conector 3.5 mm / cable
            m_dc->DrawLine(D2D1::Point2F(cx, cy + 4.0f), D2D1::Point2F(cx, cy + 7.2f), m_brush.Get(), 1.2f);
        }
        break;
    }
    case EventHudKind::UsbConnected:
    case EventHudKind::UsbRemoved: {
        // Ícono vectorial USB
        m_dc->DrawLine(D2D1::Point2F(cx - 6.0f, cy), D2D1::Point2F(cx + 5.0f, cy), m_brush.Get(), 1.5f);
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 6.0f, cy), 1.8f, 1.8f), m_brush.Get());
        m_dc->DrawLine(D2D1::Point2F(cx - 2.5f, cy), D2D1::Point2F(cx + 0.5f, cy - 3.6f), m_brush.Get(), 1.2f);
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 1.4f, cy - 3.8f), 1.3f, 1.3f), m_brush.Get());
        m_dc->DrawLine(D2D1::Point2F(cx - 1.0f, cy), D2D1::Point2F(cx + 1.8f, cy + 3.6f), m_brush.Get(), 1.2f);
        m_dc->FillRectangle(D2D1::RectF(cx + 1.2f, cy + 2.4f, cx + 3.6f, cy + 4.8f), m_brush.Get());
        // Punta flecha derecha
        m_dc->DrawLine(D2D1::Point2F(cx + 3.5f, cy - 1.8f), D2D1::Point2F(cx + 6.2f, cy), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx + 3.5f, cy + 1.8f), D2D1::Point2F(cx + 6.2f, cy), m_brush.Get(), 1.3f);
        break;
    }
    case EventHudKind::CapsLockOn:
    case EventHudKind::CapsLockOff: {
        // Tecla CapsLock vectorial
        D2D1_RECT_F keyR = D2D1::RectF(cx - 6.5f, cy - 6.0f, cx + 6.5f, cy + 6.0f);
        m_dc->DrawRoundedRectangle(D2D1::RoundedRect(keyR, 2.6f, 2.6f), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx, cy - 3.2f), D2D1::Point2F(cx - 2.8f, cy + 0.2f), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx, cy - 3.2f), D2D1::Point2F(cx + 2.8f, cy + 0.2f), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx, cy - 2.8f), D2D1::Point2F(cx, cy + 2.6f), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx - 2.6f, cy + 3.8f), D2D1::Point2F(cx + 2.6f, cy + 3.8f), m_brush.Get(), 1.3f);
        break;
    }
    case EventHudKind::MicMuted:
    case EventHudKind::MicActive: {
        // Cápsula de micrófono + base
        D2D1_RECT_F micR = D2D1::RectF(cx - 2.5f, cy - 6.2f, cx + 2.5f, cy + 1.2f);
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(micR, 2.5f, 2.5f), m_brush.Get());
        m_dc->DrawLine(D2D1::Point2F(cx, cy + 2.8f), D2D1::Point2F(cx, cy + 6.2f), m_brush.Get(), 1.3f);
        m_dc->DrawLine(D2D1::Point2F(cx - 3.2f, cy + 6.2f), D2D1::Point2F(cx + 3.2f, cy + 6.2f), m_brush.Get(), 1.3f);
        if (kind == EventHudKind::MicMuted) {
            m_dc->DrawLine(D2D1::Point2F(cx - 5.5f, cy - 5.5f), D2D1::Point2F(cx + 5.5f, cy + 5.5f), m_brush.Get(), 1.6f);
        }
        break;
    }
    default:
        break;
    }
}

void Renderer::DrawEventHudCompact(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    if (!m_dc || !m_brush || !st.eventHud.active || alpha <= 0.02f) return;
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    const auto& ev = st.eventHud;
    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    float pulse = 0.5f + 0.5f * std::sin(ev.elapsedSec * 6.0f);

    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float iconCx = rect.left + 23.0f + st.pixelShiftX;
    float haloR = 11.0f + 1.5f * pulse;
    m_brush->SetColor(D2D1::ColorF(ev.accentColor.r, ev.accentColor.g, ev.accentColor.b, 0.18f * alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCx, cy), haloR, haloR), m_brush.Get());
    DrawEventHudIcon(ev.kind, iconCx, cy, ev.accentColor, alpha);

    // Ala derecha según tipo de evento
    float rightReserve = 14.0f;
    bool hasRightBattIcon = (ev.kind == EventHudKind::PowerCharging || ev.kind == EventHudKind::PowerUnplugged ||
                             ev.kind == EventHudKind::PowerOptimal80 || ev.kind == EventHudKind::PowerFull100 ||
                             ev.kind == EventHudKind::PowerLowBattery) && ev.batteryPercent >= 0;
    bool hasBtRing = (ev.kind == EventHudKind::BluetoothConnected && ev.batteryPercent >= 0);

    if (hasBtRing) {
        rightReserve = 42.0f;
        float ringCx = rect.right - 22.0f + st.pixelShiftX;
        float ratio = std::clamp(static_cast<float>(ev.batteryPercent) / 100.0f, 0.02f, 1.0f);
        DrawProgressArcRing(ringCx, cy, 11.5f, 2.2f, ratio,
                            D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha),
                            D2D1::ColorF(ev.secondaryColor.r, ev.secondaryColor.g, ev.secondaryColor.b, alpha));
        wchar_t bStr[8]{};
        swprintf_s(bStr, L"%d", ev.batteryPercent);
        D2D1_RECT_F bR = D2D1::RectF(ringCx - 12.0f, cy - 8.0f, ringCx + 12.0f, cy + 8.0f);
        m_brush->SetColor(D2D1::ColorF(0.95f, 0.98f, 1.0f, alpha));
        if (m_fontClockDate) {
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            m_dc->DrawTextW(bStr, static_cast<UINT32>(wcslen(bStr)), m_fontClockDate.Get(), bR, m_brush.Get());
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    } else if (hasRightBattIcon) {
        rightReserve = 44.0f;
        bool chg = (ev.kind == EventHudKind::PowerCharging || ev.kind == EventHudKind::PowerOptimal80 ||
                    ev.kind == EventHudKind::PowerFull100);
        DrawBatteryIcon(rect.right - 36.0f + st.pixelShiftX, cy, ev.batteryPercent, chg, ev.secondaryColor, alpha);
    } else if (!ev.subtitle.empty()) {
        rightReserve = 86.0f;
        D2D1_RECT_F subPill = D2D1::RectF(rect.right - 82.0f + st.pixelShiftX, cy - 10.0f,
                                          rect.right - 10.0f + st.pixelShiftX, cy + 10.0f);
        D2D1_COLOR_F pillCol = (ev.kind == EventHudKind::BluetoothConnected || ev.kind == EventHudKind::WiredAudioConnected)
            ? ev.secondaryColor : ev.accentColor;
        m_brush->SetColor(D2D1::ColorF(pillCol.r, pillCol.g, pillCol.b, 0.16f * alpha));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(subPill, 10.0f, 10.0f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(pillCol.r, pillCol.g, pillCol.b, alpha));
        if (m_fontClockDate) {
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            m_dc->DrawTextW(ev.subtitle.c_str(), static_cast<UINT32>(ev.subtitle.size()), m_fontClockDate.Get(), subPill, m_brush.Get());
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    }

    D2D1_RECT_F titleR = D2D1::RectF(iconCx + 16.0f, rect.top, std::max(iconCx + 20.0f, rect.right - rightReserve), rect.bottom);
    m_brush->SetColor(D2D1::ColorF(0.96f, 0.98f, 0.99f, alpha));
    if (m_fontSmall) {
        m_dc->DrawTextW(ev.title.c_str(), static_cast<UINT32>(ev.title.size()), m_fontSmall.Get(), titleR, m_brush.Get());
    }

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawEventHudWingBadge(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    if (!m_dc || !m_brush || !st.eventHud.active || alpha <= 0.02f) return;
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    const auto& ev = st.eventHud;
    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    D2D1_RECT_F pill = D2D1::RectF(rect.right - 84.0f + st.pixelShiftX, cy - 10.5f,
                                    rect.right - 10.0f + st.pixelShiftX, cy + 10.5f);

    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    m_brush->SetColor(D2D1::ColorF(ev.accentColor.r, ev.accentColor.g, ev.accentColor.b, 0.16f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 10.5f, 10.5f), m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(ev.accentColor.r, ev.accentColor.g, ev.accentColor.b, 0.55f * alpha));
    m_dc->DrawRoundedRectangle(D2D1::RoundedRect(pill, 10.5f, 10.5f), m_brush.Get(), 1.0f);

    DrawEventHudIcon(ev.kind, pill.left + 13.0f, cy, ev.accentColor, alpha);

    std::wstring shortTxt;
    if (ev.batteryPercent >= 0) {
        shortTxt = std::to_wstring(ev.batteryPercent) + L"%";
    } else if (ev.kind == EventHudKind::UsbConnected || ev.kind == EventHudKind::UsbRemoved) {
        shortTxt = ev.subtitle.empty() ? L"USB" : ev.subtitle;
    } else if (ev.kind == EventHudKind::CapsLockOn || ev.kind == EventHudKind::CapsLockOff) {
        shortTxt = (ev.kind == EventHudKind::CapsLockOn) ? L"MAY\u00DAS" : L"min\u00FAs";
    } else if (ev.kind == EventHudKind::MicMuted || ev.kind == EventHudKind::MicActive) {
        shortTxt = (ev.kind == EventHudKind::MicMuted) ? L"Mute" : L"Mic";
    } else {
        shortTxt = ev.subtitle.empty() ? L"Audio" : ev.subtitle;
    }

    D2D1_RECT_F txtR = D2D1::RectF(pill.left + 24.0f, pill.top, pill.right - 4.0f, pill.bottom);
    m_brush->SetColor(D2D1::ColorF(0.95f, 0.98f, 1.0f, alpha));
    if (m_fontClockDate) {
        m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_dc->DrawTextW(shortTxt.c_str(), static_cast<UINT32>(shortTxt.size()), m_fontClockDate.Get(), txtR, m_brush.Get());
        m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawCompactContent(const RenderState& st, const D2D1_RECT_F& rect) {
    float alpha = (1.0f - std::clamp(st.expandProgress * 2.0f, 0.0f, 1.0f)) * st.opacity;
    if (alpha <= 0.02f) return;

    float cy = (rect.top + rect.bottom) * 0.5f + st.pixelShiftY;
    float padX = 12.0f;

    if (st.media.isPlaying) {
        // Ala izquierda: mini-carátula redondeada
        D2D1_RECT_F artR = D2D1::RectF(rect.left + padX + st.pixelShiftX, cy - 10.0f,
                                       rect.left + padX + 20.0f + st.pixelShiftX, cy + 10.0f);
        if (m_albumBitmap) {
            m_dc->PushAxisAlignedClip(artR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            m_dc->DrawBitmap(m_albumBitmap.Get(), artR, alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            m_dc->PopAxisAlignedClip();
        } else {
            m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, 0.8f * alpha));
            m_dc->FillRoundedRectangle(D2D1::RoundedRect(artR, 5.0f, 5.0f), m_brush.Get());
        }

        float powerWingReserve = (st.powerMode != PowerHudMode::None) ? (76.0f * st.powerHudAlpha) : 0.0f;
        float eventWingReserve = (st.eventHud.active && st.eventHudAlpha > 0.02f) ? (82.0f * st.eventHudAlpha) : 0.0f;
        float wingReserve = std::max(powerWingReserve, eventWingReserve);

        // Centro: título con deslizamiento vertical al cambiar de canción o marquee con Edge-Fade
        float rightReserved = (st.pomodoro.IsActiveOrStarted() ? 68.0f : 48.0f) + wingReserve;
        D2D1_RECT_F textClip = D2D1::RectF(artR.right + 8.0f, rect.top + 2.0f,
                                           std::max(artR.right + 12.0f, rect.right - rightReserved), rect.bottom - 2.0f);
        if (m_fontSmall) {
            if (st.trackTransition < 0.99f) {
                m_dc->PushAxisAlignedClip(textClip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                float t = std::clamp(st.trackTransition, 0.0f, 1.0f);
                float u = 1.0f - std::pow(1.0f - t, 3.0f);
                if (!st.prevTitle.empty()) {
                    D2D1_RECT_F outR = textClip;
                    outR.top -= 10.0f * u;
                    outR.bottom -= 10.0f * u;
                    outR.right += 200.0f;
                    m_brush->SetColor(D2D1::ColorF(0.95f, 0.95f, 0.97f, (1.0f - u) * alpha));
                    m_dc->DrawTextW(st.prevTitle.c_str(), static_cast<UINT32>(st.prevTitle.size()), m_fontSmall.Get(), outR, m_brush.Get());
                }
                D2D1_RECT_F inR = textClip;
                inR.top += 10.0f * (1.0f - u);
                inR.bottom += 10.0f * (1.0f - u);
                inR.right += 200.0f;
                m_brush->SetColor(D2D1::ColorF(0.95f, 0.95f, 0.97f, u * alpha));
                m_dc->DrawTextW(st.media.title.c_str(), static_cast<UINT32>(st.media.title.size()), m_fontSmall.Get(), inR, m_brush.Get());
                m_dc->PopAxisAlignedClip();
            } else {
                D2D1_RECT_F textR = textClip;
                textR.left -= st.marqueeOffset;
                textR.right += 400.0f;
                bool isLong = st.media.title.size() > 16;
                DrawTextWithEdgeFade(textClip, st.marqueeOffset > 1.0f, isLong,
                                     st.media.title, m_fontSmall.Get(), textR,
                                     D2D1::ColorF(0.95f, 0.95f, 0.97f, alpha));
            }
        }

        // Ala derecha: espectro de audio + anillo Pomodoro + badge de evento/energía si está activo
        float specX = rect.right - ((st.pomodoro.IsActiveOrStarted() ? 60.0f : 42.0f) + wingReserve) + st.pixelShiftX;
        DrawSpectrumBars(st.bars, specX, cy, 14.0f, alpha);
        if (st.pomodoro.IsActiveOrStarted()) {
            DrawPomodoroRing(rect.right - (16.0f + wingReserve) + st.pixelShiftX, cy, 6.5f,
                             st.pomodoro.GetProgress(), st.pomodoro.isBreak, alpha);
        }
        if (st.eventHud.active && st.eventHudAlpha > 0.05f) {
            DrawEventHudWingBadge(st, rect, alpha * st.eventHudAlpha);
        } else if (st.powerMode != PowerHudMode::None && st.powerHudAlpha > 0.05f) {
            DrawPowerWingBadge(st, rect, alpha * st.powerHudAlpha);
        }
    } else {
        // Modo reposo minimalista con crossfade hacia EventHudState / PowerHud
        float evBlend = st.eventHud.active ? std::clamp(st.eventHudAlpha, 0.0f, 1.0f) : 0.0f;
        float pwBlend = (st.powerMode != PowerHudMode::None) ? std::clamp(st.powerHudAlpha, 0.0f, 1.0f) : 0.0f;
        float hudBlend = std::max(evBlend, pwBlend);
        float clockAlpha = alpha * (1.0f - std::clamp(hudBlend * 1.4f, 0.0f, 1.0f));
        float evAlpha = alpha * std::clamp((evBlend - 0.12f) / 0.88f, 0.0f, 1.0f);
        float powerAlpha = alpha * std::clamp((pwBlend - 0.12f) / 0.88f, 0.0f, 1.0f);

        if (clockAlpha > 0.02f) {
            if (!st.pomodoro.IsActiveOrStarted()) {
                DrawCompactClock(st, rect, clockAlpha);
            } else {
                std::time_t now = std::time(nullptr);
                std::tm localTm{};
                localtime_s(&localTm, &now);
                wchar_t timeBuf[16]{};
                wcsftime(timeBuf, 16, L"%H:%M", &localTm);

                std::wstring text = timeBuf + std::wstring(L"  \u2022  ") + st.pomodoro.FormatTime();
                D2D1_RECT_F tr = rect;
                tr.left += st.pixelShiftX; tr.right += st.pixelShiftX;
                tr.top += st.pixelShiftY;  tr.bottom += st.pixelShiftY;
                DrawTabularText(text, m_fontSmall.Get(), tr, DWRITE_TEXT_ALIGNMENT_CENTER,
                                D2D1::ColorF(0.88f, 0.88f, 0.92f, 0.85f * clockAlpha));
            }
        }

        if (evAlpha > 0.02f && st.eventHud.active) {
            DrawEventHudCompact(st, rect, evAlpha);
        } else if (powerAlpha > 0.02f) {
            DrawPowerHudCompact(st, rect, powerAlpha);
        }
    }
}

void Renderer::DrawExpandedIdleContent(const RenderState& st, const D2D1_RECT_F& rect, float alpha) {
    if (!m_dc || !m_brush || !m_dwrite) return;
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    m_hits.prevBtn = {};
    m_hits.nextBtn = {};
    m_hits.progressBar = {};

    const float panelW = 420.0f;
    const float panelH = 132.0f;
    const float panelCx = (rect.left + rect.right) * 0.5f;
    const float left = (panelCx - panelW * 0.5f) + 14.0f;
    const float right = (panelCx + panelW * 0.5f) - 14.0f;
    const float top = rect.top + 12.0f;
    const float bottom = top + (panelH - 24.0f);

    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    SYSTEMTIME lt{};
    GetLocalTime(&lt);

    // =========================================================================
    // BLOQUE IZQUIERDO: Reloj protagonista (HH:MM:SS), fecha completa y saludo
    // =========================================================================
    wchar_t hmStr[8]{};
    wchar_t secStr[8]{};
    swprintf_s(hmStr, L"%02u:%02u", lt.wHour, lt.wMinute);
    swprintf_s(secStr, L":%02u", lt.wSecond);

    float hmW = 68.0f;
    ComPtr<IDWriteTextLayout> hmLayout;
    if (m_dwrite && m_fontHeroTime &&
        SUCCEEDED(m_dwrite->CreateTextLayout(hmStr, 5, m_fontHeroTime.Get(), 110.0f, 36.0f, &hmLayout))) {
        if (m_tabularTypography) {
            hmLayout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, 5 });
        }
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(hmLayout->GetMetrics(&tm))) {
            hmW = tm.widthIncludingTrailingWhitespace;
        }
        m_brush->SetColor(D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha));
        m_dc->DrawTextLayout(D2D1::Point2F(left, top), hmLayout.Get(), m_brush.Get());
    }

    ComPtr<IDWriteTextLayout> secLayout;
    if (m_dwrite && m_fontHeroSec &&
        SUCCEEDED(m_dwrite->CreateTextLayout(secStr, 3, m_fontHeroSec.Get(), 40.0f, 24.0f, &secLayout))) {
        if (m_tabularTypography) {
            secLayout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, 3 });
        }
        m_brush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha));
        m_dc->DrawTextLayout(D2D1::Point2F(left + hmW + 2.0f, top + 10.0f), secLayout.Get(), m_brush.Get());
    }

    static constexpr const wchar_t* kDaysFull[] = {
        L"Domingo", L"Lunes", L"Martes", L"Mi\u00E9rcoles", L"Jueves", L"Viernes", L"S\u00E1bado"
    };
    static constexpr const wchar_t* kMonthsFull[] = {
        L"enero", L"febrero", L"marzo", L"abril", L"mayo", L"junio",
        L"julio", L"agosto", L"septiembre", L"octubre", L"noviembre", L"diciembre"
    };
    const wchar_t* dFull = (lt.wDayOfWeek < 7) ? kDaysFull[lt.wDayOfWeek] : L"";
    const wchar_t* mFull = (lt.wMonth >= 1 && lt.wMonth <= 12) ? kMonthsFull[lt.wMonth - 1] : L"";
    wchar_t fullDateStr[48]{};
    swprintf_s(fullDateStr, L"%s, %u de %s", dFull, lt.wDay, mFull);

    D2D1_RECT_F fullDateR = D2D1::RectF(left, top + 34.0f, left + 136.0f, top + 51.0f);
    m_brush->SetColor(D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha));
    if (m_fontHeroDate) {
        m_dc->DrawTextW(fullDateStr, static_cast<UINT32>(wcslen(fullDateStr)), m_fontHeroDate.Get(), fullDateR, m_brush.Get());
    }

    // Píldora de saludo según la hora del día
    bool isMorning = (lt.wHour >= 5 && lt.wHour < 12);
    bool isAfternoon = (lt.wHour >= 12 && lt.wHour < 19);
    const wchar_t* greeting = isMorning ? L"Buenos d\u00EDas" : (isAfternoon ? L"Buenas tardes" : L"Buenas noches");
    D2D1_RECT_F greetR = D2D1::RectF(left, top + 62.0f, left + 124.0f, top + 86.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.06f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(greetR, 12.0f, 12.0f), m_brush.Get());

    float iconCx = greetR.left + 13.0f;
    float iconCy = (greetR.top + greetR.bottom) * 0.5f;
    if (isMorning || isAfternoon) {
        D2D1_COLOR_F sunCol = isMorning ? D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha)
                                        : D2D1::ColorF(0.984f, 0.573f, 0.235f, alpha);
        m_brush->SetColor(sunCol);
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCx, iconCy), 3.3f, 3.3f), m_brush.Get());
        for (int i = 0; i < 8; ++i) {
            float a = static_cast<float>(i) * 0.785398f;
            m_dc->DrawLine(
                D2D1::Point2F(iconCx + std::cos(a) * 4.7f, iconCy + std::sin(a) * 4.7f),
                D2D1::Point2F(iconCx + std::cos(a) * 6.2f, iconCy + std::sin(a) * 6.2f),
                m_brush.Get(), 1.0f);
        }
    } else {
        m_brush->SetColor(D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha));
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCx, iconCy), 4.6f, 4.6f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(0.08f, 0.09f, 0.11f, alpha));
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(iconCx + 2.2f, iconCy - 1.4f), 3.6f, 3.6f), m_brush.Get());
    }

    D2D1_RECT_F greetTxtR = D2D1::RectF(greetR.left + 23.0f, greetR.top, greetR.right - 6.0f, greetR.bottom);
    m_brush->SetColor(D2D1::ColorF(0.886f, 0.910f, 0.941f, alpha));
    if (m_fontSmall) {
        m_dc->DrawTextW(greeting, static_cast<UINT32>(wcslen(greeting)), m_fontSmall.Get(), greetTxtR, m_brush.Get());
    }

    // =========================================================================
    // TARJETA CENTRAL ADAPTATIVA: Energía y Red (sin CPU ni RAM)
    // =========================================================================
    D2D1_RECT_F cardR = D2D1::RectF(left + 140.0f, top + 2.0f, left + 280.0f, bottom - 2.0f);
    D2D1_ROUNDED_RECT cardRR = D2D1::RoundedRect(cardR, 12.0f, 12.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.05f * alpha));
    m_dc->FillRoundedRectangle(cardRR, m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f * alpha));
    m_dc->DrawRoundedRectangle(cardRR, m_brush.Get(), 1.0f);

    float cardCy = (cardR.top + cardR.bottom) * 0.5f;
    if (st.sys.hasBattery) {
        // Anillo circular de batería (38x38 DIPs)
        float ringCx = cardR.left + 27.0f;
        float ringR = 16.5f;
        float battRatio = std::clamp(static_cast<float>(st.sys.batteryPercent) / 100.0f, 0.02f, 1.0f);
        D2D1_COLOR_F ringCol = (st.sys.isCharging || st.sys.batteryPercent > 20)
            ? D2D1::ColorF(0.204f, 0.827f, 0.600f, alpha)
            : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha);
        DrawProgressArcRing(ringCx, cardCy, ringR, 3.0f, battRatio,
                            D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f * alpha), ringCol);

        wchar_t battPctStr[8]{};
        swprintf_s(battPctStr, L"%d%%", st.sys.batteryPercent);
        D2D1_RECT_F pctR = D2D1::RectF(ringCx - 16.0f, cardCy - (st.sys.isCharging ? 10.0f : 7.0f),
                                       ringCx + 16.0f, cardCy + (st.sys.isCharging ? 4.0f : 7.0f));
        m_brush->SetColor(D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha));
        if (m_fontClockDate) {
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            m_dc->DrawTextW(battPctStr, static_cast<UINT32>(wcslen(battPctStr)), m_fontClockDate.Get(), pctR, m_brush.Get());
            m_fontClockDate->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        if (st.sys.isCharging) {
            DrawLightningIcon(ringCx, cardCy + 7.5f, 0.55f, ringCol);
        }

        // Derecha de la tarjeta: estado de energía + tiempo restante + red
        float infoX = cardR.left + 52.0f;
        const wchar_t* pwrLabel = st.sys.isCharging ? L"Cargando" : L"En bater\u00EDa";
        m_brush->SetColor(D2D1::ColorF(0.945f, 0.961f, 0.976f, alpha));
        D2D1_RECT_F pwrR = D2D1::RectF(infoX, cardR.top + 14.0f, cardR.right - 8.0f, cardR.top + 32.0f);
        if (m_fontSmall) {
            m_dc->DrawTextW(pwrLabel, static_cast<UINT32>(wcslen(pwrLabel)), m_fontSmall.Get(), pwrR, m_brush.Get());
        }

        if (!st.sys.isCharging && st.sys.batteryLifeTimeSec > 0) {
            int minsTotal = st.sys.batteryLifeTimeSec / 60;
            int hrs = minsTotal / 60;
            int mins = minsTotal % 60;
            wchar_t remStr[24]{};
            if (hrs > 0) swprintf_s(remStr, L"%dh %dm rest.", hrs, mins);
            else swprintf_s(remStr, L"%dm rest.", mins);
            D2D1_RECT_F remR = D2D1::RectF(infoX, cardR.top + 32.0f, cardR.right - 8.0f, cardR.top + 48.0f);
            m_brush->SetColor(D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha));
            if (m_fontClockDate) {
                m_dc->DrawTextW(remStr, static_cast<UINT32>(wcslen(remStr)), m_fontClockDate.Get(), remR, m_brush.Get());
            }
        }

        // Red abajo a la derecha
        float netY = cardR.bottom - 24.0f;
        D2D1_COLOR_F netCol = st.sys.isConnected
            ? D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha)
            : D2D1::ColorF(0.580f, 0.639f, 0.722f, 0.75f * alpha);
        m_brush->SetColor(netCol);
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(infoX + 4.0f, netY + 2.0f), 2.2f, 2.2f), m_brush.Get());
        const wchar_t* netLabel = st.sys.isConnected ? L"Conectado" : L"Sin conexi\u00F3n";
        D2D1_RECT_F netR = D2D1::RectF(infoX + 11.0f, netY - 7.0f, cardR.right - 8.0f, netY + 11.0f);
        m_brush->SetColor(D2D1::ColorF(0.80f, 0.84f, 0.88f, alpha));
        if (m_fontClockDate) {
            m_dc->DrawTextW(netLabel, static_cast<UINT32>(wcslen(netLabel)), m_fontClockDate.Get(), netR, m_brush.Get());
        }
    } else {
        // PC de escritorio: Red arriba + Volumen maestro abajo (cero menciones a batería)
        float row1Y = cardR.top + 26.0f;
        D2D1_COLOR_F netCol = st.sys.isConnected
            ? D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha)
            : D2D1::ColorF(0.580f, 0.639f, 0.722f, 0.75f * alpha);
        m_brush->SetColor(netCol);
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cardR.left + 16.0f, row1Y), 3.0f, 3.0f), m_brush.Get());
        const wchar_t* netStr = st.sys.isConnected ? L"Conectado \u2022 Red" : L"Sin conexi\u00F3n";
        D2D1_RECT_F netR = D2D1::RectF(cardR.left + 25.0f, row1Y - 10.0f, cardR.right - 8.0f, row1Y + 10.0f);
        m_brush->SetColor(D2D1::ColorF(0.945f, 0.961f, 0.976f, alpha));
        if (m_fontSmall) {
            m_dc->DrawTextW(netStr, static_cast<UINT32>(wcslen(netStr)), m_fontSmall.Get(), netR, m_brush.Get());
        }

        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.06f * alpha));
        m_dc->DrawLine(D2D1::Point2F(cardR.left + 12.0f, cardCy), D2D1::Point2F(cardR.right - 12.0f, cardCy), m_brush.Get(), 1.0f);

        float row2Y = cardR.bottom - 26.0f;
        int volPct = static_cast<int>(std::round(std::clamp(st.volumeLevel, 0.0f, 1.0f) * 100.0f));
        wchar_t volStr[24]{};
        if (volPct <= 0) swprintf_s(volStr, L"Silenciado");
        else swprintf_s(volStr, L"Volumen %d%%", volPct);

        m_brush->SetColor(D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cardR.left + 13.0f, row2Y - 4.0f, cardR.left + 19.0f, row2Y + 4.0f), 1.5f, 1.5f), m_brush.Get());
        D2D1_RECT_F volR = D2D1::RectF(cardR.left + 25.0f, row2Y - 10.0f, cardR.right - 8.0f, row2Y + 10.0f);
        m_brush->SetColor(D2D1::ColorF(0.80f, 0.84f, 0.88f, alpha));
        if (m_fontSmall) {
            m_dc->DrawTextW(volStr, static_cast<UINT32>(wcslen(volStr)), m_fontSmall.Get(), volR, m_brush.Get());
        }
    }

    // =========================================================================
    // BLOQUE DERECHO: Pomodoro ampliado (34x34) + botones + píldora Reanudar
    // =========================================================================
    float blockLeft = left + 286.0f;
    float blockCx = (blockLeft + right) * 0.5f;
    float pomoCy = top + 20.0f;
    D2D1_COLOR_F pomoTrack = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha);
    D2D1_COLOR_F pomoCol = st.pomodoro.isBreak
        ? D2D1::ColorF(0.204f, 0.827f, 0.600f, alpha)
        : D2D1::ColorF(1.0f, 0.42f, 0.35f, alpha);
    DrawProgressArcRing(blockCx, pomoCy, 15.5f, 2.8f, st.pomodoro.GetProgress(), pomoTrack, pomoCol);

    std::wstring pomoTxt = st.pomodoro.FormatTime();
    if (m_dwrite && m_fontClockDate) {
        ComPtr<IDWriteTextLayout> pLayout;
        UINT32 pLen = static_cast<UINT32>(pomoTxt.size());
        if (SUCCEEDED(m_dwrite->CreateTextLayout(pomoTxt.c_str(), pLen, m_fontClockDate.Get(), 40.0f, 20.0f, &pLayout))) {
            if (m_tabularTypography) {
                pLayout->SetTypography(m_tabularTypography.Get(), DWRITE_TEXT_RANGE{ 0, pLen });
            }
            pLayout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            pLayout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            m_brush->SetColor(D2D1::ColorF(0.95f, 0.96f, 0.98f, alpha));
            m_dc->DrawTextLayout(D2D1::Point2F(blockCx - 20.0f, pomoCy - 10.0f), pLayout.Get(), m_brush.Get());
        }
    }

    // Dos botones circulares clicables debajo del Pomodoro: Iniciar/Pausar y Reiniciar
    auto ptIn = [&](const D2D1_RECT_F& r) {
        return st.cursorInside &&
               st.cursorDip.x >= r.left && st.cursorDip.x <= r.right &&
               st.cursorDip.y >= r.top  && st.cursorDip.y <= r.bottom;
    };

    float btnCy = top + 53.0f;
    m_hits.pomoToggleBtn = D2D1::RectF(blockCx - 28.0f, btnCy - 12.0f, blockCx - 4.0f, btnCy + 12.0f);
    m_hits.pomoResetBtn  = D2D1::RectF(blockCx + 4.0f,  btnCy - 12.0f, blockCx + 28.0f, btnCy + 12.0f);

    bool hovPomoT = ptIn(m_hits.pomoToggleBtn);
    bool hovPomoR = ptIn(m_hits.pomoResetBtn);

    if (hovPomoT && st.isMouseDown) {
        m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, D2D1::Point2F(blockCx - 16.0f, btnCy)));
    }
    m_brush->SetColor(st.pomodoro.running
        ? D2D1::ColorF(pomoCol.r, pomoCol.g, pomoCol.b, (hovPomoT ? 0.40f : 0.28f) * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovPomoT ? 0.20f : 0.10f) * alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(blockCx - 16.0f, btnCy), 12.0f, 12.0f), m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(0.95f, 0.96f, 0.98f, alpha));
    if (m_fontIcon) m_dc->DrawTextW(st.pomodoro.running ? L"\uE769" : L"\uE768", 1, m_fontIcon.Get(), m_hits.pomoToggleBtn, m_brush.Get());
    if (hovPomoT && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());

    if (hovPomoR && st.isMouseDown) {
        m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, D2D1::Point2F(blockCx + 16.0f, btnCy)));
    }
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovPomoR ? 0.20f : 0.10f) * alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(blockCx + 16.0f, btnCy), 12.0f, 12.0f), m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(0.95f, 0.96f, 0.98f, alpha));
    if (m_fontIcon) m_dc->DrawTextW(L"\uE72C", 1, m_fontIcon.Get(), m_hits.pomoResetBtn, m_brush.Get());
    if (hovPomoR && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());

    // Píldora interactiva "▶ Reanudar" (conectada a m_hits.playBtn -> PlayPause)
    m_hits.playBtn = D2D1::RectF(blockLeft + 2.0f, top + 74.0f, right, top + 98.0f);
    bool hovPlay = ptIn(m_hits.playBtn);
    if (hovPlay && st.isMouseDown) {
        D2D1_POINT_2F pc = D2D1::Point2F((m_hits.playBtn.left + m_hits.playBtn.right) * 0.5f,
                                         (m_hits.playBtn.top + m_hits.playBtn.bottom) * 0.5f);
        m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, pc));
    }
    D2D1_ROUNDED_RECT resumeRR = D2D1::RoundedRect(m_hits.playBtn, 12.0f, 12.0f);
    m_brush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, (hovPlay ? 0.26f : 0.16f) * alpha));
    m_dc->FillRoundedRectangle(resumeRR, m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(0.220f, 0.741f, 0.973f, (hovPlay ? 0.54f : 0.36f) * alpha));
    m_dc->DrawRoundedRectangle(resumeRR, m_brush.Get(), 1.0f);

    m_brush->SetColor(D2D1::ColorF(0.95f, 0.98f, 1.0f, alpha));
    if (m_fontSmall) {
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        const wchar_t* resumeTxt = L"\u25B6  Reanudar";
        m_dc->DrawTextW(resumeTxt, static_cast<UINT32>(wcslen(resumeTxt)), m_fontSmall.Get(), m_hits.playBtn, m_brush.Get());
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }
    if (hovPlay && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawExpandedContent(const RenderState& st, const D2D1_RECT_F& rect) {
    if (!m_dc || !m_brush) return;
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    float alpha = std::clamp((st.expandProgress - 0.35f) * 1.6f, 0.0f, 1.0f) * st.opacity;
    if (alpha <= 0.02f) return;

    if (!st.media.isPlaying) {
        DrawExpandedIdleContent(st, rect, alpha);
        return;
    }

    float pad = 16.0f;
    m_dc->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // 0. Ambient Album Glow pre-cacheado (costo GPU ~0%, recortado al interior de la isla)
    if (st.media.hasSession && m_ambientGlowBitmap && m_d2dFactory) {
        ComPtr<ID2D1Geometry> clipGeo;
        if (st.style == BarStyle::MacBookNotch) {
            float rBot = std::min(18.0f, (rect.bottom - rect.top) * 0.45f);
            ComPtr<ID2D1RoundedRectangleGeometry> rrGeo;
            D2D1_RECT_F notchBox = D2D1::RectF(rect.left, rect.top - rBot, rect.right, rect.bottom);
            if (SUCCEEDED(m_d2dFactory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(notchBox, rBot, rBot), &rrGeo))) {
                clipGeo = rrGeo;
            }
        } else {
            float radius = std::min(22.0f, (rect.bottom - rect.top) * 0.5f);
            ComPtr<ID2D1RoundedRectangleGeometry> rrGeo;
            if (SUCCEEDED(m_d2dFactory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(rect, radius, radius), &rrGeo))) {
                clipGeo = rrGeo;
            }
        }
        if (clipGeo) {
            m_dc->PushLayer(D2D1::LayerParameters(rect, clipGeo.Get()), nullptr);
            m_dc->DrawBitmap(m_ambientGlowBitmap.Get(), rect, 0.14f * alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            m_dc->PopLayer();
        }
    }

    // 1. Fila superior: Carátula grande (54x54 con escala Play/Pause y crossfade suave)
    D2D1_RECT_F artBase = D2D1::RectF(rect.left + pad, rect.top + 12.0f, rect.left + pad + 54.0f, rect.top + 66.0f);
    float artCx = (artBase.left + artBase.right) * 0.5f;
    float artCy = (artBase.top + artBase.bottom) * 0.5f;
    float halfArt = 27.0f * std::clamp(m_artScale, 0.85f, 1.05f);
    D2D1_RECT_F artR = D2D1::RectF(artCx - halfArt, artCy - halfArt, artCx + halfArt, artCy + halfArt);

    if (m_albumBitmap) {
        float artOp = alpha * std::clamp(m_artAlpha, 0.0f, 1.0f);
        ComPtr<ID2D1RoundedRectangleGeometry> artClipGeo;
        if (m_d2dFactory && SUCCEEDED(m_d2dFactory->CreateRoundedRectangleGeometry(
                D2D1::RoundedRect(artR, 8.0f, 8.0f), &artClipGeo)) && artClipGeo) {
            m_dc->PushLayer(D2D1::LayerParameters(artR, artClipGeo.Get()), nullptr);
            m_dc->DrawBitmap(m_albumBitmap.Get(), artR, artOp, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            m_dc->PopLayer();
        } else {
            m_dc->PushAxisAlignedClip(artR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            m_dc->DrawBitmap(m_albumBitmap.Get(), artR, artOp, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            m_dc->PopAxisAlignedClip();
        }
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f * artOp));
        m_dc->DrawRoundedRectangle(D2D1::RoundedRect(artR, 8.0f, 8.0f), m_brush.Get(), 1.0f);
    } else {
        m_brush->SetColor(D2D1::ColorF(0.14f, 0.14f, 0.18f, alpha));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(artR, 10.0f, 10.0f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, alpha));
        if (m_fontIcon) m_dc->DrawTextW(L"\uE8D6", 1, m_fontIcon.Get(), artR, m_brush.Get()); // Nota musical
    }

    // Micro-indicadores del sistema en la esquina superior derecha (Wi-Fi y Batería solo si existe)
    std::wstring sysText;
    if (st.sys.isConnected) sysText += st.sys.isWifi ? L"Wi-Fi" : L"LAN";
    else sysText += L"Sin red";
    if (st.sys.hasBattery) {
        sysText += L"  " + std::to_wstring(st.sys.batteryPercent) + L"%";
        if (st.sys.isCharging) sysText += L"+";
    }
    D2D1_RECT_F sysRect = D2D1::RectF(rect.right - 118.0f, rect.top + 14.0f, rect.right - pad, rect.top + 30.0f);
    D2D1_COLOR_F normalSysCol = D2D1::ColorF(0.70f, 0.72f, 0.78f, 0.85f * alpha);
    if (st.powerMode != PowerHudMode::None && st.powerHudAlpha > 0.02f) {
        D2D1_COLOR_F pCol = GetPowerColor(st.powerMode);
        m_brush->SetColor(LerpColor(normalSysCol, pCol, st.powerHudAlpha, (0.85f + 0.15f * st.powerHudAlpha) * alpha));
    } else {
        m_brush->SetColor(normalSysCol);
    }
    if (m_fontSmall) {
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        m_dc->DrawTextW(sysText.c_str(), static_cast<UINT32>(sysText.size()), m_fontSmall.Get(), sysRect, m_brush.Get());
        m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // Título y Artista con deslizamiento vertical suave al cambiar de pista y Edge-Fade
    std::wstring title = st.media.hasSession ? st.media.title : L"Sin reproducci\u00F3n activa";
    std::wstring artist = st.media.hasSession ? st.media.artist : L"AuraBar \u2022 Listo";
    D2D1_RECT_F titleR = D2D1::RectF(artBase.right + 12.0f, rect.top + 14.0f,
                                     std::max(artBase.right + 16.0f, sysRect.left - 8.0f), rect.top + 34.0f);
    D2D1_RECT_F artistR = D2D1::RectF(artBase.right + 12.0f, rect.top + 34.0f,
                                      std::max(artBase.right + 16.0f, rect.right - 68.0f), rect.top + 52.0f);

    float uTrack = (st.trackTransition < 0.99f)
        ? (1.0f - std::pow(1.0f - std::clamp(st.trackTransition, 0.0f, 1.0f), 3.0f))
        : 1.0f;

    if (m_fontTitle) {
        if (uTrack < 0.99f) {
            m_dc->PushAxisAlignedClip(titleR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            if (!st.prevTitle.empty()) {
                D2D1_RECT_F outR = titleR;
                outR.top -= 10.0f * uTrack; outR.bottom -= 10.0f * uTrack;
                m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, (1.0f - uTrack) * alpha));
                m_dc->DrawTextW(st.prevTitle.c_str(), static_cast<UINT32>(st.prevTitle.size()), m_fontTitle.Get(), outR, m_brush.Get());
            }
            D2D1_RECT_F inR = titleR;
            inR.top += 10.0f * (1.0f - uTrack); inR.bottom += 10.0f * (1.0f - uTrack);
            m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, uTrack * alpha));
            m_dc->DrawTextW(title.c_str(), static_cast<UINT32>(title.size()), m_fontTitle.Get(), inR, m_brush.Get());
            m_dc->PopAxisAlignedClip();
        } else {
            D2D1_RECT_F tDraw = titleR;
            tDraw.right += 240.0f;
            DrawTextWithEdgeFade(titleR, false, title.size() > 22, title, m_fontTitle.Get(),
                                 tDraw, D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
        }
    }

    if (m_fontSub) {
        if (uTrack < 0.99f) {
            m_dc->PushAxisAlignedClip(artistR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            if (!st.prevArtist.empty()) {
                D2D1_RECT_F outR = artistR;
                outR.top -= 10.0f * uTrack; outR.bottom -= 10.0f * uTrack;
                m_brush->SetColor(D2D1::ColorF(0.68f, 0.70f, 0.76f, (1.0f - uTrack) * alpha));
                m_dc->DrawTextW(st.prevArtist.c_str(), static_cast<UINT32>(st.prevArtist.size()), m_fontSub.Get(), outR, m_brush.Get());
            }
            D2D1_RECT_F inR = artistR;
            inR.top += 10.0f * (1.0f - uTrack); inR.bottom += 10.0f * (1.0f - uTrack);
            m_brush->SetColor(D2D1::ColorF(0.68f, 0.70f, 0.76f, uTrack * alpha));
            m_dc->DrawTextW(artist.c_str(), static_cast<UINT32>(artist.size()), m_fontSub.Get(), inR, m_brush.Get());
            m_dc->PopAxisAlignedClip();
        } else {
            D2D1_RECT_F aDraw = artistR;
            aDraw.right += 240.0f;
            DrawTextWithEdgeFade(artistR, false, artist.size() > 26, artist, m_fontSub.Get(),
                                 aDraw, D2D1::ColorF(0.68f, 0.70f, 0.76f, alpha));
        }
    }

    // Espectro junto al artista
    if (st.media.hasSession) {
        DrawSpectrumBars(st.bars, rect.right - 52.0f, rect.top + 46.0f, 16.0f, alpha);
    }

    auto ptIn = [&](const D2D1_RECT_F& r) {
        return st.cursorInside &&
               st.cursorDip.x >= r.left && st.cursorDip.x <= r.right &&
               st.cursorDip.y >= r.top  && st.cursorDip.y <= r.bottom;
    };

    // 2. Fila media: Barra de progreso interactiva (hover ensancha a 6 DIPs + thumb) + tiempos tabulares
    float barY = rect.top + 76.0f;
    m_hits.progressBar = D2D1::RectF(rect.left + pad, barY - 6.0f, rect.right - pad, barY + 10.0f);
    bool hoverBar = ptIn(m_hits.progressBar);
    float barH = hoverBar ? 6.0f : 4.0f;
    float barCy = barY + 2.0f;
    D2D1_RECT_F trackBg = D2D1::RectF(rect.left + pad, barCy - barH * 0.5f, rect.right - pad, barCy + barH * 0.5f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, (hoverBar ? 0.22f : 0.16f) * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(trackBg, barH * 0.5f, barH * 0.5f), m_brush.Get());

    float prog = (st.media.durationSec > 0.1) ? std::clamp(static_cast<float>(st.media.positionSec / st.media.durationSec), 0.0f, 1.0f) : 0.0f;
    float thumbX = trackBg.left + (trackBg.right - trackBg.left) * prog;
    D2D1_RECT_F trackFg = D2D1::RectF(trackBg.left, barCy - barH * 0.5f, thumbX, barCy + barH * 0.5f);
    m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(trackFg, barH * 0.5f, barH * 0.5f), m_brush.Get());

    if (hoverBar) {
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
        m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumbX, barCy), 4.5f, 4.5f), m_brush.Get());
    }

    // Tiempos de pista con dígitos tabulares (MM:SS a la izquierda, -MM:SS a la derecha)
    if (st.media.durationSec > 0.5) {
        int posS = std::max(0, static_cast<int>(st.media.positionSec));
        int remS = std::max(0, static_cast<int>(st.media.durationSec - st.media.positionSec));
        wchar_t elapBuf[16]{};
        wchar_t remBuf[16]{};
        swprintf_s(elapBuf, L"%02d:%02d", posS / 60, posS % 60);
        swprintf_s(remBuf, L"-%02d:%02d", remS / 60, remS % 60);
        D2D1_COLOR_F timeCol = D2D1::ColorF(0.88f, 0.91f, 0.95f, 0.65f * alpha);
        D2D1_RECT_F elapR = D2D1::RectF(rect.left + pad, barY + 5.0f, rect.left + pad + 60.0f, barY + 18.0f);
        D2D1_RECT_F remR  = D2D1::RectF(rect.right - pad - 64.0f, barY + 5.0f, rect.right - pad, barY + 18.0f);
        DrawTabularText(elapBuf, m_fontSmall.Get(), elapR, DWRITE_TEXT_ALIGNMENT_LEADING, timeCol);
        DrawTabularText(remBuf, m_fontSmall.Get(), remR, DWRITE_TEXT_ALIGNMENT_TRAILING, timeCol);
    }

    // 3. Fila inferior: Controles Multimedia interactivos (hover/press) + Control Rápido Pomodoro
    float ctrlY = rect.top + 109.0f;
    float cx = (rect.left + rect.right) * 0.5f - 48.0f;

    m_hits.prevBtn = D2D1::RectF(cx - 56.0f, ctrlY - 14.0f, cx - 26.0f, ctrlY + 16.0f);
    m_hits.playBtn = D2D1::RectF(cx - 16.0f, ctrlY - 15.0f, cx + 16.0f, ctrlY + 17.0f);
    m_hits.nextBtn = D2D1::RectF(cx + 26.0f, ctrlY - 14.0f, cx + 56.0f, ctrlY + 16.0f);

    bool hovPrev = ptIn(m_hits.prevBtn);
    bool hovPlay = ptIn(m_hits.playBtn);
    bool hovNext = ptIn(m_hits.nextBtn);

    // Botón Previous
    {
        D2D1_POINT_2F cPrev = D2D1::Point2F((m_hits.prevBtn.left + m_hits.prevBtn.right) * 0.5f, ctrlY + 1.0f);
        if (hovPrev && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, cPrev));
        if (hovPrev) {
            m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha));
            m_dc->FillEllipse(D2D1::Ellipse(cPrev, 14.0f, 14.0f), m_brush.Get());
        }
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
        if (m_fontIcon) m_dc->DrawTextW(L"\uE892", 1, m_fontIcon.Get(), m_hits.prevBtn, m_brush.Get());
        if (hovPrev && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    // Botón circular central Play/Pause
    {
        D2D1_POINT_2F cPlay = D2D1::Point2F(cx, ctrlY + 1.0f);
        if (hovPlay && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, cPlay));
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovPlay ? 0.24f : 0.14f) * alpha));
        m_dc->FillEllipse(D2D1::Ellipse(cPlay, 15.0f, 15.0f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
        if (m_fontIcon) m_dc->DrawTextW(st.media.isPlaying ? L"\uE769" : L"\uE768", 1, m_fontIcon.Get(), m_hits.playBtn, m_brush.Get());
        if (hovPlay && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    // Botón Next
    {
        D2D1_POINT_2F cNext = D2D1::Point2F((m_hits.nextBtn.left + m_hits.nextBtn.right) * 0.5f, ctrlY + 1.0f);
        if (hovNext && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, cNext));
        if (hovNext) {
            m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha));
            m_dc->FillEllipse(D2D1::Ellipse(cNext, 14.0f, 14.0f), m_brush.Get());
        }
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
        if (m_fontIcon) m_dc->DrawTextW(L"\uE893", 1, m_fontIcon.Get(), m_hits.nextBtn, m_brush.Get());
        if (hovNext && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    // Píldora interactiva Pomodoro a la derecha
    m_hits.pomoToggleBtn = D2D1::RectF(rect.right - 122.0f, ctrlY - 12.0f, rect.right - 44.0f, ctrlY + 14.0f);
    m_hits.pomoResetBtn  = D2D1::RectF(rect.right - 40.0f,  ctrlY - 12.0f, rect.right - pad,   ctrlY + 14.0f);
    bool hovPomoT = ptIn(m_hits.pomoToggleBtn);
    bool hovPomoR = ptIn(m_hits.pomoResetBtn);

    {
        D2D1_POINT_2F cPT = D2D1::Point2F((m_hits.pomoToggleBtn.left + m_hits.pomoToggleBtn.right) * 0.5f, ctrlY + 1.0f);
        if (hovPomoT && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, cPT));
        D2D1_COLOR_F pomoBg = st.pomodoro.running
            ? (st.pomodoro.isBreak
                ? D2D1::ColorF(0.18f, 0.65f, 0.40f, (hovPomoT ? 0.46f : 0.35f) * alpha)
                : D2D1::ColorF(0.90f, 0.30f, 0.25f, (hovPomoT ? 0.46f : 0.35f) * alpha))
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovPomoT ? 0.18f : 0.10f) * alpha);

        m_brush->SetColor(pomoBg);
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(m_hits.pomoToggleBtn, 12.0f, 12.0f), m_brush.Get());

        DrawPomodoroRing(m_hits.pomoToggleBtn.left + 13.0f, ctrlY + 1.0f, 6.0f,
                         st.pomodoro.GetProgress(), st.pomodoro.isBreak, alpha);

        std::wstring pomoTxt = st.pomodoro.FormatTime();
        D2D1_RECT_F pomoTxtR = D2D1::RectF(m_hits.pomoToggleBtn.left + 24.0f, m_hits.pomoToggleBtn.top,
                                           m_hits.pomoToggleBtn.right - 6.0f, m_hits.pomoToggleBtn.bottom);
        DrawTabularText(pomoTxt, m_fontSmall.Get(), pomoTxtR, DWRITE_TEXT_ALIGNMENT_LEADING,
                        D2D1::ColorF(0.95f, 0.95f, 0.98f, alpha));
        if (hovPomoT && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    // Botón cambiar/reiniciar Pomodoro (25m / 5m)
    {
        D2D1_POINT_2F cPR = D2D1::Point2F((m_hits.pomoResetBtn.left + m_hits.pomoResetBtn.right) * 0.5f, ctrlY + 1.0f);
        if (hovPomoR && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Scale(0.92f, 0.92f, cPR));
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovPomoR ? 0.18f : 0.10f) * alpha));
        m_dc->FillRoundedRectangle(D2D1::RoundedRect(m_hits.pomoResetBtn, 10.0f, 10.0f), m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(0.85f, 0.85f, 0.90f, alpha));
        if (m_fontIcon) m_dc->DrawTextW(L"\uE72C", 1, m_fontIcon.Get(), m_hits.pomoResetBtn, m_brush.Get()); // Refresh
        if (hovPomoR && st.isMouseDown) m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    m_dc->PopAxisAlignedClip();
}

void Renderer::DrawVolumeOverlay(const RenderState& st, const D2D1_RECT_F& rect) {
    if (st.volumeHudAlpha <= 0.02f) return;
    float a = st.volumeHudAlpha * st.opacity;

    D2D1_RECT_F pill = D2D1::RectF(rect.left + 14.0f, rect.bottom - 10.0f, rect.right - 14.0f, rect.bottom - 5.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f * a));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 2.5f, 2.5f), m_brush.Get());

    D2D1_RECT_F fill = pill;
    fill.right = pill.left + (pill.right - pill.left) * std::clamp(st.volumeLevel, 0.0f, 1.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.95f * a));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(fill, 2.5f, 2.5f), m_brush.Get());
}

void Renderer::Render(const RenderState& st) {
    if (!m_dc || !m_swapChain) return;

    UpdateAlbumArtIfNeeded(st.media);

    // Transiciones suaves con umbral estricto (< 0.005f) para garantizar 0% CPU en reposo
    float dt = std::clamp(st.dt, 0.0f, 0.05f);
    if (dt > 0.0f) {
        float cf = 1.0f - std::exp(-10.0f * dt);
        m_accentColor.r += (m_targetAccentColor.r - m_accentColor.r) * cf;
        m_accentColor.g += (m_targetAccentColor.g - m_accentColor.g) * cf;
        m_accentColor.b += (m_targetAccentColor.b - m_accentColor.b) * cf;
        if (std::fabs(m_accentColor.r - m_targetAccentColor.r) < 0.005f &&
            std::fabs(m_accentColor.g - m_targetAccentColor.g) < 0.005f &&
            std::fabs(m_accentColor.b - m_targetAccentColor.b) < 0.005f) {
            m_accentColor = m_targetAccentColor;
        }

        m_artScaleTarget = st.media.isPlaying ? 1.0f : 0.90f;
        float sf = 1.0f - std::exp(-14.0f * dt);
        m_artScale += (m_artScaleTarget - m_artScale) * sf;
        if (std::fabs(m_artScale - m_artScaleTarget) < 0.005f) {
            m_artScale = m_artScaleTarget;
        }

        if (m_artAlpha < 1.0f) {
            float af = 1.0f - std::exp(-12.0f * dt);
            m_artAlpha += (1.0f - m_artAlpha) * af;
            if (1.0f - m_artAlpha < 0.005f) m_artAlpha = 1.0f;
        }
    } else {
        m_artScaleTarget = st.media.isPlaying ? 1.0f : 0.90f;
    }

    float dipW = m_pixelW * 96.0f / m_dpi;
    float cx = dipW * 0.5f;
    float left = cx - st.width * 0.5f;
    float right = cx + st.width * 0.5f;
    float top = st.topOffset;
    float bottom = top + st.height;

    m_hits.pillBounds = D2D1::RectF(left - 10.0f, top, right + 10.0f, bottom);

    m_dc->BeginDraw();
    m_dc->Clear(D2D1::ColorF(0, 0, 0, 0));

    if (st.opacity > 0.01f && st.height > 2.0f) {
        D2D1_RECT_F rect = D2D1::RectF(left, top, right, bottom);
        DrawNotchShape(st, rect);
        DrawCompactContent(st, rect);
        DrawExpandedContent(st, rect);
        DrawVolumeOverlay(st, rect);
    }

    HRESULT hrEnd = m_dc->EndDraw();
    if (hrEnd == D2DERR_RECREATE_TARGET) {
        DiscardDeviceDependentResources();
        CreateDeviceResources();
        return;
    }
    m_swapChain->Present(1, 0);
}
