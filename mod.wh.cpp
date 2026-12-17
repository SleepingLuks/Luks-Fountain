// ==WindhawkMod==
// @id              luks-fountain
// @name            Luks Fountain
// @description     Desktop audio visualizer behind desktop icons
// @version         0.2.0
// @author          SleepingLuks
// @include         explorer.exe
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
SNAPSHOT 0.2.0: desktop host-window lifecycle and shell-topology detection.
This is an empty host-window stage only. Rendering and audio capture are not
implemented yet. Current Windows 11 raised-desktop builds need
DirectComposition for visible pixels; ordinary GDI painting is insufficient.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

namespace {
constexpr wchar_t kClass[] = L"LuksFountainHost020";
constexpr UINT kSpawnWorker = 0x052C, kAttach = WM_APP + 41;
struct Layer { HWND progman{}, worker{}, defView{}; bool raised{}; };
struct EnumData { HWND worker{}, defView{}; };
HANDLE g_thread{}, g_ready{};
HWND g_window{};
DWORD g_threadId{}, g_taskbarCreated{};
bool g_attached{};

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
        SMTO_ABORTIFHUNG, 1000, &ignored);
    l.raised = (GetWindowLongPtrW(l.progman, GWL_EXSTYLE) &
        WS_EX_NOREDIRECTIONBITMAP) != 0;
    if (l.raised) {
        l.defView = FindWindowExW(l.progman, nullptr, L"SHELLDLL_DefView", nullptr);
        l.worker = FindWindowExW(l.progman, nullptr, L"WorkerW", nullptr);
        return l.defView != nullptr;
    }
    EnumData d{};
    EnumWindows(FindIconHost, reinterpret_cast<LPARAM>(&d));
    l.defView = d.defView; l.worker = d.worker;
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
        { GetSystemMetrics(SM_XVIRTUALSCREEN)+GetSystemMetrics(SM_CXVIRTUALSCREEN),
          GetSystemMetrics(SM_YVIRTUALSCREEN)+GetSystemMetrics(SM_CYVIRTUALSCREEN) }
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

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_taskbarCreated && m == g_taskbarCreated) {
        PostMessageW(h, kAttach, 0, 0); return 0;
    }
    switch (m) {
    case kAttach: g_attached = Attach(h); return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE: PostMessageW(h, kAttach, 0, 0); return 0;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,m,w,l);
}

DWORD WINAPI HostThread(void*) {
    g_threadId = GetCurrentThreadId();
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSEXW wc{}; wc.cbSize=sizeof(wc); wc.lpfnWndProc=WndProc;
    wc.hInstance=GetModuleHandleW(nullptr); wc.lpszClassName=kClass;
    if (!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) {
        SetEvent(g_ready); return 1;
    }
    g_window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|
        WS_EX_TRANSPARENT|WS_EX_LAYERED,kClass,L"Luks Fountain",WS_POPUP,
        0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if (!g_window) { SetEvent(g_ready); return 1; }
    SetLayeredWindowAttributes(g_window,0,255,LWA_ALPHA);
    for (int i=0;i<10 && !g_attached;i++) {
        g_attached=Attach(g_window);
        if (!g_attached) Sleep(250);
    }
    SetEvent(g_ready);
    if (!g_attached) {
        DestroyWindow(g_window); g_window=nullptr;
        UnregisterClassW(kClass,wc.hInstance); return 1;
    }
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    if (g_window && IsWindow(g_window)) DestroyWindow(g_window);
    g_window=nullptr; UnregisterClassW(kClass,wc.hInstance);
    return 0;
}
}

BOOL Wh_ModInit() {
    g_attached=false; g_threadId=0;
    g_ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if (!g_ready) return FALSE;
    g_thread=CreateThread(nullptr,0,HostThread,nullptr,0,nullptr);
    if (!g_thread) { CloseHandle(g_ready); g_ready=nullptr; return FALSE; }
    DWORD wait=WaitForSingleObject(g_ready,5000);
    CloseHandle(g_ready); g_ready=nullptr;
    if (wait!=WAIT_OBJECT_0 || !g_attached) {
        if (g_threadId) PostThreadMessageW(g_threadId,WM_QUIT,0,0);
        WaitForSingleObject(g_thread,INFINITE);
        CloseHandle(g_thread); g_thread=nullptr; return FALSE;
    }
    Wh_Log(L"Luks Fountain 0.2.0 initialized");
    return TRUE;
}

void Wh_ModUninit() {
    if (g_window && IsWindow(g_window)) PostMessageW(g_window,WM_CLOSE,0,0);
    else if (g_threadId) PostThreadMessageW(g_threadId,WM_QUIT,0,0);
    if (g_thread) {
        WaitForSingleObject(g_thread,INFINITE);
        CloseHandle(g_thread); g_thread=nullptr;
    }
    g_window=nullptr; g_threadId=0;
    Wh_Log(L"Luks Fountain 0.2.0 unloaded");
}
