#define NVRHI_IMPLEMENTATION
#include "nvrhi.h"
#include <d3dcompiler.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "d3dcompiler.lib")

static const char* c_Shader = R"(
cbuffer Constants : register(b0)
{
    row_major float4x4 mvp;
    row_major float4x4 world;
    float4 lightDir;
};

Texture2D g_Texture : register(t0);
SamplerState g_Sampler : register(s0);

struct VSIn
{
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float2 uv  : TEXCOORD;
};

struct VSOut
{
    float4 pos : SV_Position;
    float3 nrm : NORMAL;
    float2 uv  : TEXCOORD;
};

VSOut vs(VSIn i)
{
    VSOut o;
    o.pos = mul(float4(i.pos, 1), mvp);
    o.nrm = mul(i.nrm, (float3x3)world);
    o.uv = i.uv;
    return o;
}

float4 ps(VSOut i) : SV_Target
{
    float3 n = normalize(i.nrm);
    float3 l = normalize(-lightDir.xyz);
    float light = 0.25 + 0.75 * saturate(dot(n, l));
    float3 color = g_Texture.Sample(g_Sampler, i.uv).rgb;
    return float4(color * light, 1);
}
)";

struct Vertex
{
    float pos[3];
    float nrm[3];
    float uv[2];
};

struct Constants
{
    float mvp[16];
    float world[16];
    float lightDir[4];
};

struct Log : nvrhi::IMessageCallback
{
    void message(nvrhi::MessageSeverity severity, const char* text) override
    {
        OutputDebugStringA(text);
        OutputDebugStringA("\n");
    }
};

// ------------------------------------------------------------------------------------
// math: row-major matrices, row vectors (v * M), left handed
// ------------------------------------------------------------------------------------
static void Multiply(const float* a, const float* b, float* out)
{
    for (int r = 0; r < 4; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            float sum = 0.f;
            for (int k = 0; k < 4; k++)
                sum += a[r * 4 + k] * b[k * 4 + c];
            out[r * 4 + c] = sum;
        }
    }
}

static void Identity(float* out)
{
    memset(out, 0, sizeof(float) * 16);
    out[0] = out[5] = out[10] = out[15] = 1.f;
}

static void RotationY(float a, float* out)
{
    const float s = sinf(a);
    const float c = cosf(a);
    Identity(out);
    out[0] = c;
    out[2] = -s;
    out[8] = s;
    out[10] = c;
}

static void RotationX(float a, float* out)
{
    const float s = sinf(a);
    const float c = cosf(a);
    Identity(out);
    out[5] = c;
    out[6] = s;
    out[9] = -s;
    out[10] = c;
}

static void Translation(float x, float y, float z, float* out)
{
    Identity(out);
    out[12] = x;
    out[13] = y;
    out[14] = z;
}

static void Perspective(float fovY, float aspect, float zn, float zf, float* out)
{
    const float ys = 1.f / tanf(fovY * 0.5f);
    const float xs = ys / aspect;
    memset(out, 0, sizeof(float) * 16);
    out[0] = xs;
    out[5] = ys;
    out[10] = zf / (zf - zn);
    out[11] = 1.f;
    out[14] = -zn * zf / (zf - zn);
}


// ------------------------------------------------------------------------------------
// geometry and texture data
// ------------------------------------------------------------------------------------
static const int c_VertexCount = 24;
static const int c_IndexCount = 36;
static const int c_TexSize = 256;

static void BuildCube(Vertex* vertices, uint32_t* indices)
{
    // normal, u axis, v axis
    const float faces[6][9] = {
        {  1, 0, 0,   0, 0,-1,   0, 1, 0 },
        { -1, 0, 0,   0, 0, 1,   0, 1, 0 },
        {  0, 1, 0,   1, 0, 0,   0, 0,-1 },
        {  0,-1, 0,   1, 0, 0,   0, 0, 1 },
        {  0, 0, 1,   1, 0, 0,   0, 1, 0 },
        {  0, 0,-1,  -1, 0, 0,   0, 1, 0 },
    };
    const float cornerU[4] = { -1.f, 1.f, 1.f, -1.f };
    const float cornerV[4] = { -1.f, -1.f, 1.f, 1.f };

    for (int f = 0; f < 6; f++)
    {
        const float* n = &faces[f][0];
        const float* u = &faces[f][3];
        const float* v = &faces[f][6];
        const uint32_t base = (uint32_t)(f * 4);

        for (int c = 0; c < 4; c++)
        {
            Vertex vert;
            for (int k = 0; k < 3; k++)
            {
                vert.pos[k] = n[k] + u[k] * cornerU[c] + v[k] * cornerV[c];
                vert.nrm[k] = n[k];
            }
            vert.uv[0] = (cornerU[c] + 1.f) * 0.5f;
            vert.uv[1] = (1.f - cornerV[c]) * 0.5f;
            vertices[base + c] = vert;
        }

        const uint32_t quad[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++)
            indices[f * 6 + i] = base + quad[i];
    }
}

static void FillChecker(uint32_t* pixels, int size, int cells)
{
    const uint32_t colorA = 0xFF2E8CF0; // orange (ABGR)
    const uint32_t colorB = 0xFF3A2A24; // dark blue-grey
    const uint32_t line = 0xFFE8E8E8;
    const int cell = size / cells;

    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            const bool odd = ((x / cell) + (y / cell)) & 1;
            const bool edge = (x % cell) < 2 || (y % cell) < 2;
            pixels[(size_t)y * size + x] = edge ? line : (odd ? colorA : colorB);
        }
    }
}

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
    wc.lpszClassName = "nvrhi_cube";
    RegisterClassA(&wc);

    RECT rc = { 0, 0, W, H };
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowA(wc.lpszClassName, "nvrhi cube", style, CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, SW_SHOW);

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferDesc.Width = W;
    scd.BufferDesc.Height = H;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.OutputWindow = hwnd;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    IDXGISwapChain* swap = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    const HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &scd, &swap, &device, nullptr, &ctx);
    if (FAILED(hr))
        return 1;

    Log log;
    nvrhi::d3d11::DeviceDesc dd;
    dd.messageCallback = &log;
    dd.context = ctx;
    nvrhi::DeviceHandle dev = nvrhi::d3d11::createDevice(dd);

    // ---- render targets ----
    ID3D11Texture2D* bb = nullptr;
    swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);

    nvrhi::TextureDesc td;
    td.width = W;
    td.height = H;
    td.format = nvrhi::Format::RGBA8_UNORM;
    td.isRenderTarget = true;
    td.debugName = "backbuffer";
    const nvrhi::Object bbObject(bb);
    nvrhi::TextureHandle tex = nvrhi::createHandleForNativeTexture(dev, nvrhi::ObjectTypes::D3D11_Resource, bbObject, td);
    bb->Release();

    nvrhi::TextureDesc dtd;
    dtd.width = W;
    dtd.height = H;
    dtd.format = nvrhi::Format::D24S8;
    dtd.isRenderTarget = true;
    dtd.isShaderResource = false;
    dtd.initialState = nvrhi::ResourceStates::DepthWrite;
    dtd.keepInitialState = true;
    dtd.debugName = "depth";
    nvrhi::TextureHandle depth = nvrhi::createTexture(dev, dtd);
    if (!depth)
    {
        MessageBoxA(hwnd, "Could not create the depth texture, see the debugger output", "nvrhi cube", MB_OK);
        return 1;
    }

    nvrhi::FramebufferDesc fd = {
        .colorAttachments = { { .texture = tex.Get() } },
        .depthAttachment = { .texture = depth.Get() }
    };
    nvrhi::FramebufferHandle fb = nvrhi::createFramebuffer(dev, fd);

    // ---- mesh ----
    Vertex vertices[c_VertexCount];
    uint32_t indices[c_IndexCount];
    BuildCube(vertices, indices);

    nvrhi::BufferDesc vbd;
    vbd.byteSize = sizeof(vertices);
    vbd.isVertexBuffer = true;
    vbd.initialState = nvrhi::ResourceStates::VertexBuffer;
    vbd.keepInitialState = true;
    vbd.debugName = "cube vertices";
    nvrhi::BufferHandle vb = nvrhi::createBuffer(dev, vbd);

    nvrhi::BufferDesc ibd;
    ibd.byteSize = sizeof(indices);
    ibd.isIndexBuffer = true;
    ibd.initialState = nvrhi::ResourceStates::IndexBuffer;
    ibd.keepInitialState = true;
    ibd.debugName = "cube indices";
    nvrhi::BufferHandle ib = nvrhi::createBuffer(dev, ibd);

    // ---- constant buffer, updated every frame ----
    nvrhi::BufferDesc cbd;
    cbd.byteSize = sizeof(Constants);
    cbd.isConstantBuffer = true;
    cbd.isVolatile = true;
    cbd.maxVersions = 16;
    cbd.debugName = "constants";
    nvrhi::BufferHandle cb = nvrhi::createBuffer(dev, cbd);

    // ---- procedural texture and sampler ----
    const int texSize = c_TexSize;
    static uint32_t pixels[c_TexSize * c_TexSize];
    FillChecker(pixels, texSize, 8);

    nvrhi::TextureDesc ctd;
    ctd.width = texSize;
    ctd.height = texSize;
    ctd.format = nvrhi::Format::RGBA8_UNORM;
    ctd.initialState = nvrhi::ResourceStates::ShaderResource;
    ctd.keepInitialState = true;
    ctd.debugName = "checker";
    nvrhi::TextureHandle checker = nvrhi::createTexture(dev, ctd);

    nvrhi::SamplerDesc smd;
    smd.minFilter = smd.magFilter = smd.mipFilter = true;
    smd.addressU = smd.addressV = smd.addressW = nvrhi::SamplerAddressMode::Wrap;
    nvrhi::SamplerHandle sampler = nvrhi::createSampler(dev, smd);

    // ---- upload everything once ----
    nvrhi::CommandListHandle cl = nvrhi::createCommandList(dev);
    nvrhi::open(cl);
    nvrhi::writeBuffer(cl, vb.Get(), vertices, vbd.byteSize);
    nvrhi::writeBuffer(cl, ib.Get(), indices, ibd.byteSize);
    nvrhi::writeTexture(cl, checker.Get(), 0, 0, pixels, texSize * sizeof(uint32_t));
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());

    // ---- shaders ----
    const char* entries[2] = { "vs", "ps" };
    const char* targets[2] = { "vs_5_0", "ps_5_0" };
    const nvrhi::ShaderType types[2] = { nvrhi::ShaderType::Vertex, nvrhi::ShaderType::Pixel };
    const size_t shaderLength = strlen(c_Shader);
    nvrhi::ShaderHandle shaders[2];
    for (int i = 0; i < 2; i++)
    {
        ID3DBlob* code = nullptr;
        ID3DBlob* err = nullptr;
        const HRESULT shr = D3DCompile(c_Shader, shaderLength, nullptr, nullptr, nullptr, entries[i], targets[i], 0, 0, &code, &err);
        if (FAILED(shr))
        {
            const char* message = "shader compile failed";
            if (err)
                message = (const char*)err->GetBufferPointer();
            MessageBoxA(hwnd, message, "shader", MB_OK);
            return 1;
        }

        const void* bytecode = code->GetBufferPointer();
        const size_t bytecodeSize = code->GetBufferSize();
        nvrhi::ShaderDesc shd;
        shd.shaderType = types[i];
        shd.debugName = entries[i];
        shaders[i] = nvrhi::createShader(dev, shd, bytecode, bytecodeSize);
        code->Release();
    }

    // ---- input layout: position, normal, uv ----
    const char* semantics[3] = { "POSITION", "NORMAL", "TEXCOORD" };
    const nvrhi::Format formats[3] = { nvrhi::Format::RGB32_FLOAT, nvrhi::Format::RGB32_FLOAT, nvrhi::Format::RG32_FLOAT };
    const uint32_t offsets[3] = { 0, 12, 24 };
    nvrhi::VertexAttributeDesc attribs[3];
    for (int i = 0; i < 3; i++)
    {
        attribs[i].name = semantics[i];
        attribs[i].format = formats[i];
        attribs[i].offset = offsets[i];
        attribs[i].elementStride = sizeof(Vertex);
    }
    nvrhi::InputLayoutHandle layout = nvrhi::createInputLayout(dev, attribs, 3, shaders[0].Get());

    // ---- bindings: constant buffer b0, texture t0, sampler s0 ----
    nvrhi::BindingLayoutDesc bld = {
        .visibility = nvrhi::ShaderType::All,
        .bindings = {
            nvrhi::BindingLayoutItem::VolatileConstantBuffer(0),
            nvrhi::BindingLayoutItem::Texture_SRV(0),
            nvrhi::BindingLayoutItem::Sampler(0)
        }
    };
    nvrhi::BindingLayoutHandle bindingLayout = nvrhi::createBindingLayout(dev, bld);

    nvrhi::BindingSetDesc bsd = {
        .bindings = {
            nvrhi::BindingSetItem::ConstantBuffer(0, cb.Get()),
            nvrhi::BindingSetItem::Texture_SRV(0, checker.Get()),
            nvrhi::BindingSetItem::Sampler(0, sampler.Get())
        }
    };
    nvrhi::BindingSetHandle bindingSet = nvrhi::createBindingSet(dev, bsd, bindingLayout.Get());

    // ---- pipeline ----
    nvrhi::GraphicsPipelineDesc pd;
    pd.inputLayout = layout;
    pd.VS = shaders[0];
    pd.PS = shaders[1];
    pd.bindingLayouts = { bindingLayout };
    pd.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    pd.renderState.depthStencilState.depthTestEnable = true;
    pd.renderState.depthStencilState.depthWriteEnable = true;
    pd.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
    const nvrhi::FramebufferInfoEx fbInfo = nvrhi::getFramebufferInfo(fb);
    nvrhi::GraphicsPipelineHandle pso = nvrhi::createGraphicsPipeline(dev, pd, fbInfo);

    nvrhi::GraphicsState gs = {
        .pipeline = pso.Get(),
        .framebuffer = fb.Get(),
        .bindings = { bindingSet.Get() },
        .vertexBuffers = { { .buffer = vb.Get(), .slot = 0, .offset = 0 } },
        .indexBuffer = { .buffer = ib.Get(), .format = nvrhi::Format::R32_UINT, .offset = 0 }
    };
    gs.viewport.addViewportAndScissorRect(nvrhi::Viewport((float)W, (float)H));

    nvrhi::DrawArguments da;
    da.vertexCount = c_IndexCount;

    float proj[16];
    Perspective(1.0f, (float)W / (float)H, 0.1f, 100.f, proj);

    const nvrhi::Color clearColor(0.08f, 0.08f, 0.12f, 1.f);
    const ULONGLONG startTime = GetTickCount64();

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

        const float t = (float)(GetTickCount64() - startTime) * 0.001f;

        float rotY[16];
        float rotX[16];
        float move[16];
        float tmp[16];
        Constants constants;
        RotationY(t, rotY);
        RotationX(t * 0.6f, rotX);
        Translation(0.f, 0.f, 5.f, move);
        Multiply(rotY, rotX, tmp);
        Multiply(tmp, move, constants.world);
        Multiply(constants.world, proj, constants.mvp);
        constants.lightDir[0] = 0.3f;
        constants.lightDir[1] = -0.6f;
        constants.lightDir[2] = 0.7f;
        constants.lightDir[3] = 0.f;

        nvrhi::open(cl);
        nvrhi::writeBuffer(cl, cb.Get(), &constants, sizeof(constants));
        nvrhi::clearTextureFloat(cl, tex.Get(), nvrhi::AllSubresources, clearColor);
        nvrhi::clearDepthStencilTexture(cl, depth.Get(), nvrhi::AllSubresources, true, 1.f, false, 0);
        nvrhi::setGraphicsState(cl, gs);
        nvrhi::drawIndexed(cl, da);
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
            wsprintfA(title, "nvrhi cube - %d fps, %d.%02d ms", fps, us / 1000, us % 1000 / 10);
            SetWindowTextA(hwnd, title);
            frames = 0;
            last = now;
        }
    }

    return 0;
}
