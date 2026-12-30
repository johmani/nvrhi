/*
* Copyright (c) 2014-2021, NVIDIA CORPORATION. All rights reserved.
*
* Permission is hereby granted, free of charge, to any person obtaining a
* copy of this software and associated documentation files (the "Software"),
* to deal in the Software without restriction, including without limitation
* the rights to use, copy, modify, merge, publish, distribute, sublicense,
* and/or sell copies of the Software, and to permit persons to whom the
* Software is furnished to do so, subject to the following conditions:
*
* The above copyright notice and this permission notice shall be included in
* all copies or substantial portions of the Software.
*
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
* THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
* FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
* DEALINGS IN THE SOFTWARE.
*/

#include "d3d11-backend.h"

#ifdef NVRHI_BACKEND_D3D11

#include <nvrhi/utils.h>

namespace nvrhi::d3d11
{
    void Context::error(StringView message) const
    {
        // the callback needs a terminator, which a view may not have
        ArenaScope scratch(ScratchBegin());
        const StringView text = PushString(scratch, message);
        sendMessage(messageCallback, MessageSeverity::Error, text.data());
    }

    void Context::errorf(const char* fmt, ...) const
    {
        ArenaScope scratch(ScratchBegin());
        va_list args;
        va_start(args, fmt);
        const StringView text = PushFormatV(scratch, fmt, args);
        va_end(args);
        sendMessage(messageCallback, MessageSeverity::Error, text.data());
    }

    void SetDebugName(ID3D11DeviceChild* pObject, StringView name)
    {
        D3D_SET_OBJECT_NAME_N_A(pObject, UINT(name.size()), name.data());
    }

    DeviceHandle createDevice(const DeviceDesc& desc)
    {
        Device* device = new Device(desc);
        return DeviceHandle::Create(device);
    }

} // namespace nvrhi::d3d11


namespace nvrhi
{
    Device::Device(const d3d11::DeviceDesc& desc)
    {
        ArenaDesc cacheDesc;
        cacheDesc.name = "d3d11 state cache";
        m_CacheArena = ArenaAlloc(cacheDesc);

        m_Context.messageCallback = desc.messageCallback;
        m_Context.immediateContext = desc.context;
        m_Context.immediateContext->QueryInterface(IID_PPV_ARGS(&m_Context.immediateContext1));
        desc.context->GetDevice(&m_Context.device);

#if NVRHI_D3D11_WITH_NVAPI
        m_Context.nvapiAvailable = NvAPI_Initialize() == NVAPI_OK;

        if (m_Context.nvapiAvailable)
        {
            NV_QUERY_SINGLE_PASS_STEREO_SUPPORT_PARAMS stereoParams{};
            stereoParams.version = NV_QUERY_SINGLE_PASS_STEREO_SUPPORT_PARAMS_VER;

            if (NvAPI_D3D_QuerySinglePassStereoSupport(m_Context.device, &stereoParams) == NVAPI_OK && stereoParams.bSinglePassStereoSupported)
            {
                m_SinglePassStereoSupported = true;
            }

            // There is no query for HLSL extension UAV support, so query support for the oldest instruction available.
            bool supported = false;
            if (NvAPI_D3D11_IsNvShaderExtnOpCodeSupported(m_Context.device, NV_EXTN_OP_SHFL, &supported) == NVAPI_OK && supported)
            {
                m_HlslExtensionsSupported = true;
            }

            // There is no query for FastGS, so query support for FP16 atomics as a proxy.
            // Both features were introduced in the same architecture (Maxwell).
            supported = false;
            if (NvAPI_D3D11_IsNvShaderExtnOpCodeSupported(m_Context.device, NV_EXTN_OP_FP16_ATOMIC, &supported) == NVAPI_OK && supported)
            {
                m_FastGeometryShaderSupported = true;
            }
        }
#endif


        D3D11_BUFFER_DESC bufferDesc = {};
        bufferDesc.ByteWidth = c_MaxPushConstantSize;
        bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.CPUAccessFlags = 0;
        const HRESULT res = m_Context.device->CreateBuffer(&bufferDesc, nullptr, &m_Context.pushConstantBuffer);

        if (FAILED(res))
        {
            m_Context.errorf("CreateBuffer call failed for the push constants buffer, HRESULT = 0x%08x", (unsigned)res);
        }

        m_ImmediateCommandList = CommandListHandle::Create(new CommandList(m_Context, this, CommandListParameters()));
    }

    Device::~Device()
    {
        m_ImmediateCommandList = nullptr;

        MapEach(m_BlendStates, [](size_t, ID3D11BlendState* state) { state->Release(); });
        MapEach(m_DepthStencilStates, [](size_t, ID3D11DepthStencilState* state) { state->Release(); });
        MapEach(m_RasterizerStates, [](size_t, ID3D11RasterizerState* state) { state->Release(); });
        ArenaRelease(m_CacheArena);
    }

    GraphicsAPI getGraphicsAPI(Device* device)
    {
        return GraphicsAPI::D3D11;
    }

    Object getNativeObject(Device* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::D3D11_Device:
            return Object(object->m_Context.device);
        case ObjectTypes::D3D11_DeviceContext:
            return Object(object->m_Context.immediateContext);
        case ObjectTypes::Nvrhi_D3D11_Device:
            return Object(static_cast<void*>(object));
        default:
            return nullptr;
        }
    }

    HeapHandle createHeap(Device* device, const HeapDesc&)
    {
        utils::NotSupported();
        return nullptr;
    }

    CommandListHandle createCommandList(Device* device, const CommandListParameters& params)
    {
        if (!params.enableImmediateExecution)
        {
            device->m_Context.error("Deferred command lists are not supported by the D3D11 backend.");
            return nullptr;
        }

        if (params.queueType != CommandQueue::Graphics)
        {
            device->m_Context.error("Non-graphics queues are not supported by the D3D11 backend.");
            return nullptr;
        }

        return device->m_ImmediateCommandList;
    }

    void getTextureTiling(Device* device, Texture* texture, uint32* numTiles, PackedMipDesc* desc, TileShape* tileShape, uint32* subresourceTilingsNum, SubresourceTiling* subresourceTilings)
    {
        (void)texture;
        (void)numTiles;
        (void)desc;
        (void)tileShape;
        (void)subresourceTilingsNum;
        (void)subresourceTilings;

        utils::NotSupported();
    }

    void updateTextureTileMappings(Device* device, Texture* texture, const TextureTilesMapping* tileMappings, uint32 numTileMappings, CommandQueue executionQueue)
    {
        (void)texture;
        (void)tileMappings;
        (void)numTileMappings;
        (void)executionQueue;

        utils::NotSupported();
    }

    SamplerFeedbackTextureHandle createSamplerFeedbackTexture(Device* device, Texture* pairedTexture, const SamplerFeedbackTextureDesc& desc)
    {
        (void)pairedTexture;
        (void)desc;

        utils::NotSupported();

        return nullptr;
    }

    SamplerFeedbackTextureHandle createSamplerFeedbackForNativeTexture(Device* device, ObjectType objectType, Object texture, Texture* pairedTexture)
    {
        (void)objectType;
        (void)texture;
        (void)pairedTexture;

        utils::NotSupported();

        return nullptr;
    }

    bool queryFeatureSupport(Device* device, Feature feature, void* pInfo, size_t infoSize)
    {
        (void)pInfo;
        (void)infoSize;

        switch (feature)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case Feature::DeferredCommandLists:
            return false;
        case Feature::SinglePassStereo:
            return device->m_SinglePassStereoSupported;
        case Feature::FastGeometryShader:
            return device->m_FastGeometryShaderSupported;
        case Feature::ConservativeRasterization:
#if NVRHI_D3D11_WITH_NVAPI
            return true;
#else
            return false;
#endif
        case Feature::ConstantBufferRanges:
            return device->m_Context.immediateContext1 != nullptr;
        case Feature::HlslExtensionUAV:
            return device->m_HlslExtensionsSupported;
        default:
            return false;
        }
    }

    FormatSupport queryFormatSupport(Device* device, Format format)
    {
        const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(format);

        FormatSupport result = FormatSupport::None;

        UINT flags = 0;
        device->m_Context.device->CheckFormatSupport(formatMapping.rtvFormat, &flags);

        if (flags & D3D11_FORMAT_SUPPORT_BUFFER)
            result = result | FormatSupport::Buffer;
        if (flags & (D3D11_FORMAT_SUPPORT_TEXTURE1D | D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_TEXTURE3D | D3D11_FORMAT_SUPPORT_TEXTURECUBE))
            result = result | FormatSupport::Texture;
        if (flags & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL)
            result = result | FormatSupport::DepthStencil;
        if (flags & D3D11_FORMAT_SUPPORT_RENDER_TARGET)
            result = result | FormatSupport::RenderTarget;
        if (flags & D3D11_FORMAT_SUPPORT_BLENDABLE)
            result = result | FormatSupport::Blendable;

        if (formatMapping.srvFormat != formatMapping.rtvFormat)
        {
            flags = 0;
            device->m_Context.device->CheckFormatSupport(formatMapping.srvFormat, &flags);
        }

        if (flags & D3D11_FORMAT_SUPPORT_IA_INDEX_BUFFER)
            result = result | FormatSupport::IndexBuffer;
        if (flags & D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER)
            result = result | FormatSupport::VertexBuffer;
        if (flags & D3D11_FORMAT_SUPPORT_SHADER_LOAD)
            result = result | FormatSupport::ShaderLoad;
        if (flags & D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)
            result = result | FormatSupport::ShaderSample;

        D3D11_FEATURE_DATA_FORMAT_SUPPORT2 featureData = {};
        featureData.InFormat = formatMapping.srvFormat;

        device->m_Context.device->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2, &featureData, sizeof(featureData));

        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_ATOMIC_ADD)
            result = result | FormatSupport::ShaderAtomic;
        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD)
            result = result | FormatSupport::ShaderUavLoad;
        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_TYPED_STORE)
            result = result | FormatSupport::ShaderUavStore;

        return result;
    }

    rt::PipelineHandle createRayTracingPipeline(Device* device, const rt::PipelineDesc&)
    {
        return nullptr;
    }

    rt::OpacityMicromapHandle createOpacityMicromap(Device* device, const rt::OpacityMicromapDesc&)
    {
        utils::NotSupported();
        return nullptr;
    }

    rt::AccelStructHandle createAccelStruct(Device* device, const rt::AccelStructDesc&)
    {
        return nullptr;
    }

    bool queryTopLevelAccelStructPrebuildInfo(Device* device, const rt::AccelStructDesc&,
        uint32, rt::AccelStructPrebuildInfo&)
    {
        utils::NotSupported();
        return false;
    }

    MemoryRequirements getAccelStructMemoryRequirements(Device* device, rt::AccelStruct*)
    {
        utils::NotSupported();
        return MemoryRequirements();
    }

    rt::cluster::OperationSizeInfo getClusterOperationSizeInfo(Device* device, const rt::cluster::OperationParams&)
    {
        utils::NotSupported();
        return rt::cluster::OperationSizeInfo();
    }

    bool bindAccelStructMemory(Device* device, rt::AccelStruct*, Heap*, uint64)
    {
        utils::NotSupported();
        return false;
    }

    MeshletPipelineHandle createMeshletPipeline(Device* device, const MeshletPipelineDesc&, FramebufferInfo const&)
    {
        utils::NotSupported();
        return nullptr;
    }

    MeshletPipelineHandle createMeshletPipeline(Device* device, const MeshletPipelineDesc&, Framebuffer*)
    {
        utils::NotSupported();
        return nullptr;
    }

    bool waitForIdle(Device* device)
    {
        if (!device->m_WaitForIdleQuery)
        {
            device->m_WaitForIdleQuery = createEventQuery(device);
        }

        if (!device->m_WaitForIdleQuery)
            return false;

        setEventQuery(device, device->m_WaitForIdleQuery, CommandQueue::Graphics);
        waitEventQuery(device, device->m_WaitForIdleQuery);
        resetEventQuery(device, device->m_WaitForIdleQuery);
        return true;
    }

    CommandListLifetimeTrackerHandle createCommandListLifetimeTracker(Device* device, CommandQueue executionQueue)
    {
        (void)executionQueue;
        device->m_Context.error("CommandListLifetimeTracker is not supported by the D3D11 backend.");
        return nullptr;
    }

    SamplerHandle createSampler(Device* device, const SamplerDesc& d)
    {
        D3D11_SAMPLER_DESC desc11;

        UINT reductionType = d3d11::convertSamplerReductionType(d.reductionType);

        if (d.maxAnisotropy > 1.0f)
        {
            desc11.Filter = D3D11_ENCODE_ANISOTROPIC_FILTER(reductionType);
        }
        else
        {
            desc11.Filter = D3D11_ENCODE_BASIC_FILTER(
                d.minFilter ? D3D11_FILTER_TYPE_LINEAR : D3D11_FILTER_TYPE_POINT,
                d.magFilter ? D3D11_FILTER_TYPE_LINEAR : D3D11_FILTER_TYPE_POINT,
                d.mipFilter ? D3D11_FILTER_TYPE_LINEAR : D3D11_FILTER_TYPE_POINT,
                reductionType);
        }

        desc11.AddressU = d3d11::convertSamplerAddressMode(d.addressU);
        desc11.AddressV = d3d11::convertSamplerAddressMode(d.addressV);
        desc11.AddressW = d3d11::convertSamplerAddressMode(d.addressW);

        desc11.MipLODBias = d.mipBias;
        desc11.MaxAnisotropy = max((UINT)d.maxAnisotropy, 1U);
        desc11.ComparisonFunc = D3D11_COMPARISON_LESS;
        desc11.BorderColor[0] = d.borderColor.r;
        desc11.BorderColor[1] = d.borderColor.g;
        desc11.BorderColor[2] = d.borderColor.b;
        desc11.BorderColor[3] = d.borderColor.a;
        desc11.MinLOD = 0;
        desc11.MaxLOD = D3D11_FLOAT32_MAX;

        d3d11::ComPtr<ID3D11SamplerState> sState;
        const HRESULT res = device->m_Context.device->CreateSamplerState(&desc11, &sState);
        if (FAILED(res))
        {
            device->m_Context.errorf("CreateSamplerState call failed, HRESULT = 0x%08x", (unsigned)res);
            return nullptr;
        }

        Sampler* sampler = new Sampler();
        sampler->sampler = sState;
        sampler->desc = d;
        return SamplerHandle::Create(sampler);
    }

    coopvec::DeviceFeatures queryCoopVecFeatures(Arena* arena, Device* device)
    {
        utils::NotSupported();
        return coopvec::DeviceFeatures();
    }

    coopvec::MatMulFormatSupport queryCoopVecMatMulFormatSupport(Device* device, const coopvec::MatMulFormatCombo&)
    {
        utils::NotSupported();
        return coopvec::MatMulFormatSupport{};
    }

    coopvec::TrainingFormatSupport queryCoopVecTrainingFormatSupport(Device* device, coopvec::DataType)
    {
        utils::NotSupported();
        return coopvec::TrainingFormatSupport{};
    }

    size_t getCoopVecMatrixSize(Device* device, coopvec::DataType, coopvec::MatrixLayout, int, int)
    {
        utils::NotSupported();
        return 0;
    }

    //////////////////////////////////////////////////////////////////////////
    // Reference counting
    //////////////////////////////////////////////////////////////////////////

    uint32 AddRef(Texture* resource)          { return d3d11::addRefImpl(resource); }
    uint32 Release(Texture* resource)         { return d3d11::releaseImpl(resource); }
    uint32 AddRef(StagingTexture* resource)   { return d3d11::addRefImpl(resource); }
    uint32 Release(StagingTexture* resource)  { return d3d11::releaseImpl(resource); }
    uint32 AddRef(Buffer* resource)           { return d3d11::addRefImpl(resource); }
    uint32 Release(Buffer* resource)          { return d3d11::releaseImpl(resource); }
    uint32 AddRef(Shader* resource)           { return d3d11::addRefImpl(resource); }
    uint32 Release(Shader* resource)          { return d3d11::releaseImpl(resource); }
    uint32 AddRef(Sampler* resource)          { return d3d11::addRefImpl(resource); }
    uint32 Release(Sampler* resource)         { return d3d11::releaseImpl(resource); }
    uint32 AddRef(EventQuery* resource)       { return d3d11::addRefImpl(resource); }
    uint32 Release(EventQuery* resource)      { return d3d11::releaseImpl(resource); }
    uint32 AddRef(TimerQuery* resource)       { return d3d11::addRefImpl(resource); }
    uint32 Release(TimerQuery* resource)      { return d3d11::releaseImpl(resource); }
    uint32 AddRef(InputLayout* resource)      { return d3d11::addRefImpl(resource); }
    uint32 Release(InputLayout* resource)     { return d3d11::releaseImpl(resource); }
    uint32 AddRef(Framebuffer* resource)      { return d3d11::addRefImpl(resource); }
    uint32 Release(Framebuffer* resource)     { return d3d11::releaseImpl(resource); }
    uint32 AddRef(GraphicsPipeline* resource) { return d3d11::addRefImpl(resource); }
    uint32 Release(GraphicsPipeline* resource){ return d3d11::releaseImpl(resource); }
    uint32 AddRef(ComputePipeline* resource)  { return d3d11::addRefImpl(resource); }
    uint32 Release(ComputePipeline* resource) { return d3d11::releaseImpl(resource); }
    uint32 AddRef(BindingLayout* resource)    { return d3d11::addRefImpl(resource); }
    uint32 Release(BindingLayout* resource)   { return d3d11::releaseImpl(resource); }
    uint32 AddRef(BindingSet* resource)       { return d3d11::addRefImpl(resource); }
    uint32 Release(BindingSet* resource)      { return d3d11::releaseImpl(resource); }
    uint32 AddRef(CommandList* resource)      { return d3d11::addRefImpl(resource); }
    uint32 Release(CommandList* resource)     { return d3d11::releaseImpl(resource); }
    uint32 AddRef(Device* resource)           { return d3d11::addRefImpl(resource); }
    uint32 Release(Device* resource)          { return d3d11::releaseImpl(resource); }

    uint32 getLiveResourceCount()
    {
#ifndef NDEBUG
        return uint32(d3d11::g_LiveResources);
#else
        return 0;
#endif
    }

    //////////////////////////////////////////////////////////////////////////
    // Unsupported types in D3D11
    //////////////////////////////////////////////////////////////////////////

    uint32 AddRef(Heap*)                                 { UNREACHABLE(); }
    uint32 Release(Heap*)                                { UNREACHABLE(); }
    uint32 AddRef(SamplerFeedbackTexture*)               { UNREACHABLE(); }
    uint32 Release(SamplerFeedbackTexture*)              { UNREACHABLE(); }
    uint32 AddRef(ShaderLibrary*)                        { UNREACHABLE(); }
    uint32 Release(ShaderLibrary*)                       { UNREACHABLE(); }
    uint32 AddRef(MeshletPipeline*)                      { UNREACHABLE(); }
    uint32 Release(MeshletPipeline*)                     { UNREACHABLE(); }
    uint32 AddRef(CommandListLifetimeTracker*)           { UNREACHABLE(); }
    uint32 Release(CommandListLifetimeTracker*)          { UNREACHABLE(); }

    const HeapDesc& getDesc(Heap*)                              { UNREACHABLE(); }
    const SamplerFeedbackTextureDesc& getDesc(SamplerFeedbackTexture*) { UNREACHABLE(); }
    TextureHandle getPairedTexture(SamplerFeedbackTexture*)     { UNREACHABLE(); }
    void getBytecode(ShaderLibrary*, const void**, size_t*)     { UNREACHABLE(); }
    ShaderHandle getShader(ShaderLibrary*, const char*, ShaderType) { UNREACHABLE(); }
    uint32 getCapacity(DescriptorTable*)                        { UNREACHABLE(); }
    uint32 getFirstDescriptorIndexInHeap(DescriptorTable*)      { UNREACHABLE(); }
    const MeshletPipelineDesc& getDesc(MeshletPipeline*)        { UNREACHABLE(); }
    const FramebufferInfo& getFramebufferInfo(MeshletPipeline*) { UNREACHABLE(); }
    void runGarbageCollection(CommandListLifetimeTracker*)      { UNREACHABLE(); }

    namespace rt
    {
        uint32 AddRef(OpacityMicromap*)                  { UNREACHABLE(); }
        uint32 Release(OpacityMicromap*)                 { UNREACHABLE(); }
        uint32 AddRef(AccelStruct*)                      { UNREACHABLE(); }
        uint32 Release(AccelStruct*)                     { UNREACHABLE(); }
        uint32 AddRef(ShaderTable*)                      { UNREACHABLE(); }
        uint32 Release(ShaderTable*)                     { UNREACHABLE(); }
        uint32 AddRef(Pipeline*)                         { UNREACHABLE(); }
        uint32 Release(Pipeline*)                        { UNREACHABLE(); }

        const OpacityMicromapDesc& getDesc(OpacityMicromap*)    { UNREACHABLE(); }
        bool isCompacted(OpacityMicromap*)                      { UNREACHABLE(); }
        uint64 getDeviceAddress(OpacityMicromap*)               { UNREACHABLE(); }

        const AccelStructDesc& getDesc(AccelStruct*)            { UNREACHABLE(); }
        bool isCompacted(AccelStruct*)                          { UNREACHABLE(); }
        uint64 getDeviceAddress(AccelStruct*)                   { UNREACHABLE(); }

        ShaderTableDesc const& getDesc(ShaderTable*)            { UNREACHABLE(); }
        uint32 getNumEntries(ShaderTable*)                      { UNREACHABLE(); }
        Pipeline* getPipeline(ShaderTable*)                     { UNREACHABLE(); }
        void setRayGenerationShader(ShaderTable*, const char*, BindingSet*) { UNREACHABLE(); }
        int addMissShader(ShaderTable*, const char*, BindingSet*)           { UNREACHABLE(); }
        int addHitGroup(ShaderTable*, const char*, BindingSet*)             { UNREACHABLE(); }
        int addCallableShader(ShaderTable*, const char*, BindingSet*)       { UNREACHABLE(); }
        void clearMissShaders(ShaderTable*)                     { UNREACHABLE(); }
        void clearHitShaders(ShaderTable*)                      { UNREACHABLE(); }
        void clearCallableShaders(ShaderTable*)                 { UNREACHABLE(); }

        const PipelineDesc& getDesc(Pipeline*)                  { UNREACHABLE(); }
        ShaderTableHandle createShaderTable(Pipeline*, ShaderTableDesc const&) { UNREACHABLE(); }
    }

    ShaderLibraryHandle createShaderLibrary(Device*, const void*, size_t) { return nullptr; }
    uint64 executeCommandLists(Device*, CommandList* const*, size_t, CommandQueue) { return 0; }
    void queueWaitForCommandList(Device*, CommandQueue, CommandQueue, uint64) { }
    void runGarbageCollection(Device*) { }
    Object getNativeQueue(Device*, ObjectType, CommandQueue) { return nullptr; }
    MessageCallback getMessageCallback(Device* device) { return device->m_Context.messageCallback; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
