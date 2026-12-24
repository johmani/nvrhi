#define NVRHI_IMPLEMENTATION
#include "nvrhi.h"
#include <d3dcompiler.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "d3dcompiler.lib")

static const char* c_Shader = R"(
static const float2 c_Pos[3] = { float2(0.0, 0.6), float2(0.6, -0.6), float2(-0.6, -0.6) };
static const float3 c_Col[3] = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

struct VSOut
{
    float4 pos : SV_Position;
    float3 col : COLOR;
};

VSOut vs(uint id : SV_VertexID)
{
    VSOut o;
    o.pos = float4(c_Pos[id], 0, 1);
    o.col = c_Col[id];
    return o;
}

float4 ps(VSOut i) : SV_Target
{
    return float4(i.col, 1);
}
)";



struct Log : nvrhi::IMessageCallback
{
    void message(nvrhi::MessageSeverity severity, const char* text) override
    {
        OutputDebugStringA(text);
        OutputDebugStringA("\n");
    }
};

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int)
{
    const int W = 1280;
    const int H = 720;
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorA(nullptr, (LPCSTR)IDC_ARROW);
    wc.lpszClassName = "nvrhi_triangle";
    RegisterClassA(&wc);

    RECT rc = { 0, 0, W, H };
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowA(wc.lpszClassName, "nvrhi triangle", style, CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, SW_SHOW);

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width = W;
    sd.BufferDesc.Height = H;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.OutputWindow = hwnd;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    IDXGISwapChain* swap = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &sd, &swap, &device, nullptr, &ctx)))
        return 1;

    Log log;
    nvrhi::d3d11::DeviceDesc dd;
    dd.messageCallback = &log;
    dd.context = ctx;
    nvrhi::DeviceHandle dev = nvrhi::d3d11::createDevice(dd);

    ID3D11Texture2D* bb = nullptr;
    swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);

    nvrhi::TextureDesc td;
    td.width = W;
    td.height = H;
    td.format = nvrhi::Format::RGBA8_UNORM;
    td.isRenderTarget = true;
    td.debugName = "backbuffer";
    nvrhi::TextureHandle tex = nvrhi::createHandleForNativeTexture(dev, nvrhi::ObjectTypes::D3D11_Resource, nvrhi::Object(bb), td);
    bb->Release();

    nvrhi::FramebufferDesc fd = {
        .colorAttachments = { {.texture = tex.Get() } }
    };

    nvrhi::FramebufferHandle fb = nvrhi::createFramebuffer(dev, fd);

    const char* entries[2] = { "vs", "ps" };
    const char* targets[2] = { "vs_5_0", "ps_5_0" };
    const nvrhi::ShaderType types[2] = { nvrhi::ShaderType::Vertex, nvrhi::ShaderType::Pixel };
    nvrhi::ShaderHandle shaders[2];
    for (int i = 0; i < 2; i++)
    {
        ID3DBlob* code = nullptr;
        ID3DBlob* err = nullptr;
        if (FAILED(D3DCompile(c_Shader, strlen(c_Shader), nullptr, nullptr, nullptr, entries[i], targets[i], 0, 0, &code, &err)))
        {
            MessageBoxA(hwnd, err ? (const char*)err->GetBufferPointer() : "shader compile failed", "shader", MB_OK);
            return 1;
        }

        nvrhi::ShaderDesc shd;
        shd.shaderType = types[i];
        shd.debugName = entries[i];
        shaders[i] = nvrhi::createShader(dev, shd, code->GetBufferPointer(), code->GetBufferSize());
        code->Release();
    }

    nvrhi::GraphicsPipelineDesc pd = {
        .VS = shaders[0],
        .PS = shaders[1],
        .renderState = {
            .depthStencilState = {
                .depthTestEnable = false,
                .depthWriteEnable = false
            },
            .rasterState = {
                .cullMode = nvrhi::RasterCullMode::None
            },
        }
    };
    const nvrhi::FramebufferInfoEx& fbInfo = nvrhi::getFramebufferInfo(fb);
    nvrhi::GraphicsPipelineHandle pso = nvrhi::createGraphicsPipeline(dev, pd, fbInfo);

    nvrhi::GraphicsState gs = {
        .pipeline = pso,
        .framebuffer = fb,
        .viewport = {
            .viewports = { nvrhi::Viewport((float)W, (float)H) },
            .scissorRects = { nvrhi::Rect(W, H) }
        }
    };

    nvrhi::DrawArguments da = {
        .vertexCount = 3,
    };
    nvrhi::CommandListHandle cl = nvrhi::createCommandList(dev);

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    int frames = 0;

    MSG msg = {};
    while (msg.message != WM_QUIT)
    {
        if (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
            continue;
        }

        nvrhi::open(cl);
        nvrhi::clearTextureFloat(cl, tex.Get(), nvrhi::AllSubresources, nvrhi::Color(0.08f, 0.08f, 0.12f, 1.f));
        nvrhi::setGraphicsState(cl, gs);
        nvrhi::draw(cl, da);
        nvrhi::close(cl);
        nvrhi::executeCommandList(dev, cl.Get());

        swap->Present(1, 0);

        // fps / ms in the title, twice a second
        frames++;
        QueryPerformanceCounter(&now);
        const LONGLONG ticks = now.QuadPart - last.QuadPart;
        if (ticks >= freq.QuadPart / 2)
        {
            const int fps = (int)((frames * freq.QuadPart + ticks / 2) / ticks);
            const int us = (int)(ticks * 1000000 / (freq.QuadPart * frames));
            char title[64];
            wsprintfA(title, "nvrhi triangle - %d fps, %d.%02d ms", fps, us / 1000, us % 1000 / 10);
            SetWindowTextA(hwnd, title);
            frames = 0;
            last = now;
        }
    }

    return 0;
}
