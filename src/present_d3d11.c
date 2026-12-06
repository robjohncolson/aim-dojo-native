#include "present.h"

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>

#include <stdio.h>

static HWND g_hwnd;
static ID3D11Device *g_device;
static ID3D11DeviceContext *g_context;
static IDXGISwapChain1 *g_swap;
static ID3D11RenderTargetView *g_rtv;
static IDXGIFactory2 *g_factory;
static IDXGIAdapter *g_adapter;
static ID3D11Texture2D *g_back;
static ID3D11VertexShader *g_vs;
static ID3D11PixelShader *g_ps;
static ID3D11Buffer *g_cb;
static int g_shader_ok;
static int g_taps;
static int g_quit;

static void raise_window(HWND hwnd);
static void remember_keys_already_down(void);
static int compile_mark(void);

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

    if (compile_mark() != 0) {
        fprintf(stderr, "present_open: mark shader unavailable, using a solid clear\n");
    }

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

static const char *g_vs_src =
    "struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; };"
    "Out main(uint id : SV_VertexID) {"
    "  float2 p = float2((id << 1) & 2, id & 2);"
    "  Out o;"
    "  o.pos = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);"
    "  o.uv = p;"
    "  return o;"
    "}";

static const char *g_ps_src =
    "cbuffer CB : register(b0) { float lit; float taps; float aspect; float pad; };"
    "float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {"
    "  float2 c = uv - float2(0.5, 0.46);"
    "  c.x *= aspect;"
    "  float d = length(c);"
    "  float disc = 1.0 - smoothstep(0.09, 0.11, d);"
    "  float3 bg = float3(0.12, 0.14, 0.18);"
    "  float3 mark = lit > 0.5 ? float3(1.0, 0.95, 0.55) : float3(0.55, 0.75, 0.95);"
    "  float3 col = lerp(bg, mark, disc);"
    "  float row = step(0.86, uv.y) * step(uv.y, 0.94);"
    "  float x = uv.x * 64.0;"
    "  float idx = floor(x);"
    "  float gap = step(0.18, frac(x)) * step(frac(x), 0.82);"
    "  float on = step(idx, taps - 1.0);"
    "  float3 pip = on > 0.5 ? float3(0.95, 0.78, 0.25) : float3(0.22, 0.24, 0.28);"
    "  col = lerp(col, pip, row * gap);"
    "  return float4(col, 1.0);"
    "}";

static int compile_one(const char *src, const char *entry, const char *profile, ID3DBlob **blob)
{
    ID3DBlob *err = NULL;
    HRESULT hr;

    hr = D3DCompile(src, strlen(src), "mark", NULL, NULL, entry, profile, 0, 0, blob, &err);
    if (FAILED(hr)) {
        if (err != NULL) {
            fprintf(stderr, "%s\n", (const char *)ID3D10Blob_GetBufferPointer(err));
            ID3D10Blob_Release(err);
        }
        return 1;
    }
    if (err != NULL) {
        ID3D10Blob_Release(err);
    }
    return 0;
}

static int compile_mark(void)
{
    ID3DBlob *vs_blob = NULL;
    ID3DBlob *ps_blob = NULL;
    D3D11_BUFFER_DESC bd;
    HRESULT hr;

    g_shader_ok = 0;
    if (compile_one(g_vs_src, "main", "vs_5_0", &vs_blob) != 0) {
        return 1;
    }
    if (compile_one(g_ps_src, "main", "ps_5_0", &ps_blob) != 0) {
        ID3D10Blob_Release(vs_blob);
        return 1;
    }

    hr = ID3D11Device_CreateVertexShader(g_device,
                                         ID3D10Blob_GetBufferPointer(vs_blob),
                                         ID3D10Blob_GetBufferSize(vs_blob),
                                         NULL, &g_vs);
    if (SUCCEEDED(hr)) {
        hr = ID3D11Device_CreatePixelShader(g_device,
                                            ID3D10Blob_GetBufferPointer(ps_blob),
                                            ID3D10Blob_GetBufferSize(ps_blob),
                                            NULL, &g_ps);
    }
    ID3D10Blob_Release(vs_blob);
    ID3D10Blob_Release(ps_blob);
    if (FAILED(hr)) {
        fprintf(stderr, "present_open: CreateShader failed (0x%08lx)\n", (unsigned long)hr);
        return 1;
    }

    ZeroMemory(&bd, sizeof(bd));
    bd.ByteWidth = 16;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = ID3D11Device_CreateBuffer(g_device, &bd, NULL, &g_cb);
    if (FAILED(hr)) {
        fprintf(stderr, "present_open: constant buffer failed (0x%08lx)\n", (unsigned long)hr);
        return 1;
    }

    g_shader_ok = 1;
    return 0;
}

void present_taps(int count)
{
    if (count < 0) {
        count = 0;
    }
    if (count > 64) {
        count = 64;
    }
    g_taps = count;
}

int present_frame(float r, float g, float b)
{
    ID3D11Texture2D *back = NULL;
    D3D11_TEXTURE2D_DESC desc;
    D3D11_VIEWPORT vp;
    D3D11_MAPPED_SUBRESOURCE mapped;
    FLOAT color[4];
    float cb[4];
    HRESULT hr;

    if (g_context == NULL || g_swap == NULL) {
        fprintf(stderr, "present_frame: presenter is not open\n");
        return 1;
    }

    hr = IDXGISwapChain1_GetBuffer(g_swap, 0, &IID_ID3D11Texture2D, (void **)&back);
    if (FAILED(hr)) {
        fprintf(stderr, "present_frame: GetBuffer failed (0x%08lx)\n", (unsigned long)hr);
        return 1;
    }
    if (back != g_back) {
        if (g_rtv != NULL) {
            ID3D11RenderTargetView_Release(g_rtv);
            g_rtv = NULL;
        }
        if (g_back != NULL) {
            ID3D11Texture2D_Release(g_back);
        }
        g_back = back;
        hr = ID3D11Device_CreateRenderTargetView(g_device, (ID3D11Resource *)g_back,
                                                 NULL, &g_rtv);
        if (FAILED(hr)) {
            fprintf(stderr, "present_frame: CreateRenderTargetView failed (0x%08lx)\n",
                    (unsigned long)hr);
            return 1;
        }
    } else {
        ID3D11Texture2D_Release(back);
    }

    ID3D11Texture2D_GetDesc(g_back, &desc);
    ZeroMemory(&vp, sizeof(vp));
    vp.Width = (FLOAT)desc.Width;
    vp.Height = (FLOAT)desc.Height;
    vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(g_context, 1, &vp);

    if (g_shader_ok) {
        color[0] = 0.12f;
        color[1] = 0.14f;
        color[2] = 0.18f;
    } else {
        color[0] = r;
        color[1] = g;
        color[2] = b;
    }
    color[3] = 1.0f;

    ID3D11DeviceContext_OMSetRenderTargets(g_context, 1, &g_rtv, NULL);
    ID3D11DeviceContext_ClearRenderTargetView(g_context, g_rtv, color);

    if (g_shader_ok) {
        cb[0] = (r > 0.5f) ? 1.0f : 0.0f;
        cb[1] = (float)g_taps;
        cb[2] = desc.Height > 0 ? (float)desc.Width / (float)desc.Height : 1.0f;
        cb[3] = 0.0f;
        hr = ID3D11DeviceContext_Map(g_context, (ID3D11Resource *)g_cb, 0,
                                     D3D11_MAP_WRITE_DISCARD, 0, &mapped);
        if (SUCCEEDED(hr)) {
            memcpy(mapped.pData, cb, sizeof(cb));
            ID3D11DeviceContext_Unmap(g_context, (ID3D11Resource *)g_cb, 0);
            ID3D11DeviceContext_IASetInputLayout(g_context, NULL);
            ID3D11DeviceContext_IASetPrimitiveTopology(g_context,
                                                       D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ID3D11DeviceContext_VSSetShader(g_context, g_vs, NULL, 0);
            ID3D11DeviceContext_PSSetShader(g_context, g_ps, NULL, 0);
            ID3D11DeviceContext_PSSetConstantBuffers(g_context, 0, 1, &g_cb);
            ID3D11DeviceContext_Draw(g_context, 3, 0);
        }
    }

    (void)b;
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
    if (g_back != NULL) {
        ID3D11Texture2D_Release(g_back);
        g_back = NULL;
    }
    if (g_cb != NULL) {
        ID3D11Buffer_Release(g_cb);
        g_cb = NULL;
    }
    if (g_ps != NULL) {
        ID3D11PixelShader_Release(g_ps);
        g_ps = NULL;
    }
    if (g_vs != NULL) {
        ID3D11VertexShader_Release(g_vs);
        g_vs = NULL;
    }
    g_shader_ok = 0;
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
