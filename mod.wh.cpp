// ==WindhawkMod==
// @id              luks-fountain
// @name            Luks Fountain
// @description     Desktop audio visualizer behind desktop icons
// @version         0.3.0
// @author          SleepingLuks
// @include         explorer.exe
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
SNAPSHOT 0.3.0: DirectComposition + Direct2D test renderer.
The visible red bars are a static renderer test pattern, NOT audio data.
WASAPI capture and FFT are not implemented in this snapshot.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <d2d1_1.h>
#include <dcomp.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <cmath>

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dcomp.lib")

using Microsoft::WRL::ComPtr;

namespace {
constexpr wchar_t kClass[] = L"LuksFountainHost030";
constexpr UINT kSpawnWorker = 0x052C, kAttach = WM_APP + 41;
constexpr UINT_PTR kRenderTimer = 1;

struct Layer { HWND progman{}, worker{}, defView{}; bool raised{}; };
struct EnumData { HWND worker{}, defView{}; };

HANDLE g_thread{}, g_ready{};
HWND g_window{};
DWORD g_threadId{}, g_taskbarCreated{};
bool g_attached{}, g_rendererReady{};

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
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            &g_d3d, &featureLevel, &g_d3dContext);
    }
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
        ComPtr<ID2D1Factory1> d2dFactory;
        hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
            IID_PPV_ARGS(&d2dFactory));
        if (FAILED(hr)) goto fail;
        hr = D2D1CreateDevice(g_dxgi.Get(), &g_d2dDevice);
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

void RenderTestPattern() {
    if (!g_rendererReady || !g_d2dContext || !g_swapChain) return;
    const D2D1_SIZE_F size = g_d2dContext->GetSize();
    if (size.width < 2.0f || size.height < 2.0f) return;

    g_d2dContext->BeginDraw();
    g_d2dContext->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    const float count = 56.0f;
    const float barWidth = (size.width * 0.56f) / count * 0.58f;
    const float step = (size.width * 0.56f) / count;
    const float baseline = size.height * 0.88f;
    for (int i = 0; i < static_cast<int>(count); ++i) {
        const float wave = 0.5f + 0.5f * std::sin(i * 0.31f);
        const float envelope = 0.25f + 0.75f *
            (0.5f + 0.5f * std::sin(i * 0.105f + 0.7f));
        const float barHeight = size.height * (0.025f + 0.16f * wave * envelope);
        const float x = size.width * 0.22f + i * step;
        g_d2dContext->FillRectangle(
            D2D1::RectF(x, baseline - barHeight, x + barWidth, baseline),
            g_barBrush.Get());
    }
    g_d2dContext->DrawLine(D2D1::Point2F(size.width * 0.22f, baseline + 3.0f),
        D2D1::Point2F(size.width * 0.78f, baseline + 3.0f),
        g_barBrush.Get(), 1.5f);

    HRESULT hr = g_d2dContext->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        ReleaseTargetBitmap();
        if (!CreateTargetBitmap()) {
            Wh_Log(L"Luks Fountain: Direct2D target recreation failed");
            ShutdownRenderer();
            return;
        }
    } else if (FAILED(hr)) {
        Wh_Log(L"Luks Fountain: Direct2D drawing failed (0x%08X)",
            static_cast<unsigned>(hr));
        ShutdownRenderer();
        return;
    }

    hr = g_swapChain->Present(1, 0);
    if (FAILED(hr)) {
        Wh_Log(L"Luks Fountain: swap-chain present failed (0x%08X)",
            static_cast<unsigned>(hr));
        ShutdownRenderer();
        return;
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
        if (w == kRenderTimer) RenderTestPattern();
        return 0;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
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
    if (g_attached) InitializeRenderer(g_window);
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
    Wh_Log(L"Luks Fountain 0.3.0 initialized; renderer=%s",
        g_rendererReady ? L"ready" : L"unavailable");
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
    Wh_Log(L"Luks Fountain 0.3.0 unloaded");
}
