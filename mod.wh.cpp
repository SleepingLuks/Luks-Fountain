// ==WindhawkMod==
// @id              luks-fountain
// @name            Luks Fountain
// @description     Desktop audio visualizer behind desktop icons
// @version         0.5.0
// @author          SleepingLuks
// @include         explorer.exe
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
SNAPSHOT 0.5.0: DirectComposition renderer + WASAPI loopback + 2048-point FFT spectrum.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <d2d1_1.h>
#include <dcomp.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <cmath>
#include <array>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <complex>

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

using Microsoft::WRL::ComPtr;

namespace {
constexpr wchar_t kClass[] = L"LuksFountainHost050";
constexpr UINT kSpawnWorker = 0x052C, kAttach = WM_APP + 41;
constexpr UINT_PTR kRenderTimer = 1;
constexpr size_t kAudioHistorySize = 2048;
constexpr size_t kVisualBars = 56;

struct Layer { HWND progman{}, worker{}, defView{}; bool raised{}; };
struct EnumData { HWND worker{}, defView{}; };

HANDLE g_thread{}, g_ready{};
HWND g_window{};
DWORD g_threadId{}, g_taskbarCreated{};
bool g_attached{}, g_rendererReady{};
HANDLE g_audioThread{}, g_audioStop{};
std::atomic<bool> g_audioActive{false};
std::array<float, kAudioHistorySize> g_audioHistory{};
size_t g_audioWrite{};
size_t g_audioSamplesWritten{};
UINT g_audioSampleRate{48000};
SRWLOCK g_audioLock = SRWLOCK_INIT;

ComPtr<ID3D11Device> g_d3d;
ComPtr<ID3D11DeviceContext> g_d3dContext;
ComPtr<IDXGIDevice> g_dxgi;
ComPtr<IDXGISwapChain1> g_swapChain;
ComPtr<IDCompositionDevice> g_comp;
ComPtr<IDCompositionTarget> g_compTarget;
ComPtr<IDCompositionVisual> g_visual;
ComPtr<ID2D1Device> g_d2dDevice;
ComPtr<ID2D1DeviceContext> g_d2dContext;
ComPtr<ID2D1Bitmap1> g_targetBitmap;
ComPtr<ID2D1SolidColorBrush> g_barBrush;

BOOL CALLBACK FindIconHost(HWND hwnd, LPARAM p) {
    auto* d = reinterpret_cast<EnumData*>(p);
    HWND view = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (!view) return TRUE;
    d->defView = view;
    d->worker = FindWindowExW(nullptr, hwnd, L"WorkerW", nullptr);
    return FALSE;
}

bool Probe(Layer& l) {
    l = {};
    l.progman = FindWindowW(L"Progman", nullptr);
    if (!l.progman) return false;
    DWORD_PTR ignored{};
    SendMessageTimeoutW(l.progman, kSpawnWorker, 0xD, 1,
        SMTO_ABORTIFHUNG, 100, &ignored);
    l.raised = (GetWindowLongPtrW(l.progman, GWL_EXSTYLE) &
        WS_EX_NOREDIRECTIONBITMAP) != 0;
    if (l.raised) {
        l.defView = FindWindowExW(l.progman, nullptr, L"SHELLDLL_DefView", nullptr);
        l.worker = FindWindowExW(l.progman, nullptr, L"WorkerW", nullptr);
        return l.defView != nullptr;
    }
    EnumData d{};
    EnumWindows(FindIconHost, reinterpret_cast<LPARAM>(&d));
    l.defView = d.defView;
    l.worker = d.worker;
    return l.worker != nullptr;
}

bool Attach(HWND hwnd) {
    Layer l{};
    if (!Probe(l)) return false;
    HWND parent = l.raised ? l.progman : l.worker;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    SetWindowLongPtrW(hwnd, GWL_STYLE,
        (style & ~static_cast<LONG_PTR>(WS_POPUP)) | WS_CHILD);
    SetLastError(ERROR_SUCCESS);
    HWND previous = SetParent(hwnd, parent);
    if (!previous && GetLastError() != ERROR_SUCCESS) return false;

    POINT p[2] = {
        { GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN) },
        { GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
          GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN) }
    };
    MapWindowPoints(HWND_DESKTOP, parent, p, 2);
    HWND after = l.raised ? l.defView : HWND_TOP;
    if (!SetWindowPos(hwnd, after, p[0].x, p[0].y, p[1].x-p[0].x,
            p[1].y-p[0].y, SWP_NOACTIVATE | SWP_SHOWWINDOW)) return false;
    if (l.raised && l.worker && IsWindow(l.worker))
        SetWindowPos(l.worker, HWND_BOTTOM, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    Wh_Log(L"Luks Fountain: attached to %s desktop",
        l.raised ? L"raised" : L"classic WorkerW");
    return true;
}

void ReleaseTargetBitmap() {
    if (g_d2dContext) g_d2dContext->SetTarget(nullptr);
    g_targetBitmap.Reset();
}

bool CreateTargetBitmap() {
    if (!g_swapChain || !g_d2dContext) return false;
    ComPtr<IDXGISurface> surface;
    HRESULT hr = g_swapChain->GetBuffer(0, IID_PPV_ARGS(&surface));
    if (FAILED(hr)) return false;

    D2D1_BITMAP_PROPERTIES1 props{};
    props.pixelFormat = { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED };
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;
    props.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;
    hr = g_d2dContext->CreateBitmapFromDxgiSurface(surface.Get(), &props,
        &g_targetBitmap);
    if (FAILED(hr)) return false;
    g_d2dContext->SetTarget(g_targetBitmap.Get());
    return true;
}

void StartAudioCapture();
void StopAudioCapture();

void ShutdownRenderer() {
    if (g_window) KillTimer(g_window, kRenderTimer);
    ReleaseTargetBitmap();
    g_barBrush.Reset();
    g_d2dContext.Reset();
    g_d2dDevice.Reset();
    g_visual.Reset();
    g_compTarget.Reset();
    g_comp.Reset();
    g_swapChain.Reset();
    g_dxgi.Reset();
    g_d3dContext.Reset();
    g_d3d.Reset();
    g_rendererReady = false;
}

bool InitializeRenderer(HWND hwnd) {
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return false;
    UINT width = static_cast<UINT>(rc.right - rc.left);
    UINT height = static_cast<UINT>(rc.bottom - rc.top);
    if (!width || !height || width > 16384 || height > 16384) return false;

    D3D_FEATURE_LEVEL featureLevel{};
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
        &g_d3d, &featureLevel, &g_d3dContext);
    if (FAILED(hr)) goto fail;

    hr = g_d3d.As(&g_dxgi);
    if (FAILED(hr)) goto fail;
    hr = DCompositionCreateDevice(g_dxgi.Get(), __uuidof(IDCompositionDevice),
        reinterpret_cast<void**>(g_comp.GetAddressOf()));
    if (FAILED(hr)) goto fail;
    hr = g_comp->CreateTargetForHwnd(hwnd, TRUE, &g_compTarget);
    if (FAILED(hr)) goto fail;
    hr = g_comp->CreateVisual(&g_visual);
    if (FAILED(hr)) goto fail;

    {
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory2> factory;
        hr = g_dxgi->GetAdapter(&adapter);
        if (FAILED(hr)) goto fail;
        hr = adapter->GetParent(IID_PPV_ARGS(&factory));
        if (FAILED(hr)) goto fail;

        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = width;
        desc.Height = height;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        hr = factory->CreateSwapChainForComposition(g_d3d.Get(), &desc, nullptr,
            &g_swapChain);
        if (FAILED(hr)) goto fail;
    }

    hr = g_visual->SetContent(g_swapChain.Get());
    if (FAILED(hr)) goto fail;
    hr = g_compTarget->SetRoot(g_visual.Get());
    if (FAILED(hr)) goto fail;
    hr = g_comp->Commit();
    if (FAILED(hr)) goto fail;

    {
        hr = D2D1CreateDevice(g_dxgi.Get(), nullptr, &g_d2dDevice);
        if (FAILED(hr)) goto fail;
        hr = g_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
            &g_d2dContext);
        if (FAILED(hr)) goto fail;
        if (!CreateTargetBitmap()) goto fail;
        hr = g_d2dContext->CreateSolidColorBrush(
            D2D1::ColorF(0.95f, 0.12f, 0.16f, 0.82f), &g_barBrush);
        if (FAILED(hr)) goto fail;
    }

    g_rendererReady = true;
    SetTimer(hwnd, kRenderTimer, 33, nullptr);
    return true;

fail:
    Wh_Log(L"Luks Fountain: DirectComposition renderer init failed (0x%08X)",
        static_cast<unsigned>(hr));
    ShutdownRenderer();
    return false;
}

void CalculateSpectrum(const std::array<float, kAudioHistorySize>& samples,
    UINT sampleRate, std::array<float, kVisualBars>& levels) {
    constexpr size_t n = kAudioHistorySize;
    constexpr float pi = 3.14159265358979323846f;
    std::array<std::complex<float>, n> fft{};
    float windowSum = 0.0f;

    for (size_t i = 0; i < n; ++i) {
        const float window = 0.5f - 0.5f * std::cos(
            2.0f * pi * static_cast<float>(i) / static_cast<float>(n - 1));
        fft[i] = std::complex<float>(samples[i] * window, 0.0f);
        windowSum += window;
    }

    // In-place radix-2 Cooley-Tukey FFT.
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) (std::swap)(fft[i], fft[j]);
    }
    for (size_t length = 2; length <= n; length <<= 1) {
        const float angle = -2.0f * pi / static_cast<float>(length);
        const std::complex<float> root(std::cos(angle), std::sin(angle));
        for (size_t base = 0; base < n; base += length) {
            std::complex<float> factor(1.0f, 0.0f);
            for (size_t j = 0; j < length / 2; ++j) {
                const auto even = fft[base + j];
                const auto odd = fft[base + j + length / 2] * factor;
                fft[base + j] = even + odd;
                fft[base + j + length / 2] = even - odd;
                factor *= root;
            }
        }
    }

    const float nyquist = static_cast<float>(sampleRate) * 0.5f;
    const float minFrequency = 35.0f;
    const float maxFrequency = (std::min)(16000.0f, nyquist);
    levels.fill(0.0f);
    if (maxFrequency <= minFrequency || windowSum <= 0.0f) return;

    constexpr float floorDb = -60.0f;
    for (size_t band = 0; band < kVisualBars; ++band) {
        const float t0 = static_cast<float>(band) / static_cast<float>(kVisualBars);
        const float t1 = static_cast<float>(band + 1) / static_cast<float>(kVisualBars);
        const float lowHz = minFrequency * std::pow(maxFrequency / minFrequency, t0);
        const float highHz = minFrequency * std::pow(maxFrequency / minFrequency, t1);
        size_t firstBin = static_cast<size_t>(std::floor(lowHz * n / sampleRate));
        size_t lastBin = static_cast<size_t>(std::ceil(highHz * n / sampleRate));
        firstBin = (std::max)(static_cast<size_t>(1), (std::min)(firstBin, n / 2));
        lastBin = (std::max)(firstBin + 1, (std::min)(lastBin, n / 2 + 1));
        float peak = 0.0f;
        for (size_t bin = firstBin; bin < lastBin; ++bin) {
            const float magnitude = 2.0f * std::abs(fft[bin]) / windowSum;
            peak = (std::max)(peak, magnitude);
        }
        const float db = 20.0f * std::log10((std::max)(peak, 1.0e-6f));
        levels[band] = (std::max)(0.0f, (std::min)(1.0f,
            (db - floorDb) / -floorDb));
    }
}

void RenderAudioHistory() {
    if (!g_rendererReady || !g_d2dContext || !g_swapChain) return;
    const D2D1_SIZE_F size = g_d2dContext->GetSize();
    if (size.width < 2.0f || size.height < 2.0f) return;

    std::array<float, kAudioHistorySize> history{};
    std::array<float, kAudioHistorySize> fftSamples{};
    std::array<float, kVisualBars> levels{};
    size_t write{}, samplesWritten{};
    UINT sampleRate{};
    AcquireSRWLockShared(&g_audioLock);
    history = g_audioHistory;
    write = g_audioWrite;
    samplesWritten = g_audioSamplesWritten;
    sampleRate = g_audioSampleRate;
    ReleaseSRWLockShared(&g_audioLock);

    // Keep the newest samples at the end of the FFT window; zero-pad startup.
    const size_t valid = (std::min)(samplesWritten, kAudioHistorySize);
    const size_t destination = kAudioHistorySize - valid;
    for (size_t i = 0; i < valid; ++i) {
        const size_t source = samplesWritten >= kAudioHistorySize
            ? (write + i) % kAudioHistorySize : i;
        fftSamples[destination + i] = history[source];
    }
    CalculateSpectrum(fftSamples, sampleRate, levels);

    // Renderer-thread-only attack/release smoothing avoids flicker without inventing input.
    static std::array<float, kVisualBars> smoothed{};
    for (size_t i = 0; i < kVisualBars; ++i) {
        const float rate = levels[i] > smoothed[i] ? 0.62f : 0.20f;
        smoothed[i] += (levels[i] - smoothed[i]) * rate;
    }

    g_d2dContext->BeginDraw();
    g_d2dContext->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    const float step = (size.width * 0.56f) / static_cast<float>(kVisualBars);
    const float barWidth = step * 0.58f;
    const float baseline = size.height * 0.88f;
    for (size_t i = 0; i < kVisualBars; ++i) {
        const float barHeight = size.height * 0.42f * smoothed[i];
        const float x = size.width * 0.22f + static_cast<float>(i) * step;
        if (barHeight > 0.75f) {
            g_d2dContext->FillRectangle(
                D2D1::RectF(x, baseline - barHeight, x + barWidth, baseline),
                g_barBrush.Get());
        }
    }
    HRESULT hr = g_d2dContext->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        ReleaseTargetBitmap();
        if (!CreateTargetBitmap()) {
            Wh_Log(L"Luks Fountain: Direct2D target recreation failed");
            ShutdownRenderer();
            return;
        }
    } else if (FAILED(hr)) {
        Wh_Log(L"Luks Fountain: Direct2D drawing failed (0x%08X)", static_cast<unsigned>(hr));
        ShutdownRenderer();
        return;
    }
    hr = g_swapChain->Present(1, 0);
    if (FAILED(hr)) {
        Wh_Log(L"Luks Fountain: swap-chain present failed (0x%08X)", static_cast<unsigned>(hr));
        ShutdownRenderer();
    }
}

void ResizeRenderer() {
    if (!g_rendererReady || !g_swapChain) return;
    RECT rc{};
    if (!GetClientRect(g_window, &rc)) return;
    UINT width = static_cast<UINT>(rc.right - rc.left);
    UINT height = static_cast<UINT>(rc.bottom - rc.top);
    if (!width || !height || width > 16384 || height > 16384) return;
    ReleaseTargetBitmap();
    HRESULT hr = g_swapChain->ResizeBuffers(0, width, height,
        DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr) || !CreateTargetBitmap()) {
        Wh_Log(L"Luks Fountain: swap-chain resize failed (0x%08X)",
            static_cast<unsigned>(hr));
        ShutdownRenderer();
    }
}

bool ConvertAudioSample(const BYTE* data, WORD bits, bool isFloat, float& out) {
    if (isFloat && bits == 32) {
        std::memcpy(&out, data, sizeof(float));
        if (!std::isfinite(out)) out = 0.0f;
        out = (std::max)(-1.0f, (std::min)(1.0f, out));
        return true;
    }
    if (!isFloat && bits == 8) {
        out = (static_cast<int>(*data) - 128) / 128.0f;
        return true;
    }
    if (!isFloat && bits == 16) {
        int16_t value{};
        std::memcpy(&value, data, sizeof(value));
        out = value / 32768.0f;
        return true;
    }
    if (!isFloat && bits == 24) {
        int32_t value = static_cast<int32_t>(data[0]) |
            (static_cast<int32_t>(data[1]) << 8) |
            (static_cast<int32_t>(data[2]) << 16);
        if (value & 0x00800000) value |= static_cast<int32_t>(0xFF000000);
        out = value / 8388608.0f;
        return true;
    }
    if (!isFloat && bits == 32) {
        int32_t value{};
        std::memcpy(&value, data, sizeof(value));
        out = static_cast<float>(value / 2147483648.0);
        return true;
    }
    return false;
}

DWORD WINAPI AudioCaptureThread(void*) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(co) && co != RPC_E_CHANGED_MODE) {
        Wh_Log(L"Luks Fountain: audio COM initialization failed (0x%08X)", static_cast<unsigned>(co));
        return 1;
    }
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> endpoint;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    WAVEFORMATEX* mix = nullptr;
    WORD captureBits = 0, captureChannels = 0, captureBlockAlign = 0;
    HANDLE sampleEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HRESULT hr = sampleEvent ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    if (SUCCEEDED(hr)) hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (SUCCEEDED(hr)) hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &endpoint);
    if (SUCCEEDED(hr)) hr = endpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = client->GetMixFormat(&mix);

    bool isFloat = false;
    bool isPcm = false;
    if (SUCCEEDED(hr) && mix) {
        if (mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
            isFloat = true;
        } else if (mix->wFormatTag == WAVE_FORMAT_PCM) {
            isPcm = true;
        } else if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
            mix->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
            auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix);
            isFloat = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
            isPcm = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_PCM);
        }
        captureBits = mix->wBitsPerSample;
        captureChannels = mix->nChannels;
        captureBlockAlign = mix->nBlockAlign;
        AcquireSRWLockExclusive(&g_audioLock);
        g_audioSampleRate = mix->nSamplesPerSec ? mix->nSamplesPerSec : 48000;
        g_audioSamplesWritten = 0;
        g_audioHistory.fill(0.0f);
        g_audioWrite = 0;
        ReleaseSRWLockExclusive(&g_audioLock);
        if (!isFloat && !isPcm) hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (isFloat && captureBits != 32) hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (isPcm && captureBits != 8 && captureBits != 16 &&
            captureBits != 24 && captureBits != 32) hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
    }
    if (SUCCEEDED(hr)) hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
        0, 0, mix, nullptr);
    if (SUCCEEDED(hr)) hr = client->SetEventHandle(sampleEvent);
    if (SUCCEEDED(hr)) hr = client->GetService(IID_PPV_ARGS(&capture));
    if (SUCCEEDED(hr)) hr = client->Start();
    if (mix) CoTaskMemFree(mix);
    if (FAILED(hr)) {
        Wh_Log(L"Luks Fountain: WASAPI loopback initialization failed (0x%08X)", static_cast<unsigned>(hr));
        capture.Reset();
        client.Reset();
        endpoint.Reset();
        enumerator.Reset();
        if (sampleEvent) CloseHandle(sampleEvent);
        if (SUCCEEDED(co)) CoUninitialize();
        return 1;
    }

    g_audioActive.store(true);
    Wh_Log(L"Luks Fountain: WASAPI system loopback capture started");
    HANDLE waits[2] = { g_audioStop, sampleEvent };
    bool running = true;
    while (running) {
        DWORD wait = WaitForMultipleObjects(2, waits, FALSE, 1000);
        if (wait == WAIT_OBJECT_0) break;
        if (wait == WAIT_TIMEOUT) continue;
        if (wait != WAIT_OBJECT_0 + 1) break;
        UINT32 packetFrames = 0;
        for (;;) {
            HRESULT packetHr = capture->GetNextPacketSize(&packetFrames);
            if (FAILED(packetHr)) { running = false; break; }
            if (packetFrames == 0) break;
            BYTE* packet = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            hr = capture->GetBuffer(&packet, &frames, &flags, nullptr, nullptr);
            if (FAILED(hr)) { running = false; break; }
            if (captureChannels && captureBlockAlign) {
                const UINT channels = captureChannels;
                const UINT bytesPerSample = captureBits / 8;
                const UINT expectedAlign = channels * bytesPerSample;
                if (bytesPerSample && captureBlockAlign >= expectedAlign) {
                    AcquireSRWLockExclusive(&g_audioLock);
                    for (UINT32 frame = 0; frame < frames; ++frame) {
                        double mono = 0.0;
                        if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && packet) {
                            const BYTE* frameData = packet + frame * captureBlockAlign;
                            for (UINT ch = 0; ch < channels; ++ch) {
                                float sample = 0.0f;
                                if (ConvertAudioSample(frameData + ch * bytesPerSample, captureBits, isFloat, sample))
                                    mono += sample;
                            }
                            mono /= channels;
                        }
                        g_audioHistory[g_audioWrite] = static_cast<float>(mono);
                        g_audioWrite = (g_audioWrite + 1) % kAudioHistorySize;
                        if (g_audioSamplesWritten < kAudioHistorySize) ++g_audioSamplesWritten;
                    }
                    ReleaseSRWLockExclusive(&g_audioLock);
                }
            }
            HRESULT releaseHr = capture->ReleaseBuffer(frames);
            if (FAILED(releaseHr)) { running = false; break; }
        }
    }
    client->Stop();
    g_audioActive.store(false);
    capture.Reset();
    client.Reset();
    endpoint.Reset();
    enumerator.Reset();
    CloseHandle(sampleEvent);
    if (SUCCEEDED(co)) CoUninitialize();
    Wh_Log(L"Luks Fountain: WASAPI capture stopped");
    return 0;
}

void StartAudioCapture() {
    if (g_audioThread) return;
    g_audioStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_audioStop) {
        Wh_Log(L"Luks Fountain: cannot create audio stop event");
        return;
    }
    g_audioThread = CreateThread(nullptr, 0, AudioCaptureThread, nullptr, 0, nullptr);
    if (!g_audioThread) {
        Wh_Log(L"Luks Fountain: cannot start audio capture thread");
        CloseHandle(g_audioStop);
        g_audioStop = nullptr;
    }
}

void StopAudioCapture() {
    if (g_audioStop) SetEvent(g_audioStop);
    if (g_audioThread) {
        WaitForSingleObject(g_audioThread, INFINITE);
        CloseHandle(g_audioThread);
        g_audioThread = nullptr;
    }
    if (g_audioStop) {
        CloseHandle(g_audioStop);
        g_audioStop = nullptr;
    }
    g_audioActive.store(false);
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_taskbarCreated && m == g_taskbarCreated) {
        PostMessageW(h, kAttach, 0, 0);
        return 0;
    }
    switch (m) {
    case kAttach:
        g_attached = Attach(h);
        if (g_attached && !g_rendererReady) InitializeRenderer(h);
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        PostMessageW(h, kAttach, 0, 0);
        return 0;
    case WM_SIZE:
        if (g_rendererReady) ResizeRenderer();
        return 0;
    case WM_TIMER:
        if (w == kRenderTimer) RenderAudioHistory();
        return 0;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        StopAudioCapture();
        ShutdownRenderer();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI HostThread(void*) {
    g_threadId = GetCurrentThreadId();
    MSG initial{};
    PeekMessageW(&initial, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClass;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        SetEvent(g_ready);
        if (SUCCEEDED(comResult)) CoUninitialize();
        return 1;
    }
    g_window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
        WS_EX_TRANSPARENT | WS_EX_LAYERED, kClass, L"Luks Fountain", WS_POPUP,
        0, 0, 1, 1, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_window) {
        SetEvent(g_ready);
        UnregisterClassW(kClass, wc.hInstance);
        if (SUCCEEDED(comResult)) CoUninitialize();
        return 1;
    }
    SetLayeredWindowAttributes(g_window, 0, 255, LWA_ALPHA);

    for (int i = 0; i < 10 && !g_attached; ++i) {
        g_attached = Attach(g_window);
        if (!g_attached) Sleep(250);
    }
    if (g_attached) {
        InitializeRenderer(g_window);
        StartAudioCapture();
    }
    SetEvent(g_ready);

    if (!g_attached) {
        DestroyWindow(g_window);
        g_window = nullptr;
        UnregisterClassW(kClass, wc.hInstance);
        if (SUCCEEDED(comResult)) CoUninitialize();
        return 1;
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_window && IsWindow(g_window)) DestroyWindow(g_window);
    g_window = nullptr;
    UnregisterClassW(kClass, wc.hInstance);
    if (SUCCEEDED(comResult)) CoUninitialize();
    return 0;
}
}

BOOL Wh_ModInit() {
    g_attached = false;
    g_rendererReady = false;
    g_threadId = 0;
    g_ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_ready) return FALSE;
    g_thread = CreateThread(nullptr, 0, HostThread, nullptr, 0, nullptr);
    if (!g_thread) {
        CloseHandle(g_ready);
        g_ready = nullptr;
        return FALSE;
    }

    DWORD wait = WaitForSingleObject(g_ready, 5000);
    CloseHandle(g_ready);
    g_ready = nullptr;
    if (wait != WAIT_OBJECT_0 || !g_attached) {
        if (g_window && IsWindow(g_window)) PostMessageW(g_window, WM_CLOSE, 0, 0);
        else if (g_threadId) PostThreadMessageW(g_threadId, WM_QUIT, 0, 0);
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
        g_thread = nullptr;
        return FALSE;
    }
    Wh_Log(L"Luks Fountain 0.5.0 initialized; renderer=%s, audio=%s",
        g_rendererReady ? L"ready" : L"unavailable",
        g_audioActive.load() ? L"capturing" : L"unavailable");
    return TRUE;
}

void Wh_ModUninit() {
    if (g_window && IsWindow(g_window)) PostMessageW(g_window, WM_CLOSE, 0, 0);
    else if (g_threadId) PostThreadMessageW(g_threadId, WM_QUIT, 0, 0);
    if (g_thread) {
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    g_window = nullptr;
    g_threadId = 0;
    Wh_Log(L"Luks Fountain 0.5.0 unloaded");
}
