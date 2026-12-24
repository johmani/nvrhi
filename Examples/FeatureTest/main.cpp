#define NVRHI_IMPLEMENTATION
#include "nvrhi.h"
#include <d3dcompiler.h>


#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "d3dcompiler.lib")

// Headless self test. Exit code = number of failures. Pass -quiet to skip the message box.

static const char* c_Shader = R"(
cbuffer Push : register(b0) { float4 color; float depth; uint factor; float2 pad; };
StructuredBuffer<uint> g_In : register(t0);
RWStructuredBuffer<uint> g_Out : register(u0);

[numthreads(4, 1, 1)]
void cs(uint3 id : SV_DispatchThreadID) { g_Out[id.x] = g_In[id.x] * factor + id.x; }

float4 vsFull(uint id : SV_VertexID) : SV_Position
{
    return float4((id == 1) ? 3.0 : -1.0, (id == 2) ? 3.0 : -1.0, depth, 1);
}
float4 psPush() : SV_Target { return color; }

struct VSOut { float4 pos : SV_Position; float4 col : COLOR; };
VSOut vsInst(uint id : SV_VertexID, uint inst : SV_InstanceID)
{
    static const float2 c[6] = { float2(0,0), float2(0,1), float2(1,0), float2(1,0), float2(0,1), float2(1,1) };
    VSOut o;
    o.pos = float4(c[id].x - 1.0 + inst, c[id].y * 2.0 - 1.0, 0, 1);
    o.col = inst == 0 ? float4(0, 1, 0, 1) : float4(0, 0, 1, 1);
    return o;
}
float4 psInst(VSOut i) : SV_Target { return i.col; }
)";

struct Push { float color[4]; float depth; uint32 factor; float pad[2]; };

static int g_Failures = 0;
static int g_Errors = 0;
static char g_Report[2048];

static void Check(const char* name, bool ok)
{
    char line[128];
    wsprintfA(line, "%s  %s\n", ok ? "PASS" : "FAIL", name);
    OutputDebugStringA(line);
    lstrcatA(g_Report, line);
    if (!ok) g_Failures++;
}

static void LogMessage(nvrhi::MessageSeverity severity, const char* text, void*)
{
    if (severity >= nvrhi::MessageSeverity::Error) g_Errors++;
    OutputDebugStringA(text);
    OutputDebugStringA("\n");
}

static nvrhi::ShaderHandle Compile(nvrhi::Device* dev, const char* entry, const char* target, nvrhi::ShaderType type)
{
    ID3DBlob* code = nullptr;
    ID3DBlob* err = nullptr;
    if (FAILED(D3DCompile(c_Shader, strlen(c_Shader), nullptr, nullptr, nullptr, entry, target, 0, 0, &code, &err)))
    {
        OutputDebugStringA(err ? (const char*)err->GetBufferPointer() : "shader compile failed");
        ExitProcess(100);
    }
    nvrhi::ShaderDesc desc;
    desc.shaderType = type;
    desc.debugName = entry;
    nvrhi::ShaderHandle shader = nvrhi::createShader(dev, desc, code->GetBufferPointer(), code->GetBufferSize());
    code->Release();
    return shader;
}

// Copies a GPU buffer to a staging buffer, waits on an event query and maps it
static bool ReadBuffer(nvrhi::Device* dev, nvrhi::CommandList* cl, nvrhi::Buffer* src, void* out, uint32 size)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.cpuAccess = nvrhi::CpuAccessMode::Read;
    desc.initialState = nvrhi::ResourceStates::CopyDest;
    desc.keepInitialState = true;
    desc.debugName = "readback";
    nvrhi::BufferHandle staging = nvrhi::createBuffer(dev, desc);

    nvrhi::open(cl);
    nvrhi::copyBuffer(cl, staging.Get(), 0, src, 0, size);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl);

    nvrhi::EventQueryHandle query = nvrhi::createEventQuery(dev);
    nvrhi::setEventQuery(dev, query.Get(), nvrhi::CommandQueue::Graphics);
    nvrhi::waitEventQuery(dev, query.Get());

    const void* data = nvrhi::mapBuffer(dev, staging.Get(), nvrhi::CpuAccessMode::Read);
    if (!data) return false;
    memcpy(out, data, size);
    nvrhi::unmapBuffer(dev, staging.Get());
    return true;
}

static uint32 ReadPixel(nvrhi::Device* dev, nvrhi::CommandList* cl, nvrhi::Texture* src, uint32 mip, uint32 x, uint32 y)
{
    nvrhi::TextureDesc desc = nvrhi::getDesc(src);
    desc.isRenderTarget = false;
    desc.debugName = "staging";
    nvrhi::StagingTextureHandle staging = nvrhi::createStagingTexture(dev, desc, nvrhi::CpuAccessMode::Read);

    nvrhi::TextureSlice slice;
    slice.mipLevel = mip;

    nvrhi::open(cl);
    nvrhi::copyTexture(cl, staging.Get(), slice, src, slice);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl);
    nvrhi::waitForIdle(dev);

    size_t rowPitch = 0;
    const uint8* data = (const uint8*)nvrhi::mapStagingTexture(dev, staging.Get(), slice, nvrhi::CpuAccessMode::Read, &rowPitch);
    if (!data) return 0xDEADBEEF;
    const uint32 pixel = *(const uint32*)(data + y * rowPitch + x * 4);
    nvrhi::unmapStagingTexture(dev, staging.Get());
    return pixel;
}

// Each channel may be off by 2, drivers round blending differently
static bool Near(uint32 a, uint32 b)
{
    for (int i = 0; i < 4; i++)
    {
        const int d = (int)((a >> (i * 8)) & 0xFF) - (int)((b >> (i * 8)) & 0xFF);
        if (d < -2 || d > 2) return false;
    }
    return true;
}

static nvrhi::BufferHandle MakeBuffer(nvrhi::Device* dev, uint32 size, bool uav, bool indirect, const char* name)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.structStride = indirect ? 0 : 4;
    desc.canHaveUAVs = uav;
    desc.isDrawIndirectArgs = indirect;
    desc.initialState = nvrhi::ResourceStates::Common;
    desc.keepInitialState = true;
    desc.debugName = name;
    return nvrhi::createBuffer(dev, desc);
}

static void RunTests(nvrhi::Device* dev)
{
    const uint32 c_Count = 64;
    nvrhi::CommandListHandle cl = nvrhi::createCommandList(dev);

    uint32 input[c_Count];
    uint32 output[c_Count];
    for (uint32 i = 0; i < c_Count; i++) input[i] = i * 7 + 1;

    nvrhi::BufferHandle in = MakeBuffer(dev, sizeof(input), false, false, "in");
    nvrhi::BufferHandle out = MakeBuffer(dev, sizeof(input), true, false, "out");

    // ---- buffer upload and readback ----
    nvrhi::open(cl);
    nvrhi::writeBuffer(cl, in.Get(), input, sizeof(input));
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("buffer write + copy + map",
        ReadBuffer(dev, cl.Get(), in.Get(), output, sizeof(output)) && memcmp(input, output, sizeof(input)) == 0);

    // ---- UAV clear ----
    nvrhi::open(cl);
    nvrhi::clearBufferUInt(cl, out.Get(), 0x1234);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("clear UAV", ReadBuffer(dev, cl.Get(), out.Get(), output, sizeof(output)) && output[0] == 0x1234 && output[63] == 0x1234);

    // ---- compute with push constants, direct and indirect ----
    nvrhi::BindingLayoutDesc cld = {
        .visibility = nvrhi::ShaderType::Compute,
        .bindings {
            nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Push)),
            nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0),
            nvrhi::BindingLayoutItem::StructuredBuffer_UAV(0)
        },
    };
    nvrhi::BindingLayoutHandle computeLayout = nvrhi::createBindingLayout(dev, cld);

    nvrhi::BindingSetDesc csd = {
        .bindings {
            nvrhi::BindingSetItem::PushConstants(0, sizeof(Push)),
            nvrhi::BindingSetItem::StructuredBuffer_SRV(0, in.Get()),
            nvrhi::BindingSetItem::StructuredBuffer_UAV(0, out.Get())
        },
    };
    
    nvrhi::BindingSetHandle computeSet = nvrhi::createBindingSet(dev, csd, computeLayout.Get());

    nvrhi::ComputePipelineDesc cpd = {
        .CS = Compile(dev, "cs", "cs_5_0", nvrhi::ShaderType::Compute),
        .bindingLayouts = { computeLayout }
    };
    nvrhi::ComputePipelineHandle computePso = nvrhi::createComputePipeline(dev, cpd);

    const uint32 groups[3] = { c_Count / 4, 1, 1 };
    nvrhi::BufferHandle dispatchArgs = MakeBuffer(dev, sizeof(groups), false, true, "dispatch args");
    nvrhi::open(cl);
    nvrhi::writeBuffer(cl, dispatchArgs.Get(), groups, sizeof(groups));
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());

    for (int indirect = 0; indirect < 2; indirect++)
    {
        Push push = {};
        push.factor = indirect ? 5 : 3;

        nvrhi::ComputeState state = {
            .pipeline = computePso.Get(),
            .bindings = { computeSet }
        };
        if (indirect) state.indirectParams = dispatchArgs.Get();

        nvrhi::open(cl);
        nvrhi::setComputeState(cl, state);
        nvrhi::setPushConstants(cl, &push, sizeof(push));
        if (indirect) nvrhi::dispatchIndirect(cl, 0);
        else nvrhi::dispatch(cl, c_Count / 4);
        nvrhi::close(cl);
        nvrhi::executeCommandList(dev, cl.Get());

        bool ok = ReadBuffer(dev, cl.Get(), out.Get(), output, sizeof(output));
        for (uint32 i = 0; ok && i < c_Count; i++) ok = output[i] == input[i] * push.factor + i;
        Check(indirect ? "dispatchIndirect" : "dispatch + push constants", ok);
    }

    // ---- texture mip upload ----
    static uint32 texels[32 * 32];
    for (int i = 0; i < 32 * 32; i++) texels[i] = 0xFF336699;
    nvrhi::TextureDesc md;
    md.width = 64;
    md.height = 64;
    md.mipLevels = 2;
    md.format = nvrhi::Format::RGBA8_UNORM;
    md.initialState = nvrhi::ResourceStates::ShaderResource;
    md.keepInitialState = true;
    md.debugName = "mips";
    nvrhi::TextureHandle mips = nvrhi::createTexture(dev, md);
    nvrhi::open(cl);
    nvrhi::writeTexture(cl, mips.Get(), 0, 1, texels, 32 * 4);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("texture mip write + staging map", ReadPixel(dev, cl.Get(), mips.Get(), 1, 31, 31) == 0xFF336699);

    // ---- offscreen rendering: depth, blending ----
    nvrhi::TextureDesc td;
    td.width = 64;
    td.height = 64;
    td.format = nvrhi::Format::RGBA8_UNORM;
    td.isRenderTarget = true;
    td.initialState = nvrhi::ResourceStates::RenderTarget;
    td.keepInitialState = true;
    td.debugName = "color";
    nvrhi::TextureHandle color = nvrhi::createTexture(dev, td);

    td.format = nvrhi::Format::D32;
    td.isShaderResource = false;
    td.initialState = nvrhi::ResourceStates::DepthWrite;
    td.debugName = "depth";
    nvrhi::TextureHandle depth = nvrhi::createTexture(dev, td);

    nvrhi::FramebufferDesc fd = {
       .colorAttachments = { { color } },
       .depthAttachment = depth.Get()
    };
    nvrhi::FramebufferHandle fb = nvrhi::createFramebuffer(dev, fd);

    const nvrhi::FramebufferInfoEx& fbInfo = nvrhi::getFramebufferInfo(fb);

    nvrhi::BindingLayoutDesc gld = {
        .visibility = nvrhi::ShaderType::All,
        .bindings = {
            nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Push))
        }
    };

    nvrhi::BindingLayoutHandle drawLayout = nvrhi::createBindingLayout(dev, gld);
    nvrhi::BindingSetDesc gsd = {
        .bindings = {
            nvrhi::BindingSetItem::PushConstants(0, sizeof(Push))
        }
    };
    nvrhi::BindingSetHandle drawSet = nvrhi::createBindingSet(dev, gsd, drawLayout.Get());

    nvrhi::GraphicsPipelineDesc pd;
    pd.VS = Compile(dev, "vsFull", "vs_5_0", nvrhi::ShaderType::Vertex);
    pd.PS = Compile(dev, "psPush", "ps_5_0", nvrhi::ShaderType::Pixel);
    pd.bindingLayouts = { drawLayout };
    pd.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    pd.renderState.depthStencilState.depthTestEnable = true;
    pd.renderState.depthStencilState.depthWriteEnable = true;
    pd.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
    nvrhi::GraphicsPipelineHandle opaque = nvrhi::createGraphicsPipeline(dev, pd, fbInfo);

    pd.renderState.blendState.targets[0].blendEnable = true;
    pd.renderState.blendState.targets[0].srcBlend = nvrhi::BlendFactor::SrcAlpha;
    pd.renderState.blendState.targets[0].destBlend = nvrhi::BlendFactor::InvSrcAlpha;
    nvrhi::GraphicsPipelineHandle blended = nvrhi::createGraphicsPipeline(dev, pd, fbInfo);

    nvrhi::GraphicsState gs = {
        .framebuffer = fb.Get(),
        .bindings = { drawSet },
    };
    
    gs.viewport.addViewportAndScissorRect(nvrhi::Viewport(64.f, 64.f));

    nvrhi::DrawArguments da;
    da.vertexCount = 3;

    const Push red   = { { 1.f, 0.f, 0.f, 1.f }, 0.5f, 0, {} };
    const Push green = { { 0.f, 1.f, 0.f, 1.f }, 0.8f, 0, {} };
    const Push blue  = { { 0.f, 0.f, 1.f, 0.5f }, 0.2f, 0, {} };

    nvrhi::open(cl);
    nvrhi::clearTextureFloat(cl, color.Get(), nvrhi::AllSubresources, nvrhi::Color(0.f, 0.f, 0.f, 1.f));
    nvrhi::clearDepthStencilTexture(cl, depth.Get(), nvrhi::AllSubresources, true, 1.f, false, 0);
    gs.pipeline = opaque.Get();
    nvrhi::setGraphicsState(cl, gs);
    nvrhi::setPushConstants(cl, &red, sizeof(Push));
    nvrhi::draw(cl, da);
    nvrhi::setPushConstants(cl, &green, sizeof(Push)); // behind red, must be rejected
    nvrhi::draw(cl, da);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("depth test", Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 32, 32), 0xFF0000FF));

    nvrhi::open(cl);
    gs.pipeline = blended.Get();
    nvrhi::setGraphicsState(cl, gs);
    nvrhi::setPushConstants(cl, &blue, sizeof(Push));
    nvrhi::draw(cl, da);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("alpha blending", Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 32, 32) | 0xFF000000, 0xFF80007F));

    // ---- instancing through drawIndirect ----
    nvrhi::GraphicsPipelineDesc ipd;
    ipd.VS = Compile(dev, "vsInst", "vs_5_0", nvrhi::ShaderType::Vertex);
    ipd.PS = Compile(dev, "psInst", "ps_5_0", nvrhi::ShaderType::Pixel);
    ipd.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    ipd.renderState.depthStencilState.depthTestEnable = false;
    ipd.renderState.depthStencilState.depthWriteEnable = false;
    nvrhi::GraphicsPipelineHandle instanced = nvrhi::createGraphicsPipeline(dev, ipd, fbInfo);

    nvrhi::DrawIndirectArguments args;
    args.vertexCount = 6;
    args.instanceCount = 2;
    nvrhi::BufferHandle drawArgs = MakeBuffer(dev, sizeof(args), false, true, "draw args");

    nvrhi::GraphicsState is;
    is.pipeline = instanced.Get();
    is.framebuffer = fb.Get();
    is.indirectParams = drawArgs.Get();
    is.viewport.addViewportAndScissorRect(nvrhi::Viewport(64.f, 64.f));

    nvrhi::open(cl);
    nvrhi::writeBuffer(cl, drawArgs.Get(), &args, sizeof(args));
    nvrhi::setGraphicsState(cl, is);
    nvrhi::drawIndirect(cl, 0);
    nvrhi::close(cl);
    nvrhi::executeCommandList(dev, cl.Get());
    Check("instanced drawIndirect",
        Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 16, 32), 0xFF00FF00) &&
        Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 48, 32), 0xFFFF0000));
}

// A binding set must keep its resources alive after the handles are gone.
// The counts are always 0 when NDEBUG is defined.
static void TestLifetimes(nvrhi::Device* dev)
{
    const uint32 before = nvrhi::getLiveResourceCount();
    {
        nvrhi::BindingSetHandle set;
        uint32 alive = 0;
        {
            nvrhi::BufferHandle buffer = MakeBuffer(dev, 64, false, false, "lifetime buffer");

            nvrhi::TextureDesc td;
            td.width = 4;
            td.height = 4;
            td.format = nvrhi::Format::RGBA8_UNORM;
            td.debugName = "lifetime texture";
            nvrhi::TextureHandle texture = nvrhi::createTexture(dev, td);

            nvrhi::SamplerHandle sampler = nvrhi::createSampler(dev, nvrhi::SamplerDesc());

            nvrhi::BindingLayoutDesc ld = {
                .visibility = nvrhi::ShaderType::Pixel,
                .bindings = {
                    nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0),
                    nvrhi::BindingLayoutItem::Texture_SRV(1),
                    nvrhi::BindingLayoutItem::Sampler(0)
                }
            };
            nvrhi::BindingLayoutHandle layout = nvrhi::createBindingLayout(dev, ld);

            nvrhi::BindingSetDesc sd = {
                .bindings = {
                    nvrhi::BindingSetItem::StructuredBuffer_SRV(0, buffer),
                    nvrhi::BindingSetItem::Texture_SRV(1, texture),
                    nvrhi::BindingSetItem::Sampler(0, sampler)
                }
            };
            set = nvrhi::createBindingSet(dev, sd, layout);
            alive = nvrhi::getLiveResourceCount();
        }
        Check("binding set keeps resources", set && nvrhi::getLiveResourceCount() == alive);
    }
    Check("released with the binding set", nvrhi::getLiveResourceCount() == before);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmdLine, int)
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &device, nullptr, &ctx)))
        return 101;

    {
        nvrhi::d3d11::DeviceDesc dd;
        dd.messageCallback = { LogMessage };
        dd.context = ctx;
        nvrhi::DeviceHandle dev = nvrhi::d3d11::createDevice(dd);
        RunTests(dev.Get());
        TestLifetimes(dev.Get());
    }
    Check("no NVRHI errors logged", g_Errors == 0);
    Check("no leaked NVRHI resources", nvrhi::getLiveResourceCount() == 0);

    // nothing but this function may still hold a reference to the device
    ctx->ClearState();
    ctx->Flush();
    ctx->Release();
    Check("no leaked D3D11 objects", device->Release() == 0);

    if (!cmdLine || cmdLine[0] != '-')
        MessageBoxA(nullptr, g_Report, g_Failures ? "FeatureTest: FAILED" : "FeatureTest: passed", MB_OK);
    return g_Failures;
}
