// =============================================================================
// nvrhi r2  -  Deferred Renderer  (interesting scene)
// Single-file, self-contained
// =============================================================================

#define NVRHI_IMPLEMENTATION
#include "nvrhi.h"

#include "Embeded/dxbc/gbuffer_vs.bin.h"
#include "Embeded/dxbc/gbuffer_ps.bin.h"
#include "Embeded/dxbc/lighting_vs.bin.h"
#include "Embeded/dxbc/lighting_ps.bin.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")

// -----------------------------------------------------------------------------
// Math
// -----------------------------------------------------------------------------
static void Identity(float* m)
{
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.f;
}

static void Multiply(const float* a, const float* b, float* out)
{
    float t[16];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
        {
            float s = 0.f;
            for (int k = 0; k < 4; k++)
                s += a[r * 4 + k] * b[k * 4 + c];
            t[r * 4 + c] = s;
        }
    memcpy(out, t, 16 * sizeof(float));
}

static void Translation(float x, float y, float z, float* out)
{
    Identity(out);
    out[12] = x; out[13] = y; out[14] = z;
}

static void Scale(float x, float y, float z, float* out)
{
    Identity(out);
    out[0] = x; out[5] = y; out[10] = z;
}

static void RotationY(float a, float* out)
{
    float s = sinf(a), c = cosf(a);
    Identity(out);
    out[0] = c; out[2] = -s; out[8] = s; out[10] = c;
}

static void Perspective(float fovY, float aspect, float zn, float zf, float* out)
{
    float ys = 1.f / tanf(fovY * 0.5f);
    float xs = ys / aspect;
    memset(out, 0, 16 * sizeof(float));
    out[0] = xs; out[5] = ys;
    out[10] = zf / (zf - zn);
    out[11] = 1.f;
    out[14] = -zn * zf / (zf - zn);
}

static void LookAt(const float eye[3], const float at[3], const float up[3], float* out)
{
    float z[3] = { at[0] - eye[0], at[1] - eye[1], at[2] - eye[2] };
    float len = sqrtf(z[0]*z[0] + z[1]*z[1] + z[2]*z[2]);
    z[0] /= len; z[1] /= len; z[2] /= len;

    float x[3] = {
        up[1]*z[2] - up[2]*z[1],
        up[2]*z[0] - up[0]*z[2],
        up[0]*z[1] - up[1]*z[0]
    };
    len = sqrtf(x[0]*x[0] + x[1]*x[1] + x[2]*x[2]);
    x[0] /= len; x[1] /= len; x[2] /= len;

    float y[3] = {
        z[1]*x[2] - z[2]*x[1],
        z[2]*x[0] - z[0]*x[2],
        z[0]*x[1] - z[1]*x[0]
    };

    Identity(out);
    out[0] = x[0]; out[4] = x[1]; out[8]  = x[2];
    out[1] = y[0]; out[5] = y[1]; out[9]  = y[2];
    out[2] = z[0]; out[6] = z[1]; out[10] = z[2];
    out[12] = -(x[0]*eye[0] + x[1]*eye[1] + x[2]*eye[2]);
    out[13] = -(y[0]*eye[0] + y[1]*eye[1] + y[2]*eye[2]);
    out[14] = -(z[0]*eye[0] + z[1]*eye[1] + z[2]*eye[2]);
}

// -----------------------------------------------------------------------------
// Geometry
// -----------------------------------------------------------------------------
struct Vertex { float pos[3]; float nrm[3]; };

static void BuildCube(Vertex* v, uint32* idx, int& outVertCount, int& outIdxCount)
{
    const float faces[6][6] = {
        {  1, 0, 0,  0, 0,-1 },
        { -1, 0, 0,  0, 0, 1 },
        {  0, 1, 0,  1, 0, 0 },
        {  0,-1, 0,  1, 0, 0 },
        {  0, 0, 1,  1, 0, 0 },
        {  0, 0,-1, -1, 0, 0 },
    };
    const float cu[4] = { -1, 1, 1,-1 };
    const float cv[4] = { -1,-1, 1, 1 };

    outVertCount = 0;
    outIdxCount  = 0;
    for (int f = 0; f < 6; f++)
    {
        float nx = faces[f][0], ny = faces[f][1], nz = faces[f][2];
        float ux = faces[f][3], uy = faces[f][4], uz = faces[f][5];
        float vx = ny*uz - nz*uy;
        float vy = nz*ux - nx*uz;
        float vz = nx*uy - ny*ux;

        uint32 base = (uint32)outVertCount;
        for (int c = 0; c < 4; c++)
        {
            Vertex& vert = v[outVertCount++];
            vert.pos[0] = nx + ux * cu[c] + vx * cv[c];
            vert.pos[1] = ny + uy * cu[c] + vy * cv[c];
            vert.pos[2] = nz + uz * cu[c] + vz * cv[c];
            vert.nrm[0] = nx; vert.nrm[1] = ny; vert.nrm[2] = nz;
        }
        const uint32 q[6] = { 0,1,2, 0,2,3 };
        for (int i = 0; i < 6; i++)
            idx[outIdxCount++] = base + q[i];
    }
}

static void BuildPlane(Vertex* v, uint32* idx, int& outVertCount, int& outIdxCount, float size)
{
    const float h = size * 0.5f;
    Vertex verts[4] = {
        { {-h, 0, -h}, {0,1,0} },
        { { h, 0, -h}, {0,1,0} },
        { { h, 0,  h}, {0,1,0} },
        { {-h, 0,  h}, {0,1,0} },
    };
    memcpy(v, verts, sizeof(verts));
    outVertCount = 4;
    const uint32 q[6] = { 0,1,2, 0,2,3 };
    memcpy(idx, q, sizeof(q));
    outIdxCount = 6;
}

// UV sphere (lat-long)
static void BuildSphere(Vertex* v, uint32* idx, int& outVertCount, int& outIdxCount, int slices, int stacks)
{
    outVertCount = 0;
    outIdxCount  = 0;

    for (int i = 0; i <= stacks; i++)
    {
        float vAngle = 3.14159265f * i / (float)stacks;
        float y  = cosf(vAngle);
        float r  = sinf(vAngle);
        for (int j = 0; j <= slices; j++)
        {
            float uAngle = 2.f * 3.14159265f * j / (float)slices;
            float x = r * cosf(uAngle);
            float z = r * sinf(uAngle);
            Vertex& vert = v[outVertCount++];
            vert.pos[0] = x; vert.pos[1] = y; vert.pos[2] = z;
            vert.nrm[0] = x; vert.nrm[1] = y; vert.nrm[2] = z;
        }
    }

    for (int i = 0; i < stacks; i++)
    {
        for (int j = 0; j < slices; j++)
        {
            int a = i * (slices + 1) + j;
            int b = a + slices + 1;
            idx[outIdxCount++] = a;
            idx[outIdxCount++] = b;
            idx[outIdxCount++] = a + 1;
            idx[outIdxCount++] = a + 1;
            idx[outIdxCount++] = b;
            idx[outIdxCount++] = b + 1;
        }
    }
}

// -----------------------------------------------------------------------------
// Constants
// -----------------------------------------------------------------------------
struct FrameCB
{
    float viewProj[16];
    float world[16];
    float material[4];
};

struct LightCB
{
    float camPos[4];
    float lightCount_pad[4];
    float lights[16][4];
    float lightColors[16][4];
};

// -----------------------------------------------------------------------------
// Logging / Window
// -----------------------------------------------------------------------------
static void LogMessage(nvrhi::MessageSeverity, const char* text, void*)
{
    OutputDebugStringA(text);
    OutputDebugStringA("\n");
}

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}

// -----------------------------------------------------------------------------
// Main
// -----------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int)
{
    const int W = 1280;
    const int H = 720;
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

    WNDCLASSA wc = {};
    wc.lpfnWndProc   = wndProc;
    wc.hInstance     = inst;
    wc.hCursor       = LoadCursorA(nullptr, (LPCSTR)IDC_ARROW);
    wc.lpszClassName = "nvrhi_deferred";
    RegisterClassA(&wc);

    RECT rc = { 0, 0, W, H };
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowA(wc.lpszClassName, "nvrhi Deferred - Night Arena",
        style, CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, SW_SHOW);

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width  = W;
    sd.BufferDesc.Height = H;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count  = 1;
    sd.BufferUsage       = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount       = 2;
    sd.OutputWindow      = hwnd;
    sd.Windowed          = TRUE;
    sd.SwapEffect        = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    IDXGISwapChain* swap = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION, &sd, &swap, &device, nullptr, &ctx)))
        return 1;

    nvrhi::d3d11::DeviceDesc dd;
    dd.messageCallback = { LogMessage };
    dd.context = ctx;
    nvrhi::DeviceHandle dev = nvrhi::d3d11::createDevice(dd);

    // Back-buffer
    ID3D11Texture2D* bbNative = nullptr;
    swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bbNative);

    nvrhi::TextureDesc bbDesc;
    bbDesc.width = W; bbDesc.height = H;
    bbDesc.format = nvrhi::Format::RGBA8_UNORM;
    bbDesc.isRenderTarget = true;
    bbDesc.debugName = "backbuffer";
    nvrhi::TextureHandle backbuffer = nvrhi::createHandleForNativeTexture(
        dev, nvrhi::ObjectTypes::D3D11_Resource, nvrhi::Object(bbNative), bbDesc);
    bbNative->Release();

    // G-Buffer
    auto makeColorRT = [&](nvrhi::Format fmt, const char* name) -> nvrhi::TextureHandle
    {
        nvrhi::TextureDesc d;
        d.width = W; d.height = H;
        d.format = fmt;
        d.isRenderTarget = true;
        d.isShaderResource = true;
        d.initialState = nvrhi::ResourceStates::RenderTarget;
        d.keepInitialState = true;
        d.debugName = name;
        return nvrhi::createTexture(dev, d);
    };

    nvrhi::TextureHandle gAlbedo = makeColorRT(nvrhi::Format::RGBA8_UNORM, "gAlbedo");
    nvrhi::TextureHandle gNormal = makeColorRT(nvrhi::Format::RGBA8_UNORM, "gNormal");
    nvrhi::TextureHandle gWPos   = makeColorRT(nvrhi::Format::RGBA32_FLOAT, "gWPos");

    nvrhi::TextureDesc depthDesc;
    depthDesc.width = W; depthDesc.height = H;
    depthDesc.format = nvrhi::Format::D24S8;
    depthDesc.isRenderTarget = true;
    depthDesc.isShaderResource = false;
    depthDesc.initialState = nvrhi::ResourceStates::DepthWrite;
    depthDesc.keepInitialState = true;
    depthDesc.debugName = "gDepth";
    nvrhi::TextureHandle gDepth = nvrhi::createTexture(dev, depthDesc);

    nvrhi::FramebufferDesc gbufFBDesc = {
        .colorAttachments = {
            { .texture = gAlbedo.Get() },
            { .texture = gNormal.Get() },
            { .texture = gWPos.Get() }
        },
        .depthAttachment = { .texture = gDepth.Get() }
    };
    nvrhi::FramebufferHandle gbufFB = nvrhi::createFramebuffer(dev, gbufFBDesc);

    nvrhi::FramebufferDesc finalFBDesc = {
        .colorAttachments = { { .texture = backbuffer.Get() } }
    };
    nvrhi::FramebufferHandle finalFB = nvrhi::createFramebuffer(dev, finalFBDesc);

    // Geometry
    Vertex cubeVerts[24];
    uint32 cubeIdx[36];
    int cubeVC = 0, cubeIC = 0;
    BuildCube(cubeVerts, cubeIdx, cubeVC, cubeIC);

    Vertex planeVerts[4];
    uint32 planeIdx[6];
    int planeVC = 0, planeIC = 0;
    BuildPlane(planeVerts, planeIdx, planeVC, planeIC, 50.f);

    const int sphereSlices = 24;
    const int sphereStacks = 16;
    const int sphereMaxV = (sphereStacks + 1) * (sphereSlices + 1);
    const int sphereMaxI = sphereStacks * sphereSlices * 6;
    Vertex* sphereVerts = new Vertex[sphereMaxV];
    uint32* sphereIdx = new uint32[sphereMaxI];
    int sphereVC = 0, sphereIC = 0;
    BuildSphere(sphereVerts, sphereIdx, sphereVC, sphereIC, sphereSlices, sphereStacks);

    auto makeVB = [&](size_t size, const char* name) -> nvrhi::BufferHandle
    {
        nvrhi::BufferDesc d;
        d.byteSize = size;
        d.isVertexBuffer = true;
        d.initialState = nvrhi::ResourceStates::VertexBuffer;
        d.keepInitialState = true;
        d.debugName = name;
        return nvrhi::createBuffer(dev, d);
    };
    auto makeIB = [&](size_t size, const char* name) -> nvrhi::BufferHandle
    {
        nvrhi::BufferDesc d;
        d.byteSize = size;
        d.isIndexBuffer = true;
        d.initialState = nvrhi::ResourceStates::IndexBuffer;
        d.keepInitialState = true;
        d.debugName = name;
        return nvrhi::createBuffer(dev, d);
    };

    nvrhi::BufferHandle cubeVB   = makeVB(sizeof(cubeVerts), "cubeVB");
    nvrhi::BufferHandle cubeIB   = makeIB(sizeof(cubeIdx), "cubeIB");
    nvrhi::BufferHandle planeVB  = makeVB(sizeof(planeVerts), "planeVB");
    nvrhi::BufferHandle planeIB  = makeIB(sizeof(planeIdx), "planeIB");
    nvrhi::BufferHandle sphereVB = makeVB(sphereVC * sizeof(Vertex), "sphereVB");
    nvrhi::BufferHandle sphereIB = makeIB(sphereIC * sizeof(uint32), "sphereIB");

    // CBs
    nvrhi::BufferDesc cbd;
    cbd.byteSize = sizeof(FrameCB);
    cbd.isConstantBuffer = true;
    cbd.isVolatile = true;
    cbd.debugName = "FrameCB";
    nvrhi::BufferHandle frameCB = nvrhi::createBuffer(dev, cbd);

    cbd.byteSize = sizeof(LightCB);
    cbd.debugName = "LightCB";
    nvrhi::BufferHandle lightCB = nvrhi::createBuffer(dev, cbd);

    // Shaders
    auto makeShader = [&](const char* name, nvrhi::ShaderType type, const void* bytecode, size_t size) -> nvrhi::ShaderHandle
    {
        nvrhi::ShaderDesc sd;
        sd.shaderType = type;
        sd.debugName = name;
        return nvrhi::createShader(dev, sd, bytecode, size);
    };

    nvrhi::ShaderHandle gbufVS  = makeShader("gbuf_vs",  nvrhi::ShaderType::Vertex, g_gbuffer_vs_dxbc,  sizeof(g_gbuffer_vs_dxbc));
    nvrhi::ShaderHandle gbufPS  = makeShader("gbuf_ps",  nvrhi::ShaderType::Pixel,  g_gbuffer_ps_dxbc,  sizeof(g_gbuffer_ps_dxbc));
    nvrhi::ShaderHandle lightVS = makeShader("light_vs", nvrhi::ShaderType::Vertex, g_lighting_vs_dxbc, sizeof(g_lighting_vs_dxbc));
    nvrhi::ShaderHandle lightPS = makeShader("light_ps", nvrhi::ShaderType::Pixel,  g_lighting_ps_dxbc, sizeof(g_lighting_ps_dxbc));
    if (!gbufVS || !gbufPS || !lightVS || !lightPS) return 1;

    nvrhi::VertexAttributeDesc attribs[2];
    attribs[0].name = "POSITION"; attribs[0].format = nvrhi::Format::RGB32_FLOAT; attribs[0].offset = 0;  attribs[0].elementStride = sizeof(Vertex);
    attribs[1].name = "NORMAL";   attribs[1].format = nvrhi::Format::RGB32_FLOAT; attribs[1].offset = 12; attribs[1].elementStride = sizeof(Vertex);
    nvrhi::InputLayoutHandle layout = nvrhi::createInputLayout(dev, attribs, 2, gbufVS.Get());

    nvrhi::SamplerDesc sampDesc;
    sampDesc.addressU = sampDesc.addressV = sampDesc.addressW = nvrhi::SamplerAddressMode::Clamp;
    sampDesc.minFilter = true;
    sampDesc.magFilter = true;
    sampDesc.mipFilter = true;
    nvrhi::SamplerHandle sampler = nvrhi::createSampler(dev, sampDesc);

    nvrhi::BindingLayoutItem gbufBLDItems[] = { nvrhi::BindingLayoutItem::VolatileConstantBuffer(0) };
    nvrhi::BindingLayoutDesc gbufBLD = {
        .visibility = nvrhi::ShaderType::All,
        .bindings = gbufBLDItems
    };
    nvrhi::BindingLayoutHandle gbufBL = nvrhi::createBindingLayout(dev, gbufBLD);

    nvrhi::BindingLayoutItem lightBLDItems[] = {
        nvrhi::BindingLayoutItem::VolatileConstantBuffer(0),
        nvrhi::BindingLayoutItem::Texture_SRV(0),
        nvrhi::BindingLayoutItem::Texture_SRV(1),
        nvrhi::BindingLayoutItem::Texture_SRV(2),
        nvrhi::BindingLayoutItem::Sampler(0),
    };
    nvrhi::BindingLayoutDesc lightBLD = {
        .visibility = nvrhi::ShaderType::All,
        .bindings = lightBLDItems
    };
    nvrhi::BindingLayoutHandle lightBL = nvrhi::createBindingLayout(dev, lightBLD);

    nvrhi::BindingSetItem gbufBSDItems[] = { nvrhi::BindingSetItem::ConstantBuffer(0, frameCB.Get()) };
    nvrhi::BindingSetDesc gbufBSD = {
        .bindings = gbufBSDItems
    };
    nvrhi::BindingSetHandle gbufBS = nvrhi::createBindingSet(dev, gbufBSD, gbufBL.Get());

    nvrhi::BindingSetItem lightBSDItems[] = {
        nvrhi::BindingSetItem::ConstantBuffer(0, lightCB.Get()),
        nvrhi::BindingSetItem::Texture_SRV(0, gAlbedo.Get()),
        nvrhi::BindingSetItem::Texture_SRV(1, gNormal.Get()),
        nvrhi::BindingSetItem::Texture_SRV(2, gWPos.Get()),
        nvrhi::BindingSetItem::Sampler(0, sampler.Get()),
    };
    nvrhi::BindingSetDesc lightBSD = {
        .bindings = lightBSDItems
    };
    nvrhi::BindingSetHandle lightBS = nvrhi::createBindingSet(dev, lightBSD, lightBL.Get());

    nvrhi::GraphicsPipelineDesc gbufPD;
    gbufPD.inputLayout = layout;
    gbufPD.VS = gbufVS;
    gbufPD.PS = gbufPS;
    gbufPD.bindingLayouts = { gbufBL };
    gbufPD.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    gbufPD.renderState.depthStencilState.depthTestEnable = true;
    gbufPD.renderState.depthStencilState.depthWriteEnable = true;
    gbufPD.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
    const nvrhi::FramebufferInfoEx gbufInfo = nvrhi::getFramebufferInfo(gbufFB);
    nvrhi::GraphicsPipelineHandle gbufPSO = nvrhi::createGraphicsPipeline(dev, gbufPD, gbufInfo);

    nvrhi::GraphicsPipelineDesc lightPD;
    lightPD.VS = lightVS;
    lightPD.PS = lightPS;
    lightPD.bindingLayouts = { lightBL };
    lightPD.renderState.depthStencilState.depthTestEnable = false;
    lightPD.renderState.depthStencilState.depthWriteEnable = false;
    lightPD.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    const nvrhi::FramebufferInfoEx finalInfo = nvrhi::getFramebufferInfo(finalFB);
    nvrhi::GraphicsPipelineHandle lightPSO = nvrhi::createGraphicsPipeline(dev, lightPD, finalInfo);

    nvrhi::CommandListHandle cl = nvrhi::createCommandList(dev);

    nvrhi::open(cl);
    nvrhi::writeBuffer(cl, cubeVB.Get(), cubeVerts, sizeof(cubeVerts));
    nvrhi::writeBuffer(cl, cubeIB.Get(), cubeIdx, sizeof(cubeIdx));
    nvrhi::writeBuffer(cl, planeVB.Get(), planeVerts, sizeof(planeVerts));
    nvrhi::writeBuffer(cl, planeIB.Get(), planeIdx, sizeof(planeIdx));
    nvrhi::writeBuffer(cl, sphereVB.Get(), sphereVerts, sphereVC * sizeof(Vertex));
    nvrhi::writeBuffer(cl, sphereIB.Get(), sphereIdx, sphereIC * sizeof(uint32));
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());

    delete[] sphereVerts;
    delete[] sphereIdx;

    // -------------------------------------------------------------------------
    // Scene description
    // type: 0 = cube, 1 = sphere
    // -------------------------------------------------------------------------
    struct Obj {
        int type;
        float x, y, z;
        float sx, sy, sz;
        float r, g, b, rough;
        float rotSpeed;   // y-rotation speed
        float bobAmp;     // vertical bob amplitude
        float bobSpeed;
    };

    Obj objects[] = {
        // central platform
        { 0,  0.0f, 0.15f,  0.0f,  8.0f, 0.3f, 8.0f,   0.12f, 0.12f, 0.14f, 0.75f, 0.0f, 0.0f, 0.0f },

        // central glowing orb (very bright, low roughness)
        { 1,  0.0f, 2.8f,  0.0f,  1.1f, 1.1f, 1.1f,   1.8f, 1.5f, 0.9f, 0.08f, 0.3f, 0.25f, 1.4f },

        // surrounding pillars
        { 0, -6.5f, 2.5f, -6.5f,  1.0f, 5.0f, 1.0f,   0.35f, 0.38f, 0.45f, 0.40f, 0.0f, 0.0f, 0.0f },
        { 0,  6.5f, 2.5f, -6.5f,  1.0f, 5.0f, 1.0f,   0.35f, 0.38f, 0.45f, 0.40f, 0.0f, 0.0f, 0.0f },
        { 0, -6.5f, 2.5f,  6.5f,  1.0f, 5.0f, 1.0f,   0.35f, 0.38f, 0.45f, 0.40f, 0.0f, 0.0f, 0.0f },
        { 0,  6.5f, 2.5f,  6.5f,  1.0f, 5.0f, 1.0f,   0.35f, 0.38f, 0.45f, 0.40f, 0.0f, 0.0f, 0.0f },

        // mid-height cubes
        { 0, -3.2f, 1.0f, -2.0f,  1.6f, 2.0f, 1.6f,   0.85f, 0.30f, 0.22f, 0.30f, 0.4f, 0.0f, 0.0f },
        { 0,  3.5f, 0.8f, -1.5f,  1.4f, 1.6f, 1.4f,   0.25f, 0.55f, 0.95f, 0.22f, 0.5f, 0.0f, 0.0f },
        { 0, -2.5f, 0.7f,  3.8f,  2.0f, 1.4f, 1.2f,   0.40f, 0.85f, 0.45f, 0.50f, 0.3f, 0.0f, 0.0f },
        { 0,  4.0f, 1.1f,  3.2f,  1.5f, 2.2f, 1.5f,   0.90f, 0.45f, 0.70f, 0.28f, 0.6f, 0.0f, 0.0f },

        // floating spheres
        { 1, -5.0f, 3.5f,  1.5f,  0.9f, 0.9f, 0.9f,   0.95f, 0.55f, 0.20f, 0.15f, 0.8f, 0.4f, 1.1f },
        { 1,  5.2f, 3.2f, -2.8f,  1.0f, 1.0f, 1.0f,   0.30f, 0.80f, 0.95f, 0.12f, 0.7f, 0.35f, 0.9f },
        { 1,  1.5f, 4.2f,  5.0f,  0.7f, 0.7f, 0.7f,   0.70f, 0.30f, 0.95f, 0.10f, 1.0f, 0.5f, 1.3f },
        { 1, -1.8f, 3.8f, -5.5f,  0.85f,0.85f,0.85f,  0.20f, 0.95f, 0.55f, 0.18f, 0.6f, 0.3f, 1.0f },

        // ground accent cubes
        { 0, -8.0f, 0.4f,  0.0f,  1.2f, 0.8f, 1.2f,   0.55f, 0.25f, 0.20f, 0.60f, 0.2f, 0.0f, 0.0f },
        { 0,  8.0f, 0.4f,  0.0f,  1.2f, 0.8f, 1.2f,   0.20f, 0.35f, 0.55f, 0.60f, 0.2f, 0.0f, 0.0f },
        { 0,  0.0f, 0.4f, -9.0f,  1.5f, 0.8f, 1.5f,   0.45f, 0.45f, 0.25f, 0.55f, 0.15f,0.0f, 0.0f },
    };
    const int objCount = (int)(sizeof(objects) / sizeof(objects[0]));
    const int lightCount = 8;

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    int frames = 0;
    const ULONGLONG startTick = GetTickCount64();

    MSG msg = {};
    while (msg.message != WM_QUIT)
    {
        if (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
            continue;
        }

        const float t = (GetTickCount64() - startTick) * 0.001f;

        // Camera – slow orbit with gentle height variation
        float camRadius = 16.5f + sinf(t * 0.15f) * 1.5f;
        float camHeight = 6.5f + sinf(t * 0.22f) * 1.8f;
        float camAngle  = t * 0.18f;
        float eye[3] = { sinf(camAngle) * camRadius, camHeight, cosf(camAngle) * camRadius };
        float at[3]  = { 0.0f, 2.0f, 0.0f };
        float up[3]  = { 0, 1, 0 };

        float view[16], proj[16], viewProj[16];
        LookAt(eye, at, up, view);
        Perspective(0.95f, (float)W / (float)H, 0.1f, 120.f, proj);
        Multiply(view, proj, viewProj);

        // ---- G-Buffer ----
        nvrhi::open(cl);

        nvrhi::clearTextureFloat(cl, gAlbedo.Get(), nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 0));
        nvrhi::clearTextureFloat(cl, gNormal.Get(), nvrhi::AllSubresources, nvrhi::Color(0.5f, 0.5f, 1, 1));
        nvrhi::clearTextureFloat(cl, gWPos.Get(),   nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 0));
        nvrhi::clearDepthStencilTexture(cl, gDepth.Get(), nvrhi::AllSubresources, true, 1.f, true, 0);

        nvrhi::GraphicsState gs;
        gs.pipeline = gbufPSO.Get();
        gs.framebuffer = gbufFB.Get();
        gs.bindings = { gbufBS.Get() };
        gs.viewport.addViewportAndScissorRect(nvrhi::Viewport((float)W, (float)H));

        // Ground
        {
            FrameCB cb = {};
            memcpy(cb.viewProj, viewProj, sizeof(viewProj));
            Identity(cb.world);
            cb.material[0] = 0.11f; cb.material[1] = 0.11f; cb.material[2] = 0.13f; cb.material[3] = 0.88f;
            nvrhi::writeBuffer(cl, frameCB.Get(), &cb, sizeof(cb));

            gs.vertexBuffers = { { .buffer = planeVB.Get(), .slot = 0, .offset = 0 } };
            gs.indexBuffer = { .buffer = planeIB.Get(), .format = nvrhi::Format::R32_UINT, .offset = 0 };
            nvrhi::setGraphicsState(cl, gs);
            nvrhi::DrawArguments da; da.vertexCount = planeIC;
            nvrhi::drawIndexed(cl, da);
        }

        // Objects
        for (int i = 0; i < objCount; i++)
        {
            const Obj& o = objects[i];
            float bob = sinf(t * o.bobSpeed + i * 0.7f) * o.bobAmp;
            float y = o.y + bob;

            float S[16], T[16], R[16], tmp[16], world[16];
            Scale(o.sx * 0.5f, o.sy * 0.5f, o.sz * 0.5f, S);
            RotationY(t * o.rotSpeed + i * 0.4f, R);
            Translation(o.x, y, o.z, T);
            Multiply(S, R, tmp);
            Multiply(tmp, T, world);

            FrameCB cb = {};
            memcpy(cb.viewProj, viewProj, sizeof(viewProj));
            memcpy(cb.world, world, sizeof(world));
            cb.material[0] = o.r; cb.material[1] = o.g; cb.material[2] = o.b; cb.material[3] = o.rough;
            nvrhi::writeBuffer(cl, frameCB.Get(), &cb, sizeof(cb));

            if (o.type == 0)
            {
                gs.vertexBuffers = { { .buffer = cubeVB.Get(), .slot = 0, .offset = 0 } };
                gs.indexBuffer = { .buffer = cubeIB.Get(), .format = nvrhi::Format::R32_UINT, .offset = 0 };
                nvrhi::setGraphicsState(cl, gs);
                nvrhi::DrawArguments da; da.vertexCount = cubeIC;
                nvrhi::drawIndexed(cl, da);
            }
            else
            {
                gs.vertexBuffers = { { .buffer = sphereVB.Get(), .slot = 0, .offset = 0 } };
                gs.indexBuffer = { .buffer = sphereIB.Get(), .format = nvrhi::Format::R32_UINT, .offset = 0 };
                nvrhi::setGraphicsState(cl, gs);
                nvrhi::DrawArguments da; da.vertexCount = sphereIC;
                nvrhi::drawIndexed(cl, da);
            }
        }

        // ---- Lighting ----
        LightCB lcb = {};
        lcb.camPos[0] = eye[0]; lcb.camPos[1] = eye[1]; lcb.camPos[2] = eye[2];
        lcb.lightCount_pad[0] = (float)lightCount;

        // 8 dramatic colored lights
        // base x,y,z, radius, r,g,b
        const float lightData[8][7] = {
            {  0.0f, 4.5f,  0.0f,  14.f,  2.2f, 1.6f, 0.9f }, // warm center (under the orb)
            { -7.0f, 3.0f, -7.0f,  11.f,  0.5f, 0.8f, 1.8f }, // blue corner
            {  7.0f, 3.0f, -7.0f,  11.f,  1.7f, 0.4f, 0.6f }, // red corner
            { -7.0f, 3.0f,  7.0f,  11.f,  0.6f, 1.5f, 0.7f }, // green corner
            {  7.0f, 3.0f,  7.0f,  11.f,  1.4f, 0.5f, 1.5f }, // purple corner
            {  0.0f, 5.5f, -9.0f,  10.f,  1.0f, 1.2f, 0.4f }, // yellow back
            { -9.0f, 4.0f,  0.0f,   9.f,  0.4f, 1.0f, 1.4f }, // cyan side
            {  9.0f, 4.0f,  0.0f,   9.f,  1.5f, 0.7f, 0.3f }, // orange side
        };

        for (int i = 0; i < lightCount; i++)
        {
            float phase = t * (0.35f + i * 0.11f) + i * 1.3f;
            float px = lightData[i][0] + cosf(phase) * 2.2f;
            float py = lightData[i][1] + sinf(phase * 0.65f) * 0.9f;
            float pz = lightData[i][2] + sinf(phase) * 2.2f;

            lcb.lights[i][0] = px;
            lcb.lights[i][1] = py;
            lcb.lights[i][2] = pz;
            lcb.lights[i][3] = lightData[i][3];
            lcb.lightColors[i][0] = lightData[i][4];
            lcb.lightColors[i][1] = lightData[i][5];
            lcb.lightColors[i][2] = lightData[i][6];
        }
        nvrhi::writeBuffer(cl, lightCB.Get(), &lcb, sizeof(lcb));

        nvrhi::GraphicsState lgs;
        lgs.pipeline = lightPSO.Get();
        lgs.framebuffer = finalFB.Get();
        lgs.bindings = { lightBS.Get() };
        lgs.viewport.addViewportAndScissorRect(nvrhi::Viewport((float)W, (float)H));
        nvrhi::setGraphicsState(cl, lgs);

        nvrhi::DrawArguments lda;
        lda.vertexCount = 3;
        nvrhi::draw(cl, lda);

        nvrhi::close(cl);
        nvrhi::executeCommandList(dev, cl.Get());

        swap->Present(1, 0);

        frames++;
        QueryPerformanceCounter(&now);
        const LONGLONG ticks = now.QuadPart - last.QuadPart;
        if (ticks >= freq.QuadPart / 2)
        {
            const int fps = (int)((frames * freq.QuadPart + ticks / 2) / ticks);
            const int us  = (int)(ticks * 1000000 / (freq.QuadPart * frames));
            char title[96];
            wsprintfA(title, "nvrhi Deferred - Night Arena  |  %d fps, %d.%02d ms", fps, us / 1000, (us % 1000) / 10);
            SetWindowTextA(hwnd, title);
            frames = 0;
            last = now;
        }
    }

    return 0;
}
