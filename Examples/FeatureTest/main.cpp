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
    ArenaArrayAppend(g_Report, line.data(), line.size());
    ArenaArrayAppend(g_Report, "\n", 1);
    if (ok)
    {
        LOG_INFO("%s", line.data());
    }
    else
    {
        LOG_ERROR("%s", line.data());
        g_Failures++;
    }
}

static void LogMessage(nvrhi::MessageSeverity severity, const char* text, void* userData)
{
    if (severity >= nvrhi::MessageSeverity::Error) g_Errors++;
    Core::RHI::LogDeviceMessage(severity, text, userData);
}

static nvrhi::ShaderHandle CreateShaderFromBytecode(nvrhi::Device* dev, const char* name, nvrhi::ShaderType type, const void* bytecode, size_t size)
{
    nvrhi::ShaderDesc desc;
    desc.shaderType = type;
    desc.debugName = name;
    return nvrhi::createShader(dev, desc, bytecode, size);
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
    nvrhi::BindingLayoutItem cldItems[] = {
        nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Push)),
        nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0),
        nvrhi::BindingLayoutItem::StructuredBuffer_UAV(0),
    };
    nvrhi::BindingLayoutDesc cld = {
        .visibility = nvrhi::ShaderType::Compute,
        .bindings = cldItems,
    };
    nvrhi::BindingLayoutHandle computeLayout = nvrhi::createBindingLayout(dev, cld);

    nvrhi::BindingSetItem csdItems[] = {
        nvrhi::BindingSetItem::PushConstants(0, sizeof(Push)),
        nvrhi::BindingSetItem::StructuredBuffer_SRV(0, in.Get()),
        nvrhi::BindingSetItem::StructuredBuffer_UAV(0, out.Get()),
    };
    nvrhi::BindingSetDesc csd = {
        .bindings = csdItems,
    };
    
    nvrhi::BindingSetHandle computeSet = nvrhi::createBindingSet(dev, csd, computeLayout.Get());

    nvrhi::ComputePipelineDesc cpd = {
        .CS = CreateShaderFromBytecode(dev, "cs", nvrhi::ShaderType::Compute, g_feature_test_cs_dxbc, sizeof(g_feature_test_cs_dxbc)),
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

    nvrhi::BindingLayoutItem gldItems[] = { nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Push)) };
    nvrhi::BindingLayoutDesc gld = {
        .visibility = nvrhi::ShaderType::All,
        .bindings = gldItems
    };

    nvrhi::BindingLayoutHandle drawLayout = nvrhi::createBindingLayout(dev, gld);
    nvrhi::BindingSetItem gsdItems[] = { nvrhi::BindingSetItem::PushConstants(0, sizeof(Push)) };
    nvrhi::BindingSetDesc gsd = {
        .bindings = gsdItems
    };
    nvrhi::BindingSetHandle drawSet = nvrhi::createBindingSet(dev, gsd, drawLayout.Get());

    nvrhi::GraphicsPipelineDesc pd;
    pd.VS = CreateShaderFromBytecode(dev, "vsFull", nvrhi::ShaderType::Vertex, g_feature_test_vsFull_dxbc, sizeof(g_feature_test_vsFull_dxbc));
    pd.PS = CreateShaderFromBytecode(dev, "psPush", nvrhi::ShaderType::Pixel, g_feature_test_psPush_dxbc, sizeof(g_feature_test_psPush_dxbc));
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
    ipd.VS = CreateShaderFromBytecode(dev, "vsInst", nvrhi::ShaderType::Vertex, g_feature_test_vsInst_dxbc, sizeof(g_feature_test_vsInst_dxbc));
    ipd.PS = CreateShaderFromBytecode(dev, "psInst", nvrhi::ShaderType::Pixel, g_feature_test_psInst_dxbc, sizeof(g_feature_test_psInst_dxbc));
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

// Resources must keep their own copy of the desc strings, so the caller memory is overwritten here
static void TestDescStrings(nvrhi::Device* dev)
{
    char text[] = "keptXXXX";
    const StringView name(text, 4); // no terminator after the view

    nvrhi::BufferDesc bufferDesc;
    bufferDesc.byteSize = 16;
    bufferDesc.debugName = name;
    nvrhi::BufferHandle buffer = nvrhi::createBuffer(dev, bufferDesc);

    nvrhi::TextureDesc textureDesc;
    textureDesc.debugName = name;
    textureDesc.format = nvrhi::Format::RGBA8_UNORM;
    nvrhi::TextureHandle texture = nvrhi::createTexture(dev, textureDesc);

    nvrhi::ShaderDesc shaderDesc;
    shaderDesc.shaderType = nvrhi::ShaderType::Vertex;
    shaderDesc.debugName = name;
    nvrhi::ShaderHandle shader = nvrhi::createShader(dev, shaderDesc, g_feature_test_vsFull_dxbc, sizeof(g_feature_test_vsFull_dxbc));

    char semantic[] = "POSITION";
    nvrhi::VertexAttributeDesc attribute;
    attribute.name = semantic;
    attribute.format = nvrhi::Format::RGB32_FLOAT;
    attribute.elementStride = 12;
    nvrhi::InputLayoutHandle layout = nvrhi::createInputLayout(dev, &attribute, 1, shader.Get());

    Check("desc string resources are created", buffer && texture && shader && layout);
    if (!buffer || !texture || !shader || !layout)
        return;

    memset(text, '?', sizeof(text) - 1);
    memset(semantic, '?', sizeof(semantic) - 1);

    Check("buffer keeps debugName", nvrhi::getDesc(buffer.Get()).debugName == "kept");
    Check("texture keeps debugName", nvrhi::getDesc(texture.Get()).debugName == "kept");
    Check("shader keeps debugName and entryName",
        nvrhi::getDesc(shader.Get()).debugName == "kept" && nvrhi::getDesc(shader.Get()).entryName == "main");
    Check("input layout keeps attribute name", nvrhi::getAttributeDesc(layout.Get(), 0)->name == "POSITION");

    nvrhi::BindingLayoutItem layoutItems[] = { nvrhi::BindingLayoutItem::ConstantBuffer(0) };
    nvrhi::BindingLayoutDesc layoutDesc = { .visibility = nvrhi::ShaderType::All, .bindings = layoutItems };
    nvrhi::BindingLayoutHandle bindingLayout = nvrhi::createBindingLayout(dev, layoutDesc);
    layoutItems[0].slot = 1;
    Check("binding layout keeps bindings", nvrhi::getDesc(bindingLayout.Get())->bindings[0].slot == 0);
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

            nvrhi::BindingLayoutItem ldItems[] = {
                nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0),
                nvrhi::BindingLayoutItem::Texture_SRV(1),
                nvrhi::BindingLayoutItem::Sampler(0),
            };
            nvrhi::BindingLayoutDesc ld = {
                .visibility = nvrhi::ShaderType::Pixel,
                .bindings = ldItems
            };
            nvrhi::BindingLayoutHandle layout = nvrhi::createBindingLayout(dev, ld);

            nvrhi::BindingSetItem sdItems[] = {
                nvrhi::BindingSetItem::StructuredBuffer_SRV(0, buffer),
                nvrhi::BindingSetItem::Texture_SRV(1, texture),
                nvrhi::BindingSetItem::Sampler(0, sampler),
            };
            nvrhi::BindingSetDesc sd = {
                .bindings = sdItems
            };
            set = nvrhi::createBindingSet(dev, sd, layout);
            alive = nvrhi::getLiveResourceCount();
        }
        Check("binding set keeps resources", set && nvrhi::getLiveResourceCount() == alive);
    }
    Check("released with the binding set", nvrhi::getLiveResourceCount() == before);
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
    if (atomicLoad(&state.slow))
    {
        atomicStore(&state.slow, 0);
        Core::OS::SleepSeconds(0.5);
    }

    if (event == Core::FileSystem::FileWatcherEvent_Overflow)
        atomicStore(&state.overflow, 1);
    if (pathFileName(file) != "watched.txt")
        return;
    if (event == Core::FileSystem::FileWatcherEvent_Added)
        atomicStore(&state.added, 1);
    if (event == Core::FileSystem::FileWatcherEvent_Modified)
        atomicStore(&state.modified, 1);
}

static bool WaitFor(const volatile int32* flag)
{
    for (int i = 0; i < 200 && !atomicLoad(flag); i++)
        Core::OS::SleepSeconds(0.01);
    return atomicLoad(flag) != 0;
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
    thread.start(ScratchOnThread, &other);
    thread.join();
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

    Check("path helpers", pathFileName("a/b.tar.gz") == "b.tar.gz" && pathExtension("a/b.tar.gz") == ".gz" && pathStem("a/b.txt") == "b" && pathParent("a/b.txt") == "a");

    ArenaScope scratch(ScratchBegin());
    StringView executable = fs::ExecutablePath(scratch);
    StringView root = PushPathJoin(scratch, pathParent(executable), "feature-test-\xC3\xA9\xD8\xAA");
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
            watcher.Start(copyOfSource, false, OnFileChange, &state);
            watcher.Stop();
            ArenaTempEnd(temp);
            PushString(scratch, "overwrites the popped path, which the watcher must not point to");
        }
        Check("watcher stops right after start", true);
        Check("watcher keeps its own target", watcher.target == source);

        watcher.Start(watcher.target, false, OnFileChange, &state);
        Check("watcher restarts with its own target", watcher.target == source);
        watcher.Stop();

        watcher.Start(source, false, OnFileChange, &state);
        Core::OS::SleepSeconds(0.2); // the thread issues its first read

        StringView watched = PushPathJoin(scratch, source, "watched.txt");
        fs::WriteBinaryFile(watched, "a", 1);
        Check("watcher reports an added file", WaitFor(&state.added));
        Core::OS::SleepSeconds(0.1);
        fs::WriteBinaryFile(watched, "ab", 2);
        Check("watcher reports a modified file", WaitFor(&state.modified));

        atomicStore(&state.slow, 1);
        for (int i = 0; i < 500; i++)
        {
            ArenaTemp temp = ArenaTempBegin(scratch);
            StringView name = PushFormat(scratch, "overflow-file-number-%d.txt", i);
            StringView path = PushPathJoin(scratch, source, name);
            fs::WriteBinaryFile(path, "x", 1);
            ArenaTempEnd(temp);
        }
        Check("watcher reports overflow", WaitFor(&state.overflow));
        watcher.Stop();
    }

    Slice<StringView> names;
    Check("list more than one chunk of names", fs::ListDirectory(scratch, source, names) && names.count >= 500);
    Check("path join", PushPathJoin(scratch, "C:", "a") == "C:a" && PushPathJoin(scratch, "a/", "b") == "a/b" && PushPathJoin(scratch, "a", "/b") == "/b");

    // past MAX_PATH needs the \\?\ prefix and backslashes only
    Slice<char> segment = PushSlice<char>(scratch, 150);
    memset(segment.data, 'a', segment.count);
    StringView longBase = PushFormat(scratch, "\\\\?\\%.*s", (int)root.size(), root.data());
    for (size_t i = 4; i < longBase.size(); i++)
        if (longBase[i] == '/')
            const_cast<char*>(longBase.data())[i] = '\\';
    StringView first = PushFormat(scratch, "%.*s\\%.*s", (int)longBase.size(), longBase.data(), 150, segment.data);
    StringView second = PushFormat(scratch, "%.*s\\%.*s", (int)first.size(), first.data(), 150, segment.data);
    bool longWritten = fs::MakeDirectory(first) && fs::MakeDirectory(second);
    StringView longFile = PushFormat(scratch, "%.*s\\text.txt", (int)second.size(), second.data());
    longWritten = longWritten && fs::WriteBinaryFile(longFile, "long", 4);
    Check("path longer than 260 characters", longWritten && fs::ReadTextFile(scratch, longFile, text) && text == "long");
    fs::RemovePath(longFile);
    fs::RemovePath(second);
    fs::RemovePath(first);

    Check("command line", Core::OS::GetCommandLineUtf8(scratch).count >= 1);
    StringView family = Core::OS::QuerySystemFontFamilyName(scratch);
    Check("system font name", !family.empty());
    Core::OS::FontInfo font = Core::OS::QueryFont(scratch, family, 400, false);
    Check("system font file", fs::Exists(font.filePath));

    Counter counter;
    Thread threads[4];
    for (Thread& thread : threads)
        thread.start(Count, &counter);
    for (Thread& thread : threads)
        thread.join();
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
    desc.deviceDesc.api = nvrhi::GraphicsAPI::D3D11;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    {
        nvrhi::DeviceHandle dev = Core::RHI::GetDevice();
        RunTests(dev.Get());
        TestLifetimes(dev.Get());
        TestDescStrings(dev.Get());
        TestArena();
        TestContainers();
        TestEngine();
    }
    delete app;

    // includes the engine's D3D11 leak report from the device teardown
    Check("no NVRHI errors or device leaks", g_Errors == 0);
    Check("no leaked NVRHI resources", nvrhi::getLiveResourceCount() == 0);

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
