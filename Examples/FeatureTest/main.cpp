#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

#include "Embeded/dxbc/feature_test_cs.bin.h"
#include "Embeded/dxbc/feature_test_vsFull.bin.h"
#include "Embeded/dxbc/feature_test_psPush.bin.h"
#include "Embeded/dxbc/feature_test_vsInst.bin.h"
#include "Embeded/dxbc/feature_test_psInst.bin.h"

// Headless self test. Exit code = number of failures. Pass -quiet to skip the message box.

struct Push { float color[4]; float depth; uint32 factor; float pad[2]; };

static int g_Failures = 0;
static int g_Errors = 0;
static ArenaArray<char> g_Report;

static void Check(const char* name, bool ok)
{
    ArenaScope scratch(ScratchBegin());
    StringView line = PushFormat(scratch, "%s  %s", ok ? "PASS" : "FAIL", name);
    ArenaArrayAppend(g_Report, line.data, line.size);
    ArenaArrayAppend(g_Report, "\n", 1);
    if (ok)
    {
        LOG_INFO("%s", line.data);
    }
    else
    {
        LOG_ERROR("%s", line.data);
        g_Failures++;
    }
}

static void LogMessage(RHI::MessageSeverity severity, const char* text, void* userData)
{
    if (severity >= RHI::MessageSeverity_Error) g_Errors++;
    Core::GPU::LogDeviceMessage(severity, text, userData);
}

static RHI::ShaderHandle CreateShaderFromBytecode(RHI::Device* dev, const char* name, RHI::ShaderType type, const void* bytecode, size_t size)
{
    RHI::ShaderDesc desc;
    desc.shaderType = type;
    desc.debugName = name;
    return RHI::CreateShader(dev, desc, bytecode, size);
}

// Copies a GPU buffer to a staging buffer, waits on an event query and maps it
static bool ReadBuffer(RHI::Device* dev, RHI::CommandList* cl, RHI::Buffer* src, void* out, uint32 size)
{
    RHI::BufferDesc desc;
    desc.byteSize = size;
    desc.cpuAccess = RHI::CpuAccessMode_Read;
    desc.initialState = RHI::ResourceStates_CopyDest;
    desc.keepInitialState = true;
    desc.debugName = "readback";
    RHI::BufferHandle staging = RHI::CreateBuffer(dev, desc);

    RHI::Open(cl);
    RHI::CopyBuffer(cl, staging.Get(), 0, src, 0, size);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl);

    RHI::EventQueryHandle query = RHI::CreateEventQuery(dev);
    RHI::SetEventQuery(dev, query.Get(), RHI::CommandQueue_Graphics);
    RHI::WaitEventQuery(dev, query.Get());

    const void* data = RHI::MapBuffer(dev, staging.Get(), RHI::CpuAccessMode_Read);
    if (!data) return false;
    memcpy(out, data, size);
    RHI::UnmapBuffer(dev, staging.Get());
    return true;
}

static uint32 ReadPixel(RHI::Device* dev, RHI::CommandList* cl, RHI::Texture* src, uint32 mip, uint32 x, uint32 y)
{
    RHI::TextureDesc desc = RHI::GetDesc(src);
    desc.isRenderTarget = false;
    desc.debugName = "staging";
    RHI::StagingTextureHandle staging = RHI::CreateStagingTexture(dev, desc, RHI::CpuAccessMode_Read);

    RHI::TextureSlice slice;
    slice.mipLevel = mip;

    RHI::Open(cl);
    RHI::CopyTexture(cl, staging.Get(), slice, src, slice);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl);
    RHI::WaitForIdle(dev);

    size_t rowPitch = 0;
    const uint8* data = (const uint8*)RHI::MapStagingTexture(dev, staging.Get(), slice, RHI::CpuAccessMode_Read, &rowPitch);
    if (!data) return 0xDEADBEEF;
    const uint32 pixel = *(const uint32*)(data + y * rowPitch + x * 4);
    RHI::UnmapStagingTexture(dev, staging.Get());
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

static RHI::BufferHandle MakeBuffer(RHI::Device* dev, uint32 size, bool uav, bool indirect, const char* name)
{
    RHI::BufferDesc desc;
    desc.byteSize = size;
    desc.structStride = indirect ? 0 : 4;
    desc.canHaveUAVs = uav;
    desc.isDrawIndirectArgs = indirect;
    desc.initialState = RHI::ResourceStates_Common;
    desc.keepInitialState = true;
    desc.debugName = name;
    return RHI::CreateBuffer(dev, desc);
}

static void RunTests(RHI::Device* dev)
{
    const uint32 c_Count = 64;
    RHI::CommandListHandle cl = RHI::CreateCommandList(dev);

    uint32 input[c_Count];
    uint32 output[c_Count];
    for (uint32 i = 0; i < c_Count; i++) input[i] = i * 7 + 1;

    RHI::BufferHandle in = MakeBuffer(dev, sizeof(input), false, false, "in");
    RHI::BufferHandle out = MakeBuffer(dev, sizeof(input), true, false, "out");

    // ---- buffer upload and readback ----
    RHI::Open(cl);
    RHI::WriteBuffer(cl, in.Get(), input, sizeof(input));
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("buffer write + copy + map",
        ReadBuffer(dev, cl.Get(), in.Get(), output, sizeof(output)) && memcmp(input, output, sizeof(input)) == 0);

    // ---- UAV clear ----
    RHI::Open(cl);
    RHI::ClearBufferUInt(cl, out.Get(), 0x1234);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("clear UAV", ReadBuffer(dev, cl.Get(), out.Get(), output, sizeof(output)) && output[0] == 0x1234 && output[63] == 0x1234);

    // ---- compute with push constants, direct and indirect ----
    RHI::BindingLayoutItem cldItems[] = {
        RHI::BindingLayoutItemPushConstants(0, sizeof(Push)),
        RHI::BindingLayoutItemStructuredBuffer_SRV(0),
        RHI::BindingLayoutItemStructuredBuffer_UAV(0),
    };
    RHI::BindingLayoutDesc cld = {
        .visibility = RHI::ShaderType_Compute,
        .bindings = cldItems,
    };
    RHI::BindingLayoutHandle computeLayout = RHI::CreateBindingLayout(dev, cld);

    RHI::BindingSetItem csdItems[] = {
        RHI::BindingSetItemPushConstants(0, sizeof(Push)),
        RHI::BindingSetItemStructuredBuffer_SRV(0, in.Get()),
        RHI::BindingSetItemStructuredBuffer_UAV(0, out.Get()),
    };
    RHI::BindingSetDesc csd = {
        .bindings = csdItems,
    };
    
    RHI::BindingSetHandle computeSet = RHI::CreateBindingSet(dev, csd, computeLayout.Get());

    RHI::ComputePipelineDesc cpd = {
        .CS = CreateShaderFromBytecode(dev, "cs", RHI::ShaderType_Compute, g_feature_test_cs_dxbc, sizeof(g_feature_test_cs_dxbc)),
        .bindingLayouts = { computeLayout }
    };
    RHI::ComputePipelineHandle computePso = RHI::CreateComputePipeline(dev, cpd);

    const uint32 groups[3] = { c_Count / 4, 1, 1 };
    RHI::BufferHandle dispatchArgs = MakeBuffer(dev, sizeof(groups), false, true, "dispatch args");
    RHI::Open(cl);
    RHI::WriteBuffer(cl, dispatchArgs.Get(), groups, sizeof(groups));
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());

    for (int indirect = 0; indirect < 2; indirect++)
    {
        Push push = {};
        push.factor = indirect ? 5 : 3;

        RHI::ComputeState state = {
            .pipeline = computePso.Get(),
            .bindings = { computeSet }
        };
        if (indirect) state.indirectParams = dispatchArgs.Get();

        RHI::Open(cl);
        RHI::SetComputeState(cl, state);
        RHI::SetPushConstants(cl, &push, sizeof(push));
        if (indirect) RHI::DispatchIndirect(cl, 0);
        else RHI::Dispatch(cl, c_Count / 4);
        RHI::Close(cl);
        RHI::ExecuteCommandList(dev, cl.Get());

        bool ok = ReadBuffer(dev, cl.Get(), out.Get(), output, sizeof(output));
        for (uint32 i = 0; ok && i < c_Count; i++) ok = output[i] == input[i] * push.factor + i;
        Check(indirect ? "dispatchIndirect" : "dispatch + push constants", ok);
    }

    // ---- texture mip upload ----
    static uint32 texels[32 * 32];
    for (int i = 0; i < 32 * 32; i++) texels[i] = 0xFF336699;
    RHI::TextureDesc md;
    md.width = 64;
    md.height = 64;
    md.mipLevels = 2;
    md.format = RHI::Format_RGBA8_UNORM;
    md.initialState = RHI::ResourceStates_ShaderResource;
    md.keepInitialState = true;
    md.debugName = "mips";
    RHI::TextureHandle mips = RHI::CreateTexture(dev, md);
    RHI::Open(cl);
    RHI::WriteTexture(cl, mips.Get(), 0, 1, texels, 32 * 4);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("texture mip write + staging map", ReadPixel(dev, cl.Get(), mips.Get(), 1, 31, 31) == 0xFF336699);

    // ---- offscreen rendering: depth, blending ----
    RHI::TextureDesc td;
    td.width = 64;
    td.height = 64;
    td.format = RHI::Format_RGBA8_UNORM;
    td.isRenderTarget = true;
    td.initialState = RHI::ResourceStates_RenderTarget;
    td.keepInitialState = true;
    td.debugName = "color";
    RHI::TextureHandle color = RHI::CreateTexture(dev, td);

    td.format = RHI::Format_D32;
    td.isShaderResource = false;
    td.initialState = RHI::ResourceStates_DepthWrite;
    td.debugName = "depth";
    RHI::TextureHandle depth = RHI::CreateTexture(dev, td);

    RHI::FramebufferDesc fd = {
       .colorAttachments = { { color } },
       .depthAttachment = depth.Get()
    };
    RHI::FramebufferHandle fb = RHI::CreateFramebuffer(dev, fd);

    const RHI::FramebufferInfoEx& fbInfo = RHI::GetFramebufferInfo(fb);

    RHI::BindingLayoutItem gldItems[] = { RHI::BindingLayoutItemPushConstants(0, sizeof(Push)) };
    RHI::BindingLayoutDesc gld = {
        .visibility = RHI::ShaderType_All,
        .bindings = gldItems
    };

    RHI::BindingLayoutHandle drawLayout = RHI::CreateBindingLayout(dev, gld);
    RHI::BindingSetItem gsdItems[] = { RHI::BindingSetItemPushConstants(0, sizeof(Push)) };
    RHI::BindingSetDesc gsd = {
        .bindings = gsdItems
    };
    RHI::BindingSetHandle drawSet = RHI::CreateBindingSet(dev, gsd, drawLayout.Get());

    RHI::GraphicsPipelineDesc pd;
    pd.VS = CreateShaderFromBytecode(dev, "vsFull", RHI::ShaderType_Vertex, g_feature_test_vsFull_dxbc, sizeof(g_feature_test_vsFull_dxbc));
    pd.PS = CreateShaderFromBytecode(dev, "psPush", RHI::ShaderType_Pixel, g_feature_test_psPush_dxbc, sizeof(g_feature_test_psPush_dxbc));
    pd.bindingLayouts = { drawLayout };
    pd.renderState.rasterState.cullMode = RHI::RasterCullMode_None;
    pd.renderState.depthStencilState.depthTestEnable = true;
    pd.renderState.depthStencilState.depthWriteEnable = true;
    pd.renderState.depthStencilState.depthFunc = RHI::ComparisonFunc_Less;
    RHI::GraphicsPipelineHandle opaque = RHI::CreateGraphicsPipeline(dev, pd, fbInfo);

    pd.renderState.blendState.targets[0].blendEnable = true;
    pd.renderState.blendState.targets[0].srcBlend = RHI::BlendFactor_SrcAlpha;
    pd.renderState.blendState.targets[0].destBlend = RHI::BlendFactor_InvSrcAlpha;
    RHI::GraphicsPipelineHandle blended = RHI::CreateGraphicsPipeline(dev, pd, fbInfo);

    RHI::GraphicsState gs = {
        .framebuffer = fb.Get(),
        .bindings = { drawSet },
    };
    
    RHI::AddViewportAndScissorRect(gs.viewport, RHI::Viewport(64.f, 64.f));

    RHI::DrawArguments da;
    da.vertexCount = 3;

    const Push red   = { { 1.f, 0.f, 0.f, 1.f }, 0.5f, 0, {} };
    const Push green = { { 0.f, 1.f, 0.f, 1.f }, 0.8f, 0, {} };
    const Push blue  = { { 0.f, 0.f, 1.f, 0.5f }, 0.2f, 0, {} };

    RHI::Open(cl);
    RHI::ClearTextureFloat(cl, color.Get(), RHI::AllSubresources, RHI::Color(0.f, 0.f, 0.f, 1.f));
    RHI::ClearDepthStencilTexture(cl, depth.Get(), RHI::AllSubresources, true, 1.f, false, 0);
    gs.pipeline = opaque.Get();
    RHI::SetGraphicsState(cl, gs);
    RHI::SetPushConstants(cl, &red, sizeof(Push));
    RHI::Draw(cl, da);
    RHI::SetPushConstants(cl, &green, sizeof(Push)); // behind red, must be rejected
    RHI::Draw(cl, da);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("depth test", Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 32, 32), 0xFF0000FF));

    RHI::Open(cl);
    gs.pipeline = blended.Get();
    RHI::SetGraphicsState(cl, gs);
    RHI::SetPushConstants(cl, &blue, sizeof(Push));
    RHI::Draw(cl, da);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("alpha blending", Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 32, 32) | 0xFF000000, 0xFF80007F));

    // ---- instancing through drawIndirect ----
    RHI::GraphicsPipelineDesc ipd;
    ipd.VS = CreateShaderFromBytecode(dev, "vsInst", RHI::ShaderType_Vertex, g_feature_test_vsInst_dxbc, sizeof(g_feature_test_vsInst_dxbc));
    ipd.PS = CreateShaderFromBytecode(dev, "psInst", RHI::ShaderType_Pixel, g_feature_test_psInst_dxbc, sizeof(g_feature_test_psInst_dxbc));
    ipd.renderState.rasterState.cullMode = RHI::RasterCullMode_None;
    ipd.renderState.depthStencilState.depthTestEnable = false;
    ipd.renderState.depthStencilState.depthWriteEnable = false;
    RHI::GraphicsPipelineHandle instanced = RHI::CreateGraphicsPipeline(dev, ipd, fbInfo);

    RHI::DrawIndirectArguments args;
    args.vertexCount = 6;
    args.instanceCount = 2;
    RHI::BufferHandle drawArgs = MakeBuffer(dev, sizeof(args), false, true, "draw args");

    RHI::GraphicsState is;
    is.pipeline = instanced.Get();
    is.framebuffer = fb.Get();
    is.indirectParams = drawArgs.Get();
    RHI::AddViewportAndScissorRect(is.viewport, RHI::Viewport(64.f, 64.f));

    RHI::Open(cl);
    RHI::WriteBuffer(cl, drawArgs.Get(), &args, sizeof(args));
    RHI::SetGraphicsState(cl, is);
    RHI::DrawIndirect(cl, 0);
    RHI::Close(cl);
    RHI::ExecuteCommandList(dev, cl.Get());
    Check("instanced drawIndirect",
        Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 16, 32), 0xFF00FF00) &&
        Near(ReadPixel(dev, cl.Get(), color.Get(), 0, 48, 32), 0xFFFF0000));
}

// Resources must keep their own copy of the desc strings, so the caller memory is overwritten here
static void TestDescStrings(RHI::Device* dev)
{
    char text[] = "keptXXXX";
    const StringView name(text, 4); // no terminator after the view

    RHI::BufferDesc bufferDesc;
    bufferDesc.byteSize = 16;
    bufferDesc.debugName = name;
    RHI::BufferHandle buffer = RHI::CreateBuffer(dev, bufferDesc);

    RHI::TextureDesc textureDesc;
    textureDesc.debugName = name;
    textureDesc.format = RHI::Format_RGBA8_UNORM;
    RHI::TextureHandle texture = RHI::CreateTexture(dev, textureDesc);

    RHI::ShaderDesc shaderDesc;
    shaderDesc.shaderType = RHI::ShaderType_Vertex;
    shaderDesc.debugName = name;
    RHI::ShaderHandle shader = RHI::CreateShader(dev, shaderDesc, g_feature_test_vsFull_dxbc, sizeof(g_feature_test_vsFull_dxbc));

    char semantic[] = "POSITION";
    RHI::VertexAttributeDesc attribute;
    attribute.name = semantic;
    attribute.format = RHI::Format_RGB32_FLOAT;
    attribute.elementStride = 12;
    RHI::InputLayoutHandle layout = RHI::CreateInputLayout(dev, &attribute, 1, shader.Get());

    Check("desc string resources are created", buffer && texture && shader && layout);
    if (!buffer || !texture || !shader || !layout)
        return;

    memset(text, '?', sizeof(text) - 1);
    memset(semantic, '?', sizeof(semantic) - 1);

    Check("buffer keeps debugName", RHI::GetDesc(buffer.Get()).debugName == "kept");
    Check("texture keeps debugName", RHI::GetDesc(texture.Get()).debugName == "kept");
    Check("shader keeps debugName and entryName",
        RHI::GetDesc(shader.Get()).debugName == "kept" && RHI::GetDesc(shader.Get()).entryName == "main");
    Check("input layout keeps attribute name", RHI::GetAttributeDesc(layout.Get(), 0)->name == "POSITION");

    RHI::BindingLayoutItem layoutItems[] = { RHI::BindingLayoutItemConstantBuffer(0) };
    RHI::BindingLayoutDesc layoutDesc = { .visibility = RHI::ShaderType_All, .bindings = layoutItems };
    RHI::BindingLayoutHandle bindingLayout = RHI::CreateBindingLayout(dev, layoutDesc);
    layoutItems[0].slot = 1;
    Check("binding layout keeps bindings", RHI::GetDesc(bindingLayout.Get())->bindings[0].slot == 0);
}

static void TestMarkers(RHI::Device* dev)
{
    RHI::CommandListHandle cmd = RHI::CreateCommandList(dev);
    RHI::Open(cmd.Get());

    const char backing[] = "prefix-MARKER-suffix";
    StringView slice(backing + 7, 6); // non-null-terminated "MARKER"

    RHI::BeginMarker(cmd.Get(), "literal");
    RHI::EndMarker(cmd.Get());

    RHI::BeginMarker(cmd.Get(), StringView{});
    RHI::EndMarker(cmd.Get());

    RHI::BeginMarker(cmd.Get(), slice);
    RHI::EndMarker(cmd.Get());

    {
        RHI::Utils::ScopedMarker scopedSlice(cmd.Get(), slice);
        RHI::Utils::ScopedMarker scopedLiteral(cmd.Get(), "scoped");
    }

    char longMarker[1200];
    memset(longMarker, 'm', sizeof(longMarker));
    RHI::BeginMarker(cmd.Get(), StringView(longMarker, sizeof(longMarker)));
    RHI::EndMarker(cmd.Get());

    RHI::Close(cmd.Get());
    Check("markers accept StringView (literal, empty, slice, long)", true);
}

// A binding set must keep its resources alive after the handles are gone.
// The counts are always 0 when NDEBUG is defined.
static void TestLifetimes(RHI::Device* dev)
{
    const uint32 before = RHI::GetLiveResourceCount();
    {
        RHI::BindingSetHandle set;
        uint32 alive = 0;
        {
            RHI::BufferHandle buffer = MakeBuffer(dev, 64, false, false, "lifetime buffer");

            RHI::TextureDesc td;
            td.width = 4;
            td.height = 4;
            td.format = RHI::Format_RGBA8_UNORM;
            td.debugName = "lifetime texture";
            RHI::TextureHandle texture = RHI::CreateTexture(dev, td);

            RHI::SamplerHandle sampler = RHI::CreateSampler(dev, RHI::SamplerDesc());

            RHI::BindingLayoutItem ldItems[] = {
                RHI::BindingLayoutItemStructuredBuffer_SRV(0),
                RHI::BindingLayoutItemTexture_SRV(1),
                RHI::BindingLayoutItemSampler(0),
            };
            RHI::BindingLayoutDesc ld = {
                .visibility = RHI::ShaderType_Pixel,
                .bindings = ldItems
            };
            RHI::BindingLayoutHandle layout = RHI::CreateBindingLayout(dev, ld);

            RHI::BindingSetItem sdItems[] = {
                RHI::BindingSetItemStructuredBuffer_SRV(0, buffer),
                RHI::BindingSetItemTexture_SRV(1, texture),
                RHI::BindingSetItemSampler(0, sampler),
            };
            RHI::BindingSetDesc sd = {
                .bindings = sdItems
            };
            set = RHI::CreateBindingSet(dev, sd, layout);
            alive = RHI::GetLiveResourceCount();
        }
        Check("binding set keeps resources", set && RHI::GetLiveResourceCount() == alive);
    }
    Check("released with the binding set", RHI::GetLiveResourceCount() == before);
}

struct WatchState
{
    volatile int32 added = 0;
    volatile int32 modified = 0;
    volatile int32 overflow = 0;
    volatile int32 slow = 0; // makes the next callback block, so that changes pile up
};

static void OnFileChange(StringView file, Core::FileSystem::FileWatcherEvent event, void* userData)
{
    WatchState& state = *(WatchState*)userData;
    if (AtomicLoad(&state.slow))
    {
        AtomicStore(&state.slow, 0);
        Core::OS::SleepSeconds(0.5);
    }

    if (event == Core::FileSystem::FileWatcherEvent_Overflow)
        AtomicStore(&state.overflow, 1);
    if (PathFileName(file) != "watched.txt")
        return;
    if (event == Core::FileSystem::FileWatcherEvent_Added)
        AtomicStore(&state.added, 1);
    if (event == Core::FileSystem::FileWatcherEvent_Modified)
        AtomicStore(&state.modified, 1);
}

static bool WaitFor(const volatile int32* flag)
{
    for (int i = 0; i < 200 && !AtomicLoad(flag); i++)
        Core::OS::SleepSeconds(0.01);
    return AtomicLoad(flag) != 0;
}

struct Counter
{
    Mutex mutex;
    int value = 0;
};

static void Count(void* userData)
{
    Counter& counter = *(Counter*)userData;
    for (int i = 0; i < 10000; i++)
    {
        LockGuard lock(counter.mutex);
        counter.value++;
    }
}

static void ScratchOnThread(void* userData)
{
    ArenaTemp temp = ScratchBegin();
    ArenaScope scratch(temp);
    *(Arena**)userData = scratch;
}

static void TestArena()
{
    constexpr size_t c_BlockSize = 64 * 1024;

    ArenaDesc desc;
    desc.reserveSize = c_BlockSize;
    desc.commitSize = 4096;
    desc.name = "test";
    Arena* arena = ArenaAlloc(desc);

    size_t start = ArenaPos(arena);
    uint8* dirty = PushArray<uint8>(arena, 256);
    memset(dirty, 0xFF, 256);
    ArenaPopTo(arena, start);
    uint8* clean = PushArray<uint8>(arena, 256);
    bool zeroed = clean == dirty;
    for (int i = 0; i < 256; i++)
        zeroed = zeroed && clean[i] == 0;
    Check("arena push is zeroed", zeroed);

    ArenaPush(arena, 1, 1);
    void* aligned = ArenaPush(arena, 8, 64);
    Check("arena push is aligned", ((size_t)aligned & 63) == 0);

    ArenaTemp temp = ArenaTempBegin(arena);
    for (int i = 0; i < 10; i++)
        PushArray<uint8>(arena, 16 * 1024);
    Check("arena chains blocks", arena->current != arena);
    uint8* large = PushArray<uint8>(arena, 4 * c_BlockSize);
    large[4 * c_BlockSize - 1] = 1;
    Check("arena push larger than a block", large[4 * c_BlockSize - 1] == 1);
    ArenaTempEnd(temp);
    Check("ArenaTemp restores the position", ArenaPos(arena) == temp.pos && arena->current == arena);

    {
        ArenaTemp inner = ArenaTempBegin(arena);
        ArenaScope scope(inner);
        PushArray<uint8>(scope, 1024);
    }
    Check("ArenaScope restores the position", ArenaPos(arena) == temp.pos);

    Slice<uint32> slice = PushSlice<uint32>(arena, 16);
    uint32 sum = 0;
    for (uint32 value : slice)
        sum += value;
    Check("PushSlice", slice.count == 16 && sum == 0);
    ArenaRelease(arena);

    alignas(16) static uint8 s_Buffer[4096];
    ArenaDesc backed;
    backed.reserveSize = sizeof(s_Buffer);
    backed.backingBuffer = s_Buffer;
    backed.name = "backed";
    Arena* fixed = ArenaAlloc(backed);
    uint8* inside = PushArray<uint8>(fixed, 1024);
    Check("caller owned buffer", inside >= s_Buffer && inside + 1024 <= s_Buffer + sizeof(s_Buffer));
    ArenaRelease(fixed);

    ArenaTemp firstTemp = ScratchBegin();
    ArenaScope first(firstTemp);
    ArenaTemp secondTemp = ScratchBegin(first);
    ArenaScope second(secondTemp);
    Check("scratch avoids its conflict", (Arena*)first != (Arena*)second);

    Arena* other = nullptr;
    Thread thread;
    ThreadStart(&thread, ScratchOnThread, &other);
    ThreadJoin(&thread);
    Check("scratch is per thread", other && other != (Arena*)first && other != (Arena*)second);
}

static void TestArenaArray()
{
    ArenaArray<uint32> array;
    ArenaArrayInit(array, "test", 64 * 1024, 4096);
    uint32* data = array.data;

    for (uint32 i = 0; i < 2000; i++)
        ArenaArrayInsert(array, array.count, i);
    bool appended = array.count == 2000 && array.data == data;
    for (uint32 i = 0; i < 2000; i++)
        appended = appended && array[i] == i;
    Check("ArenaArray appends contiguously", appended);

    ArenaArrayInsert(array, 1, 9000u);
    Check("ArenaArray inserts", array.count == 2001 && array[0] == 0 && array[1] == 9000 && array[2] == 1 && array[2000] == 1999);

    ArenaArrayRemove(array, 1);
    ArenaArrayRemove(array, 0);
    ArenaArrayRemove(array, array.count - 1);
    Check("ArenaArray removes", array.count == 1998 && array[0] == 1 && array[1997] == 1998);

    ArenaArrayRelease(array);
}

static void TestMap()
{
    ArenaDesc desc;
    desc.name = "map";
    Arena* arena = ArenaAlloc(desc);

    Map<uint64, int> map = {};
    uint64 missing = 1;
    Check("an empty map finds nothing", !MapFind(map, missing) && !MapRemove(map, missing));

    // keys that differ only in their high bits, more than the first 16 slots
    constexpr int c_Count = 100;
    for (int i = 0; i < c_Count; i++)
    {
        uint64 key = (uint64)i << 40;
        MapSet(arena, map, key, i);
    }
    bool found = map.count == c_Count && map.slotCount >= c_Count;
    for (int i = 0; i < c_Count; i++)
    {
        uint64 key = (uint64)i << 40;
        int* value = MapFind(map, key);
        found = found && value && *value == i;
    }
    Check("map set, find and growth", found);

    uint64 first = 0;
    MapSet(arena, map, first, 7);
    int* overwritten = MapFind(map, first);
    Check("map set overwrites", map.count == c_Count && overwritten && *overwritten == 7);

    int visited = 0;
    MapEach(map, [&visited](uint64, int) { visited++; });
    Check("MapEach visits every entry", visited == c_Count);

    size_t position = ArenaPos(arena);
    bool removed = MapRemove(map, first) && !MapFind(map, first) && map.count == c_Count - 1;
    MapSet(arena, map, first, 1);
    Check("map remove and node reuse", removed && ArenaPos(arena) == position);
    ArenaRelease(arena);
}

static void TestContainers()
{
    ArenaDesc desc;
    desc.name = "containers";
    Arena* arena = ArenaAlloc(desc);

    Stack<int> stack = {};
    Queue<int> queue = {};
    for (int i = 0; i < 3; i++)
    {
        StackPush(arena, stack, i);
        QueuePush(arena, queue, i);
    }

    int value = 0;
    bool stackOrder = stack.count == 3;
    bool queueOrder = queue.count == 3;
    for (int i = 0; i < 3; i++)
    {
        stackOrder = stackOrder && StackPop(stack, value) && value == 2 - i;
        queueOrder = queueOrder && QueuePop(queue, value) && value == i;
    }
    Check("stack is last in, first out", stackOrder && !StackPop(stack, value) && stack.count == 0);
    Check("queue is first in, first out", queueOrder && !QueuePop(queue, value) && queue.count == 0);

    size_t position = ArenaPos(arena);
    for (int i = 0; i < 100; i++)
    {
        StackPush(arena, stack, i);
        StackPop(stack, value);
        QueuePush(arena, queue, i);
        QueuePop(queue, value);
    }
    Check("popped nodes are reused", ArenaPos(arena) == position);
    ArenaRelease(arena);

    // a container declared without "= {}" must be empty even when its memory held something else
    alignas(Stack<int>) uint8 stackBytes[sizeof(Stack<int>)];
    alignas(Queue<int>) uint8 queueBytes[sizeof(Queue<int>)];
    memset(stackBytes, 0xFF, sizeof(stackBytes));
    memset(queueBytes, 0xFF, sizeof(queueBytes));
    Stack<int>* freshStack = new (PlacementTag{}, stackBytes) Stack<int>;
    Queue<int>* freshQueue = new (PlacementTag{}, queueBytes) Queue<int>;
    bool stackEmpty = !freshStack->top && !freshStack->freeList && !freshStack->count;
    bool queueEmpty = !freshQueue->first && !freshQueue->last && !freshQueue->freeList && !freshQueue->count;
    Check("new containers are empty", stackEmpty && queueEmpty);

    TestMap();
    TestArenaArray();
}

static void TestEngine()
{
    namespace fs = Core::FileSystem;

    Check("path helpers", PathFileName("a/b.tar.gz") == "b.tar.gz" && PathExtension("a/b.tar.gz") == ".gz" && PathStem("a/b.txt") == "b" && PathParent("a/b.txt") == "a");

    ArenaScope scratch(ScratchBegin());
    StringView executable = fs::ExecutablePath(scratch);
    StringView root = PushPathJoin(scratch, PathParent(executable), "feature-test-\xC3\xA9\xD8\xAA");
    fs::Delete(root);

    StringView source = PushPathJoin(scratch, root, "source");
    StringView nested = PushPathJoin(scratch, source, "nested");
    StringView file = PushPathJoin(scratch, nested, "text.txt");
    StringView copy = PushPathJoin(scratch, root, "copy");
    StringView copied = PushPathJoin(scratch, copy, "nested/text.txt");

    Check("create directories", fs::CreateDirectories(nested) && fs::IsDirectory(nested));

    StringView text;
    bool written = fs::WriteBinaryFile(file, "one\r\ntwo", 8);
    Check("write and read text, CRLF to LF", written && fs::ReadTextFile(scratch, file, text) && text == "one\ntwo");

    Slice<uint8> data;
    Check("read binary", fs::ReadBinaryFile(scratch, file, data) && data.count == 8 && data[0] == 'o' && data[7] == 'o');

    Check("recursive copy", fs::Copy(source, copy) && fs::Exists(copied));
    Check("copy does not overwrite by default", !fs::Copy(source, copy));
    Check("copy overwrite", fs::Copy(source, copy, fs::CopyMode_Overwrite));

    StringView renamed = PushPathJoin(scratch, root, "renamed");
    Check("rename", fs::Rename(copy, renamed) && fs::IsDirectory(renamed) && !fs::Exists(copy));
    Check("recursive delete", fs::Delete(renamed) && !fs::Exists(renamed));
    Check("read a missing file fails", !fs::ReadTextFile(scratch, copied, text));

    {
        WatchState state;
        fs::FileWatcher watcher;
        {
            ArenaTemp temp = ArenaTempBegin(scratch);
            StringView copyOfSource = PushString(scratch, source);
            fs::StartWatcher(watcher, copyOfSource, false, OnFileChange, &state);
            fs::StopWatcher(watcher);
            ArenaTempEnd(temp);
            PushString(scratch, "overwrites the popped path, which the watcher must not point to");
        }
        Check("watcher stops right after start", true);
        Check("watcher keeps its own target", watcher.target == source);

        fs::StartWatcher(watcher, watcher.target, false, OnFileChange, &state);
        Check("watcher restarts with its own target", watcher.target == source);
        fs::StopWatcher(watcher);

        fs::StartWatcher(watcher, source, false, OnFileChange, &state);
        Core::OS::SleepSeconds(0.2); // the thread issues its first read

        StringView watched = PushPathJoin(scratch, source, "watched.txt");
        fs::WriteBinaryFile(watched, "a", 1);
        Check("watcher reports an added file", WaitFor(&state.added));
        Core::OS::SleepSeconds(0.1);
        fs::WriteBinaryFile(watched, "ab", 2);
        Check("watcher reports a modified file", WaitFor(&state.modified));

        AtomicStore(&state.slow, 1);
        for (int i = 0; i < 500; i++)
        {
            ArenaTemp temp = ArenaTempBegin(scratch);
            StringView name = PushFormat(scratch, "overflow-file-number-%d.txt", i);
            StringView path = PushPathJoin(scratch, source, name);
            fs::WriteBinaryFile(path, "x", 1);
            ArenaTempEnd(temp);
        }
        Check("watcher reports overflow", WaitFor(&state.overflow));
        fs::StopWatcher(watcher);
    }

    Slice<StringView> names;
    Check("list more than one chunk of names", fs::ListDirectory(scratch, source, names) && names.count >= 500);
    Check("path join", PushPathJoin(scratch, "C:", "a") == "C:a" && PushPathJoin(scratch, "a/", "b") == "a/b" && PushPathJoin(scratch, "a", "/b") == "/b");

    // past MAX_PATH needs the \\?\ prefix and backslashes only
    Slice<char> segment = PushSlice<char>(scratch, 150);
    memset(segment.data, 'a', segment.count);
    StringView longBase = PushFormat(scratch, "\\\\?\\%.*s", (int)root.size, root.data);
    for (size_t i = 4; i < longBase.size; i++)
        if (longBase[i] == '/')
            const_cast<char*>(longBase.data)[i] = '\\';
    StringView first = PushFormat(scratch, "%.*s\\%.*s", (int)longBase.size, longBase.data, 150, segment.data);
    StringView second = PushFormat(scratch, "%.*s\\%.*s", (int)first.size, first.data, 150, segment.data);
    bool longWritten = fs::MakeDirectory(first) && fs::MakeDirectory(second);
    StringView longFile = PushFormat(scratch, "%.*s\\text.txt", (int)second.size, second.data);
    longWritten = longWritten && fs::WriteBinaryFile(longFile, "long", 4);
    Check("path longer than 260 characters", longWritten && fs::ReadTextFile(scratch, longFile, text) && text == "long");
    fs::RemovePath(longFile);
    fs::RemovePath(second);
    fs::RemovePath(first);

    Check("command line", Core::OS::GetCommandLineUtf8(scratch).count >= 1);
    StringView family = Core::OS::QuerySystemFontFamilyName(scratch);
    Check("system font name", !StrEmpty(family));
    Core::OS::FontInfo font = Core::OS::QueryFont(scratch, family, 400, false);
    Check("system font file", fs::Exists(font.filePath));

    Counter counter;
    Thread threads[4];
    for (Thread& thread : threads)
        ThreadStart(&thread, Count, &counter);
    for (Thread& thread : threads)
        ThreadJoin(&thread);
    Check("threads and mutex", counter.value == 40000);

    Check("test directory removed", fs::Delete(root) && !fs::Exists(root));
}

// Runs the tests on a headless engine app. The leak checks run after it is destroyed,
// so this exits from here instead of returning an app to run
Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    const bool quiet = args.count > 1 && args[1][0] == '-';

    ArenaArrayInit(g_Report, "report");

    Core::ApplicationDesc desc;
    desc.deviceDesc.headlessDevice = true;
    desc.deviceDesc.messageCallback = { LogMessage };
    desc.deviceDesc.api = RHI::GraphicsAPI_D3D11;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    {
        RHI::DeviceHandle dev = Core::GPU::GetDevice();
        RunTests(dev.Get());
        TestLifetimes(dev.Get());
        TestDescStrings(dev.Get());
        TestMarkers(dev.Get());
        TestArena();
        TestContainers();
        TestEngine();
    }
    delete app;

    // includes the engine's D3D11 leak report from the device teardown
    Check("no NVRHI errors or device leaks", g_Errors == 0);
    Check("no leaked NVRHI resources", RHI::GetLiveResourceCount() == 0);

#if LOG_LEVEL > 0
    Core::Log::Shutdown();
#endif

    if (!quiet)
    {
        if (g_Failures)
        {
            MESSAGE_ERROR("FeatureTest failed\n\n%.*s", int(g_Report.count), g_Report.data);
        }
        else
        {
            MESSAGE_INFO("FeatureTest passed\n\n%.*s", int(g_Report.count), g_Report.data);
        }
    }

    Core::OS::Exit(g_Failures);
    return nullptr;
}
