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

void Renderer::UpdateAlbumArtIfNeeded(const MediaSnapshot& media) {
    if (media.thumbnailVersion == m_loadedThumbVer) return;
    m_loadedThumbVer = media.thumbnailVersion;
    m_albumBitmap.Reset();
    m_accentColor = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);

    if (media.thumbnailBytes.empty() || !m_wic || !m_dc) return;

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

    m_dc->CreateBitmapFromWicBitmap(converter.Get(), nullptr, &m_albumBitmap);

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
                m_accentColor = D2D1::ColorF(std::min(1.0f, r * boost),
                                             std::min(1.0f, g * boost),
                                             std::min(1.0f, b * boost), 1.0f);
            }
        }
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
    float pt = (st.powerMode != PowerHudMode::None) ? std::clamp(st.powerHudAlpha, 0.0f, 1.0f) : 0.0f;
    D2D1_COLOR_F pCol = GetPowerColor(st.powerMode);
    float pulse = 0.5f + 0.5f * std::sin(st.powerPulseTime * 6.0f);
    float burst = (st.powerMode == PowerHudMode::Charging)
        ? std::max(0.0f, 1.0f - st.powerPulseTime / 0.65f)
        : 0.0f;
    D2D1_COLOR_F borderCol = LerpColor(m_accentColor, pCol, pt, 1.0f);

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

            // Relleno negro puro (#050505) con tinte sutil durante alertas de energía
            m_brush->SetColor(D2D1::ColorF(
                0.02f + pCol.r * (0.06f * pt),
                0.02f + pCol.g * (0.06f * pt),
                0.025f + pCol.b * (0.06f * pt),
                0.98f * st.opacity));
            m_dc->FillGeometry(geo.Get(), m_brush.Get());

            if (pt > 0.02f) {
                float haloAlpha = (0.16f + 0.14f * pulse + 0.22f * burst) * pt * st.opacity;
                m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, haloAlpha));
                m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 3.2f + burst * 2.6f);
            }

            if (pt <= 0.02f && !st.media.isPlaying && !st.pomodoro.IsActiveOrStarted()) {
                D2D1_GRADIENT_STOP stops[2] = {
                    { 0.0f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.28f * st.opacity) },
                    { 1.0f, D2D1::ColorF(0.506f, 0.549f, 0.973f, 0.22f * st.opacity) }
                };
                ComPtr<ID2D1GradientStopCollection> stopCol;
                ComPtr<ID2D1LinearGradientBrush> gradBrush;
                if (SUCCEEDED(m_dc->CreateGradientStopCollection(stops, 2, &stopCol)) &&
                    SUCCEEDED(m_dc->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top), D2D1::Point2F(rect.right, rect.bottom)),
                        stopCol.Get(), &gradBrush))) {
                    m_dc->DrawGeometry(geo.Get(), gradBrush.Get(), 1.0f);
                } else {
                    m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, 0.32f * st.opacity));
                    m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 1.0f);
                }
            } else {
                float powerBorderAlpha = (st.powerMode == PowerHudMode::Charging)
                    ? (0.78f + 0.20f * pulse)
                    : (0.76f + 0.14f * pulse);
                float borderAlpha = (0.32f * (1.0f - pt) + powerBorderAlpha * pt) * st.opacity;
                m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, borderAlpha));
                m_dc->DrawGeometry(geo.Get(), m_brush.Get(), 1.0f + 0.65f * pt);
            }
        }
    } else {
        // Estilo iPhone: cápsula flotante completamente redondeada con tinte ambiental sutil
        float radius = std::min(22.0f, (rect.bottom - rect.top) * 0.5f);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rect, radius, radius);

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
        m_brush->SetColor(LerpColor(baseTint, powerTint, pt, 0.94f * st.opacity));
        m_dc->FillRoundedRectangle(rr, m_brush.Get());

        if (pt > 0.02f) {
            float haloAlpha = (0.16f + 0.14f * pulse + 0.22f * burst) * pt * st.opacity;
            m_brush->SetColor(D2D1::ColorF(pCol.r, pCol.g, pCol.b, haloAlpha));
            m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 3.2f + burst * 2.6f);
        }

        if (pt <= 0.02f && !st.media.isPlaying && !st.pomodoro.IsActiveOrStarted()) {
            D2D1_GRADIENT_STOP stops[2] = {
                { 0.0f, D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.28f * st.opacity) },
                { 1.0f, D2D1::ColorF(0.506f, 0.549f, 0.973f, 0.22f * st.opacity) }
            };
            ComPtr<ID2D1GradientStopCollection> stopCol;
            ComPtr<ID2D1LinearGradientBrush> gradBrush;
            if (SUCCEEDED(m_dc->CreateGradientStopCollection(stops, 2, &stopCol)) &&
                SUCCEEDED(m_dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top), D2D1::Point2F(rect.right, rect.bottom)),
                    stopCol.Get(), &gradBrush))) {
                m_dc->DrawRoundedRectangle(rr, gradBrush.Get(), 1.0f);
            } else {
                m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, 0.42f * st.opacity));
                m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 1.0f);
            }
        } else {
            float powerBorderAlpha = (st.powerMode == PowerHudMode::Charging)
                ? (0.78f + 0.20f * pulse)
                : (0.76f + 0.14f * pulse);
            float borderAlpha = (0.42f * (1.0f - pt) + powerBorderAlpha * pt) * st.opacity;
            m_brush->SetColor(D2D1::ColorF(borderCol.r, borderCol.g, borderCol.b, borderAlpha));
            m_dc->DrawRoundedRectangle(rr, m_brush.Get(), 1.1f + 0.6f * pt);
        }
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

void Renderer::DrawPomodoroRing(float cx, float cy, float radius, float progress, bool isBreak, float alpha) {
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f * alpha));
    m_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), m_brush.Get(), 2.0f);

    if (progress > 0.01f) {
        float angle = std::min(progress, 0.999f) * 6.2831853f;
        float startX = cx;
        float startY = cy - radius;
        float endX = cx + radius * std::sin(angle);
        float endY = cy - radius * std::cos(angle);

        ComPtr<ID2D1PathGeometry> arc;
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(m_d2dFactory->CreatePathGeometry(&arc)) && SUCCEEDED(arc->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(startX, startY), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(endX, endY), D2D1::SizeF(radius, radius), 0.0f,
                                          D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                          (progress > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();

            D2D1_COLOR_F ringCol = isBreak ? D2D1::ColorF(0.25f, 0.88f, 0.55f, alpha)
                                           : D2D1::ColorF(1.0f, 0.42f, 0.35f, alpha);
            m_brush->SetColor(ringCol);
            m_dc->DrawGeometry(arc.Get(), m_brush.Get(), 2.0f);
        }
    }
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
            m_dc->DrawBitmap(m_albumBitmap.Get(), artR, alpha);
            m_dc->PopAxisAlignedClip();
        } else {
            m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, 0.8f * alpha));
            m_dc->FillRoundedRectangle(D2D1::RoundedRect(artR, 5.0f, 5.0f), m_brush.Get());
        }

        float powerWingReserve = (st.powerMode != PowerHudMode::None) ? (76.0f * st.powerHudAlpha) : 0.0f;

        // Centro: título con marquee suave
        float rightReserved = (st.pomodoro.IsActiveOrStarted() ? 68.0f : 48.0f) + powerWingReserve;
        D2D1_RECT_F textClip = D2D1::RectF(artR.right + 8.0f, rect.top + 2.0f, rect.right - rightReserved, rect.bottom - 2.0f);
        m_dc->PushAxisAlignedClip(textClip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_brush->SetColor(D2D1::ColorF(0.95f, 0.95f, 0.97f, alpha));
        D2D1_RECT_F textR = textClip;
        textR.left -= st.marqueeOffset;
        textR.right += 400.0f;
        if (m_fontSmall) {
            m_dc->DrawTextW(st.media.title.c_str(), static_cast<UINT32>(st.media.title.size()),
                            m_fontSmall.Get(), textR, m_brush.Get());
        }
        m_dc->PopAxisAlignedClip();

        // Ala derecha: espectro de audio + anillo Pomodoro + badge de energía si está activo
        float specX = rect.right - ((st.pomodoro.IsActiveOrStarted() ? 60.0f : 42.0f) + powerWingReserve) + st.pixelShiftX;
        DrawSpectrumBars(st.bars, specX, cy, 14.0f, alpha);
        if (st.pomodoro.IsActiveOrStarted()) {
            DrawPomodoroRing(rect.right - (16.0f + powerWingReserve) + st.pixelShiftX, cy, 6.5f,
                             st.pomodoro.GetProgress(), st.pomodoro.isBreak, alpha);
        }
        if (st.powerMode != PowerHudMode::None && st.powerHudAlpha > 0.05f) {
            DrawPowerWingBadge(st, rect, alpha * st.powerHudAlpha);
        }
    } else {
        // Modo reposo minimalista con crossfade hacia HUD de energía
        float powerBlend = (st.powerMode != PowerHudMode::None) ? std::clamp(st.powerHudAlpha, 0.0f, 1.0f) : 0.0f;
        float clockAlpha = alpha * (1.0f - std::clamp(powerBlend * 1.4f, 0.0f, 1.0f));
        float powerAlpha = alpha * std::clamp((powerBlend - 0.12f) / 0.88f, 0.0f, 1.0f);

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
                m_brush->SetColor(D2D1::ColorF(0.88f, 0.88f, 0.92f, 0.85f * clockAlpha));
                if (m_fontSmall) {
                    m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    D2D1_RECT_F tr = rect;
                    tr.left += st.pixelShiftX; tr.right += st.pixelShiftX;
                    tr.top += st.pixelShiftY;  tr.bottom += st.pixelShiftY;
                    m_dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), m_fontSmall.Get(), tr, m_brush.Get());
                    m_fontSmall->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                }
            }
        }

        if (powerAlpha > 0.02f) {
            DrawPowerHudCompact(st, rect, powerAlpha);
        }
    }
}

void Renderer::DrawExpandedContent(const RenderState& st, const D2D1_RECT_F& rect) {
    float alpha = std::clamp((st.expandProgress - 0.35f) * 1.6f, 0.0f, 1.0f) * st.opacity;
    if (alpha <= 0.02f) return;

    float pad = 16.0f;

    // 1. Fila superior: Carátula grande (54x54) + Título / Artista + Indicadores Wi-Fi/Batería
    D2D1_RECT_F artR = D2D1::RectF(rect.left + pad, rect.top + 14.0f, rect.left + pad + 54.0f, rect.top + 68.0f);
    if (m_albumBitmap && st.media.hasSession) {
        m_dc->PushAxisAlignedClip(artR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_dc->DrawBitmap(m_albumBitmap.Get(), artR, alpha);
        m_dc->PopAxisAlignedClip();
        m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f * alpha));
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

    // Título y Artista
    std::wstring title = st.media.hasSession ? st.media.title : L"Sin reproducción activa";
    std::wstring artist = st.media.hasSession ? st.media.artist : L"AuraBar • Listo";
    D2D1_RECT_F titleR = D2D1::RectF(artR.right + 12.0f, rect.top + 16.0f, sysRect.left - 8.0f, rect.top + 36.0f);
    D2D1_RECT_F artistR = D2D1::RectF(artR.right + 12.0f, rect.top + 36.0f, rect.right - 68.0f, rect.top + 54.0f);

    m_dc->PushAxisAlignedClip(titleR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
    if (m_fontTitle) m_dc->DrawTextW(title.c_str(), static_cast<UINT32>(title.size()), m_fontTitle.Get(), titleR, m_brush.Get());
    m_dc->PopAxisAlignedClip();

    m_dc->PushAxisAlignedClip(artistR, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    m_brush->SetColor(D2D1::ColorF(0.68f, 0.70f, 0.76f, alpha));
    if (m_fontSub) m_dc->DrawTextW(artist.c_str(), static_cast<UINT32>(artist.size()), m_fontSub.Get(), artistR, m_brush.Get());
    m_dc->PopAxisAlignedClip();

    // Espectro junto al artista
    if (st.media.hasSession) {
        DrawSpectrumBars(st.bars, rect.right - 52.0f, rect.top + 48.0f, 16.0f, alpha);
    }

    // 2. Fila media: Barra de progreso interactiva (click para adelantar/retroceder)
    float barY = rect.top + 82.0f;
    m_hits.progressBar = D2D1::RectF(rect.left + pad, barY - 6.0f, rect.right - pad, barY + 10.0f);
    D2D1_RECT_F trackBg = D2D1::RectF(rect.left + pad, barY, rect.right - pad, barY + 4.0f);
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(trackBg, 2.0f, 2.0f), m_brush.Get());

    float prog = (st.media.durationSec > 0.1) ? std::clamp(static_cast<float>(st.media.positionSec / st.media.durationSec), 0.0f, 1.0f) : 0.0f;
    D2D1_RECT_F trackFg = D2D1::RectF(trackBg.left, barY, trackBg.left + (trackBg.right - trackBg.left) * prog, barY + 4.0f);
    m_brush->SetColor(D2D1::ColorF(m_accentColor.r, m_accentColor.g, m_accentColor.b, alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(trackFg, 2.0f, 2.0f), m_brush.Get());

    // 3. Fila inferior: Controles Multimedia + Control Rápido Pomodoro
    float ctrlY = rect.top + 104.0f;
    float cx = (rect.left + rect.right) * 0.5f - 48.0f;

    m_hits.prevBtn = D2D1::RectF(cx - 56.0f, ctrlY - 14.0f, cx - 26.0f, ctrlY + 16.0f);
    m_hits.playBtn = D2D1::RectF(cx - 16.0f, ctrlY - 15.0f, cx + 16.0f, ctrlY + 17.0f);
    m_hits.nextBtn = D2D1::RectF(cx + 26.0f, ctrlY - 14.0f, cx + 56.0f, ctrlY + 16.0f);

    // Botón circular central Play/Pause
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha));
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, ctrlY + 1.0f), 15.0f, 15.0f), m_brush.Get());

    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha));
    if (m_fontIcon) {
        m_dc->DrawTextW(L"\uE892", 1, m_fontIcon.Get(), m_hits.prevBtn, m_brush.Get()); // Previous
        m_dc->DrawTextW(st.media.isPlaying ? L"\uE769" : L"\uE768", 1, m_fontIcon.Get(), m_hits.playBtn, m_brush.Get());
        m_dc->DrawTextW(L"\uE893", 1, m_fontIcon.Get(), m_hits.nextBtn, m_brush.Get()); // Next
    }

    // Píldora interactiva Pomodoro a la derecha
    m_hits.pomoToggleBtn = D2D1::RectF(rect.right - 122.0f, ctrlY - 12.0f, rect.right - 44.0f, ctrlY + 14.0f);
    m_hits.pomoResetBtn  = D2D1::RectF(rect.right - 40.0f,  ctrlY - 12.0f, rect.right - pad,   ctrlY + 14.0f);

    D2D1_COLOR_F pomoBg = st.pomodoro.running
        ? (st.pomodoro.isBreak ? D2D1::ColorF(0.18f, 0.65f, 0.40f, 0.35f * alpha) : D2D1::ColorF(0.90f, 0.30f, 0.25f, 0.35f * alpha))
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f * alpha);

    m_brush->SetColor(pomoBg);
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(m_hits.pomoToggleBtn, 12.0f, 12.0f), m_brush.Get());

    DrawPomodoroRing(m_hits.pomoToggleBtn.left + 13.0f, ctrlY + 1.0f, 6.0f,
                     st.pomodoro.GetProgress(), st.pomodoro.isBreak, alpha);

    std::wstring pomoTxt = st.pomodoro.FormatTime();
    D2D1_RECT_F pomoTxtR = D2D1::RectF(m_hits.pomoToggleBtn.left + 24.0f, m_hits.pomoToggleBtn.top,
                                       m_hits.pomoToggleBtn.right - 6.0f, m_hits.pomoToggleBtn.bottom);
    m_brush->SetColor(D2D1::ColorF(0.95f, 0.95f, 0.98f, alpha));
    if (m_fontSmall) m_dc->DrawTextW(pomoTxt.c_str(), static_cast<UINT32>(pomoTxt.size()), m_fontSmall.Get(), pomoTxtR, m_brush.Get());

    // Botón cambiar/reiniciar Pomodoro (25m / 5m)
    m_brush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f * alpha));
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(m_hits.pomoResetBtn, 10.0f, 10.0f), m_brush.Get());
    m_brush->SetColor(D2D1::ColorF(0.85f, 0.85f, 0.90f, alpha));
    if (m_fontIcon) m_dc->DrawTextW(L"\uE72C", 1, m_fontIcon.Get(), m_hits.pomoResetBtn, m_brush.Get()); // Refresh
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

    m_dc->EndDraw();
    m_swapChain->Present(1, 0);
}
