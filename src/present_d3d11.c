#include "present.h"

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <dxgi1_2.h>

#include <stdio.h>

static HWND g_hwnd;
static ID3D11Device *g_device;
static ID3D11DeviceContext *g_context;
static IDXGISwapChain1 *g_swap;
static ID3D11RenderTargetView *g_rtv;
static IDXGIFactory2 *g_factory;
static IDXGIAdapter *g_adapter;
static int g_quit;

static void raise_window(HWND hwnd);
static void remember_keys_already_down(void);

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CLOSE:
        g_quit = 1;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_quit = 1;
        if (hwnd == g_hwnd) {
            g_hwnd = NULL;
        }
        return 0;
    case WM_PAINT:
        ValidateRect(hwnd, NULL);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int present_open(int width, int height)
{
    WNDCLASSEXW wc;
    RECT rc;
    DXGI_SWAP_CHAIN_DESC1 desc;
    IDXGIDevice *dxgi_device = NULL;
    ID3D11Texture2D *back_buffer = NULL;
    HINSTANCE instance;
    HRESULT hr = S_OK;
    const char *stage = "window";

    g_quit = 0;

    instance = GetModuleHandleW(NULL);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"AimSpikeD3D11Window";

    if (!RegisterClassExW(&wc)) {
        DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) {
            hr = HRESULT_FROM_WIN32(err);
            stage = "RegisterClassExW";
            goto fail;
        }
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = width;
    rc.bottom = height;
    if (!AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE)) {
        hr = HRESULT_FROM_WIN32(GetLastError());
        stage = "AdjustWindowRect";
        goto fail;
    }

    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"aim spike",
                             WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top,
                             NULL, NULL, instance, NULL);
    if (g_hwnd == NULL) {
        hr = HRESULT_FROM_WIN32(GetLastError());
        stage = "CreateWindowExW";
        goto fail;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    raise_window(g_hwnd);
    remember_keys_already_down();

    hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
                           NULL, 0, D3D11_SDK_VERSION,
                           &g_device, NULL, &g_context);
    if (FAILED(hr)) {
        stage = "D3D11CreateDevice";
        goto fail;
    }

    hr = ID3D11Device_QueryInterface(g_device, &IID_IDXGIDevice,
                                     (void **)&dxgi_device);
    if (FAILED(hr)) {
        stage = "ID3D11Device_QueryInterface(IDXGIDevice)";
        goto fail;
    }

    hr = IDXGIDevice_GetAdapter(dxgi_device, &g_adapter);
    if (FAILED(hr)) {
        stage = "IDXGIDevice_GetAdapter";
        goto fail;
    }

    hr = IDXGIAdapter_GetParent(g_adapter, &IID_IDXGIFactory2,
                                (void **)&g_factory);
    IDXGIDevice_Release(dxgi_device);
    dxgi_device = NULL;
    if (FAILED(hr)) {
        stage = "IDXGIAdapter_GetParent(IDXGIFactory2)";
        goto fail;
    }

    ZeroMemory(&desc, sizeof(desc));
    desc.Width = (UINT)width;
    desc.Height = (UINT)height;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.Stereo = FALSE;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    desc.Flags = 0;

    hr = IDXGIFactory2_CreateSwapChainForHwnd(g_factory,
                                             (IUnknown *)g_device,
                                             g_hwnd, &desc, NULL, NULL,
                                             &g_swap);
    if (FAILED(hr)) {
        stage = "IDXGIFactory2_CreateSwapChainForHwnd";
        goto fail;
    }

    hr = IDXGIFactory2_MakeWindowAssociation(g_factory, g_hwnd,
                                             DXGI_MWA_NO_ALT_ENTER);
    if (FAILED(hr)) {
        stage = "IDXGIFactory2_MakeWindowAssociation";
        goto fail;
    }

    hr = IDXGISwapChain1_GetBuffer(g_swap, 0, &IID_ID3D11Texture2D,
                                   (void **)&back_buffer);
    if (FAILED(hr)) {
        stage = "IDXGISwapChain1_GetBuffer";
        goto fail;
    }

    hr = ID3D11Device_CreateRenderTargetView(g_device,
                                             (ID3D11Resource *)back_buffer,
                                             NULL, &g_rtv);
    if (FAILED(hr)) {
        stage = "ID3D11Device_CreateRenderTargetView";
        goto fail;
    }

    ID3D11Texture2D_Release(back_buffer);
    back_buffer = NULL;

    return 0;

fail:
    fprintf(stderr, "present_open: %s failed (0x%08lx)\n",
            stage, (unsigned long)hr);
    if (back_buffer != NULL) {
        ID3D11Texture2D_Release(back_buffer);
    }
    if (dxgi_device != NULL) {
        IDXGIDevice_Release(dxgi_device);
    }
    present_close();
    return 1;
}

int present_frame(float r, float g, float b)
{
    FLOAT color[4];
    HRESULT hr;

    if (g_context == NULL || g_rtv == NULL || g_swap == NULL) {
        fprintf(stderr, "present_frame: presenter is not open\n");
        return 1;
    }

    color[0] = r;
    color[1] = g;
    color[2] = b;
    color[3] = 1.0f;

    ID3D11DeviceContext_OMSetRenderTargets(g_context, 1, &g_rtv, NULL);
    ID3D11DeviceContext_ClearRenderTargetView(g_context, g_rtv, color);

    hr = IDXGISwapChain1_Present(g_swap, 1, 0);
    if (FAILED(hr)) {
        fprintf(stderr, "present_frame: IDXGISwapChain1_Present failed (0x%08lx)\n",
                (unsigned long)hr);
        return 1;
    }

    return 0;
}

void present_close(void)
{
    if (g_rtv != NULL) {
        ID3D11RenderTargetView_Release(g_rtv);
        g_rtv = NULL;
    }
    if (g_swap != NULL) {
        IDXGISwapChain1_Release(g_swap);
        g_swap = NULL;
    }
    if (g_context != NULL) {
        ID3D11DeviceContext_Release(g_context);
        g_context = NULL;
    }
    if (g_device != NULL) {
        ID3D11Device_Release(g_device);
        g_device = NULL;
    }
    if (g_factory != NULL) {
        IDXGIFactory2_Release(g_factory);
        g_factory = NULL;
    }
    if (g_adapter != NULL) {
        IDXGIAdapter_Release(g_adapter);
        g_adapter = NULL;
    }
    if (g_hwnd != NULL) {
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
}

int present_quit(void)
{
    return g_quit ? 1 : 0;
}

static unsigned char g_held_at_open[256];
static unsigned char g_saw_release[256];
static int g_have_tap;
static long long g_last_tap;

static void raise_window(HWND hwnd)
{
    HWND foreground = GetForegroundWindow();
    DWORD foreground_thread = GetWindowThreadProcessId(foreground, NULL);
    DWORD this_thread = GetCurrentThreadId();
    BOOL attached = FALSE;

    if (foreground_thread != 0 && foreground_thread != this_thread) {
        attached = AttachThreadInput(foreground_thread, this_thread, TRUE);
    }
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    if (attached) {
        AttachThreadInput(foreground_thread, this_thread, FALSE);
    }
}

/* A key still held while the window opens (the Enter from the console)
   does not count until it is released. Later presses do. */
static void remember_keys_already_down(void)
{
    int vk;

    for (vk = 1; vk < 256; vk++) {
        g_held_at_open[vk] = (GetAsyncKeyState(vk) & 0x8000) ? 1 : 0;
        g_saw_release[vk] = g_held_at_open[vk] ? 0 : 1;
    }
}

static int key_counts(WPARAM vk, int is_down)
{
    if (vk <= 0 || vk >= 256) {
        return 0;
    }
    if (!is_down) {
        g_saw_release[vk] = 1;
        return 0;
    }
    if (g_held_at_open[vk] && !g_saw_release[vk]) {
        return 0;
    }
    return 1;
}

static int too_soon(const Clock *clock)
{
    long long now;

    if (clock == NULL || clock->freq <= 0) {
        return 0;
    }
    now = clock_now(clock);
    if (g_have_tap && (now - g_last_tap) < clock->freq / 10) {
        return 1;
    }
    g_last_tap = now;
    g_have_tap = 1;
    return 0;
}

static int take_tap(const Clock *clock, long long *key_tick, MSG *msg)
{
    if (too_soon(clock)) {
        if (msg != NULL) {
            TranslateMessage(msg);
            DispatchMessageW(msg);
        }
        return 0;
    }
    if (key_tick != NULL) {
        *key_tick = clock_now(clock);
    }
    if (msg != NULL) {
        TranslateMessage(msg);
        DispatchMessageW(msg);
    }
    return 1;
}

static int poll_console(const Clock *clock, long long *key_tick)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD waiting = 0;

    if (input == NULL || input == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!GetNumberOfConsoleInputEvents(input, &waiting)) {
        return 0;
    }
    while (waiting > 0) {
        INPUT_RECORD record;
        DWORD got = 0;
        WORD vk;
        int down;

        if (!ReadConsoleInputW(input, &record, 1, &got) || got != 1) {
            break;
        }
        waiting--;
        if (record.EventType != KEY_EVENT) {
            continue;
        }
        vk = record.Event.KeyEvent.wVirtualKeyCode;
        down = record.Event.KeyEvent.bKeyDown
            && record.Event.KeyEvent.wRepeatCount <= 1;
        if (!record.Event.KeyEvent.bKeyDown) {
            key_counts(vk, 0);
            continue;
        }
        if (!down || !key_counts(vk, 1)) {
            continue;
        }
        if (vk == VK_ESCAPE) {
            g_quit = 1;
            return 0;
        }
        if (take_tap(clock, key_tick, NULL)) {
            return 1;
        }
    }
    return 0;
}

int present_poll_key(const Clock *clock, long long *key_tick)
{
    MSG msg;

    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        int down;

        if (msg.message == WM_QUIT) {
            g_quit = 1;
            continue;
        }

        if (msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONDBLCLK) {
            if (take_tap(clock, key_tick, &msg)) {
                return 1;
            }
            continue;
        }

        if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
            key_counts(msg.wParam, 0);
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }

        down = (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN)
            && (msg.lParam & (1L << 30)) == 0;
        if (down && key_counts(msg.wParam, 1)) {
            if (msg.wParam == VK_ESCAPE) {
                g_quit = 1;
            } else if (take_tap(clock, key_tick, &msg)) {
                return 1;
            }
            continue;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return poll_console(clock, key_tick);
}
