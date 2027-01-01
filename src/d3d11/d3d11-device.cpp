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

namespace RHI::D3D11
{
    void ContextError(const Context& context, StringView message)
    {
        // the callback needs a terminator, which a view may not have
        ArenaScope scratch(ScratchBegin());
        const StringView text = PushString(scratch, message);
        ReportMessage(context.messageCallback, MessageSeverity_Error, text.data);
    }

    void ContextErrorf(const Context& context, const char* fmt, ...)
    {
        ArenaScope scratch(ScratchBegin());
        va_list args;
        va_start(args, fmt);
        const StringView text = PushFormatV(scratch, fmt, args);
        va_end(args);
        ReportMessage(context.messageCallback, MessageSeverity_Error, text.data);
    }

    void SetDebugName(ID3D11DeviceChild* pObject, StringView name)
    {
        D3D_SET_OBJECT_NAME_N_A(pObject, UINT(name.size), name.data);
    }

    DeviceHandle createDevice(const DeviceDesc& desc)
    {
        Device* device = new Device(desc);
        return DeviceHandle::Create(device);
    }

} // namespace nvrhi::d3d11


namespace RHI
{
    Device::Device(const D3D11::DeviceDesc& desc)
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
            ContextErrorf(m_Context, "CreateBuffer call failed for the push constants buffer, HRESULT = 0x%08x", (unsigned)res);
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

    GraphicsAPI GetGraphicsAPI(Device* device)
    {
        return GraphicsAPI_D3D11;
    }

    Object GetNativeObject(Device* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::c_D3D11_Device:
            return Object(object->m_Context.device);
        case ObjectTypes::c_D3D11_DeviceContext:
            return Object(object->m_Context.immediateContext);
        case ObjectTypes::c_Nvrhi_D3D11_Device:
            return Object(static_cast<void*>(object));
        default:
            return nullptr;
        }
    }

    HeapHandle CreateHeap(Device* device, const HeapDesc&)
    {
        Utils::NotSupported();
        return nullptr;
    }

    CommandListHandle CreateCommandList(Device* device, const CommandListParameters& params)
    {
        if (!params.enableImmediateExecution)
        {
            ContextError(device->m_Context, "Deferred command lists are not supported by the D3D11 backend.");
            return nullptr;
        }

        if (params.queueType != CommandQueue_Graphics)
        {
            ContextError(device->m_Context, "Non-graphics queues are not supported by the D3D11 backend.");
            return nullptr;
        }

        return device->m_ImmediateCommandList;
    }

    void GetTextureTiling(Device* device, Texture* texture, uint32* numTiles, PackedMipDesc* desc, TileShape* tileShape, uint32* subresourceTilingsNum, SubresourceTiling* subresourceTilings)
    {
        (void)texture;
        (void)numTiles;
        (void)desc;
        (void)tileShape;
        (void)subresourceTilingsNum;
        (void)subresourceTilings;

        Utils::NotSupported();
    }

    void UpdateTextureTileMappings(Device* device, Texture* texture, const TextureTilesMapping* tileMappings, uint32 numTileMappings, CommandQueue executionQueue)
    {
        (void)texture;
        (void)tileMappings;
        (void)numTileMappings;
        (void)executionQueue;

        Utils::NotSupported();
    }

    SamplerFeedbackTextureHandle CreateSamplerFeedbackTexture(Device* device, Texture* pairedTexture, const SamplerFeedbackTextureDesc& desc)
    {
        (void)pairedTexture;
        (void)desc;

        Utils::NotSupported();

        return nullptr;
    }

    SamplerFeedbackTextureHandle CreateSamplerFeedbackForNativeTexture(Device* device, ObjectType objectType, Object texture, Texture* pairedTexture)
    {
        (void)objectType;
        (void)texture;
        (void)pairedTexture;

        Utils::NotSupported();

        return nullptr;
    }

    bool QueryFeatureSupport(Device* device, Feature feature, void* pInfo, size_t infoSize)
    {
        (void)pInfo;
        (void)infoSize;

        switch (feature)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case Feature_DeferredCommandLists:
            return false;
        case Feature_SinglePassStereo:
            return device->m_SinglePassStereoSupported;
        case Feature_FastGeometryShader:
            return device->m_FastGeometryShaderSupported;
        case Feature_ConservativeRasterization:
#if NVRHI_D3D11_WITH_NVAPI
            return true;
#else
            return false;
#endif
        case Feature_ConstantBufferRanges:
            return device->m_Context.immediateContext1 != nullptr;
        case Feature_HlslExtensionUAV:
            return device->m_HlslExtensionsSupported;
        default:
            return false;
        }
    }

    FormatSupport QueryFormatSupport(Device* device, Format format)
    {
        const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(format);

        FormatSupport result = FormatSupport_None;

        UINT flags = 0;
        device->m_Context.device->CheckFormatSupport(formatMapping.rtvFormat, &flags);

        if (flags & D3D11_FORMAT_SUPPORT_BUFFER)
            result = result | FormatSupport_Buffer;
        if (flags & (D3D11_FORMAT_SUPPORT_TEXTURE1D | D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_TEXTURE3D | D3D11_FORMAT_SUPPORT_TEXTURECUBE))
            result = result | FormatSupport_Texture;
        if (flags & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL)
            result = result | FormatSupport_DepthStencil;
        if (flags & D3D11_FORMAT_SUPPORT_RENDER_TARGET)
            result = result | FormatSupport_RenderTarget;
        if (flags & D3D11_FORMAT_SUPPORT_BLENDABLE)
            result = result | FormatSupport_Blendable;

        if (formatMapping.srvFormat != formatMapping.rtvFormat)
        {
            flags = 0;
            device->m_Context.device->CheckFormatSupport(formatMapping.srvFormat, &flags);
        }

        if (flags & D3D11_FORMAT_SUPPORT_IA_INDEX_BUFFER)
            result = result | FormatSupport_IndexBuffer;
        if (flags & D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER)
            result = result | FormatSupport_VertexBuffer;
        if (flags & D3D11_FORMAT_SUPPORT_SHADER_LOAD)
            result = result | FormatSupport_ShaderLoad;
        if (flags & D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)
            result = result | FormatSupport_ShaderSample;

        D3D11_FEATURE_DATA_FORMAT_SUPPORT2 featureData = {};
        featureData.InFormat = formatMapping.srvFormat;

        device->m_Context.device->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2, &featureData, sizeof(featureData));

        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_ATOMIC_ADD)
            result = result | FormatSupport_ShaderAtomic;
        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD)
            result = result | FormatSupport_ShaderUavLoad;
        if (featureData.OutFormatSupport2 & D3D11_FORMAT_SUPPORT2_UAV_TYPED_STORE)
            result = result | FormatSupport_ShaderUavStore;

        return result;
    }

    RT::PipelineHandle CreateRayTracingPipeline(Device* device, const RT::PipelineDesc&)
    {
        return nullptr;
    }

    RT::OpacityMicromapHandle CreateOpacityMicromap(Device* device, const RT::OpacityMicromapDesc&)
    {
        Utils::NotSupported();
        return nullptr;
    }

    RT::AccelStructHandle CreateAccelStruct(Device* device, const RT::AccelStructDesc&)
    {
        return nullptr;
    }

    bool QueryTopLevelAccelStructPrebuildInfo(Device* device, const RT::AccelStructDesc&,
        uint32, RT::AccelStructPrebuildInfo&)
    {
        Utils::NotSupported();
        return false;
    }

    MemoryRequirements GetAccelStructMemoryRequirements(Device* device, RT::AccelStruct*)
    {
        Utils::NotSupported();
        return MemoryRequirements();
    }

    RT::Cluster::OperationSizeInfo GetClusterOperationSizeInfo(Device* device, const RT::Cluster::OperationParams&)
    {
        Utils::NotSupported();
        return RT::Cluster::OperationSizeInfo();
    }

    bool BindAccelStructMemory(Device* device, RT::AccelStruct*, Heap*, uint64)
    {
        Utils::NotSupported();
        return false;
    }

    MeshletPipelineHandle CreateMeshletPipeline(Device* device, const MeshletPipelineDesc&, const FramebufferInfo&)
    {
        Utils::NotSupported();
        return nullptr;
    }

    MeshletPipelineHandle CreateMeshletPipeline(Device* device, const MeshletPipelineDesc&, Framebuffer*)
    {
        Utils::NotSupported();
        return nullptr;
    }

    bool WaitForIdle(Device* device)
    {
        if (!device->m_WaitForIdleQuery)
        {
            device->m_WaitForIdleQuery = CreateEventQuery(device);
        }

        if (!device->m_WaitForIdleQuery)
            return false;

        SetEventQuery(device, device->m_WaitForIdleQuery, CommandQueue_Graphics);
        WaitEventQuery(device, device->m_WaitForIdleQuery);
        ResetEventQuery(device, device->m_WaitForIdleQuery);
        return true;
    }

    CommandListLifetimeTrackerHandle CreateCommandListLifetimeTracker(Device* device, CommandQueue executionQueue)
    {
        (void)executionQueue;
        ContextError(device->m_Context, "CommandListLifetimeTracker is not supported by the D3D11 backend.");
        return nullptr;
    }

    SamplerHandle CreateSampler(Device* device, const SamplerDesc& d)
    {
        D3D11_SAMPLER_DESC desc11;

        UINT reductionType = D3D11::convertSamplerReductionType(d.reductionType);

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

        desc11.AddressU = D3D11::convertSamplerAddressMode(d.addressU);
        desc11.AddressV = D3D11::convertSamplerAddressMode(d.addressV);
        desc11.AddressW = D3D11::convertSamplerAddressMode(d.addressW);

        desc11.MipLODBias = d.mipBias;
        desc11.MaxAnisotropy = max((UINT)d.maxAnisotropy, 1U);
        desc11.ComparisonFunc = D3D11_COMPARISON_LESS;
        desc11.BorderColor[0] = d.borderColor.r;
        desc11.BorderColor[1] = d.borderColor.g;
        desc11.BorderColor[2] = d.borderColor.b;
        desc11.BorderColor[3] = d.borderColor.a;
        desc11.MinLOD = 0;
        desc11.MaxLOD = D3D11_FLOAT32_MAX;

        D3D11::ComPtr<ID3D11SamplerState> sState;
        const HRESULT res = device->m_Context.device->CreateSamplerState(&desc11, &sState);
        if (FAILED(res))
        {
            ContextErrorf(device->m_Context, "CreateSamplerState call failed, HRESULT = 0x%08x", (unsigned)res);
            return nullptr;
        }

        Sampler* sampler = new Sampler();
        sampler->sampler = sState;
        sampler->desc = d;
        return SamplerHandle::Create(sampler);
    }

    CoopVec::DeviceFeatures QueryCoopVecFeatures(Arena* arena, Device* device)
    {
        Utils::NotSupported();
        return CoopVec::DeviceFeatures();
    }

    CoopVec::MatMulFormatSupport QueryCoopVecMatMulFormatSupport(Device* device, const CoopVec::MatMulFormatCombo&)
    {
        Utils::NotSupported();
        return CoopVec::MatMulFormatSupport{};
    }

    CoopVec::TrainingFormatSupport QueryCoopVecTrainingFormatSupport(Device* device, CoopVec::DataType)
    {
        Utils::NotSupported();
        return CoopVec::TrainingFormatSupport{};
    }

    size_t GetCoopVecMatrixSize(Device* device, CoopVec::DataType, CoopVec::MatrixLayout, int, int)
    {
        Utils::NotSupported();
        return 0;
    }

    //////////////////////////////////////////////////////////////////////////
    // Reference counting
    //////////////////////////////////////////////////////////////////////////

    uint32 AddRef(Texture* resource)          { return D3D11::addRefImpl(resource); }
    uint32 Release(Texture* resource)         { return D3D11::releaseImpl(resource); }
    uint32 AddRef(StagingTexture* resource)   { return D3D11::addRefImpl(resource); }
    uint32 Release(StagingTexture* resource)  { return D3D11::releaseImpl(resource); }
    uint32 AddRef(Buffer* resource)           { return D3D11::addRefImpl(resource); }
    uint32 Release(Buffer* resource)          { return D3D11::releaseImpl(resource); }
    uint32 AddRef(Shader* resource)           { return D3D11::addRefImpl(resource); }
    uint32 Release(Shader* resource)          { return D3D11::releaseImpl(resource); }
    uint32 AddRef(Sampler* resource)          { return D3D11::addRefImpl(resource); }
    uint32 Release(Sampler* resource)         { return D3D11::releaseImpl(resource); }
    uint32 AddRef(EventQuery* resource)       { return D3D11::addRefImpl(resource); }
    uint32 Release(EventQuery* resource)      { return D3D11::releaseImpl(resource); }
    uint32 AddRef(TimerQuery* resource)       { return D3D11::addRefImpl(resource); }
    uint32 Release(TimerQuery* resource)      { return D3D11::releaseImpl(resource); }
    uint32 AddRef(InputLayout* resource)      { return D3D11::addRefImpl(resource); }
    uint32 Release(InputLayout* resource)     { return D3D11::releaseImpl(resource); }
    uint32 AddRef(Framebuffer* resource)      { return D3D11::addRefImpl(resource); }
    uint32 Release(Framebuffer* resource)     { return D3D11::releaseImpl(resource); }
    uint32 AddRef(GraphicsPipeline* resource) { return D3D11::addRefImpl(resource); }
    uint32 Release(GraphicsPipeline* resource){ return D3D11::releaseImpl(resource); }
    uint32 AddRef(ComputePipeline* resource)  { return D3D11::addRefImpl(resource); }
    uint32 Release(ComputePipeline* resource) { return D3D11::releaseImpl(resource); }
    uint32 AddRef(BindingLayout* resource)    { return D3D11::addRefImpl(resource); }
    uint32 Release(BindingLayout* resource)   { return D3D11::releaseImpl(resource); }
    uint32 AddRef(BindingSet* resource)       { return D3D11::addRefImpl(resource); }
    uint32 Release(BindingSet* resource)      { return D3D11::releaseImpl(resource); }
    uint32 AddRef(CommandList* resource)      { return D3D11::addRefImpl(resource); }
    uint32 Release(CommandList* resource)     { return D3D11::releaseImpl(resource); }
    uint32 AddRef(Device* resource)           { return D3D11::addRefImpl(resource); }
    uint32 Release(Device* resource)          { return D3D11::releaseImpl(resource); }

    uint32 GetLiveResourceCount()
    {
#ifndef NDEBUG
        return uint32(D3D11::g_LiveResources);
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

    const HeapDesc& GetDesc(Heap*)                              { UNREACHABLE(); }
    const SamplerFeedbackTextureDesc& GetDesc(SamplerFeedbackTexture*) { UNREACHABLE(); }
    TextureHandle GetPairedTexture(SamplerFeedbackTexture*)     { UNREACHABLE(); }
    void GetBytecode(ShaderLibrary*, const void**, size_t*)     { UNREACHABLE(); }
    ShaderHandle GetShader(ShaderLibrary*, const char*, ShaderType) { UNREACHABLE(); }
    uint32 GetCapacity(DescriptorTable*)                        { UNREACHABLE(); }
    uint32 GetFirstDescriptorIndexInHeap(DescriptorTable*)      { UNREACHABLE(); }
    const MeshletPipelineDesc& GetDesc(MeshletPipeline*)        { UNREACHABLE(); }
    const FramebufferInfo& GetFramebufferInfo(MeshletPipeline*) { UNREACHABLE(); }
    void RunGarbageCollection(CommandListLifetimeTracker*)      { UNREACHABLE(); }

    namespace RT
    {
        uint32 AddRef(OpacityMicromap*)                  { UNREACHABLE(); }
        uint32 Release(OpacityMicromap*)                 { UNREACHABLE(); }
        uint32 AddRef(AccelStruct*)                      { UNREACHABLE(); }
        uint32 Release(AccelStruct*)                     { UNREACHABLE(); }
        uint32 AddRef(ShaderTable*)                      { UNREACHABLE(); }
        uint32 Release(ShaderTable*)                     { UNREACHABLE(); }
        uint32 AddRef(Pipeline*)                         { UNREACHABLE(); }
        uint32 Release(Pipeline*)                        { UNREACHABLE(); }

        const OpacityMicromapDesc& GetDesc(OpacityMicromap*)    { UNREACHABLE(); }
        bool IsCompacted(OpacityMicromap*)                      { UNREACHABLE(); }
        uint64 GetDeviceAddress(OpacityMicromap*)               { UNREACHABLE(); }

        const AccelStructDesc& GetDesc(AccelStruct*)            { UNREACHABLE(); }
        bool IsCompacted(AccelStruct*)                          { UNREACHABLE(); }
        uint64 GetDeviceAddress(AccelStruct*)                   { UNREACHABLE(); }

        const ShaderTableDesc& GetDesc(ShaderTable*)            { UNREACHABLE(); }
        uint32 GetNumEntries(ShaderTable*)                      { UNREACHABLE(); }
        Pipeline* GetPipeline(ShaderTable*)                     { UNREACHABLE(); }
        void SetRayGenerationShader(ShaderTable*, const char*, BindingSet*) { UNREACHABLE(); }
        int AddMissShader(ShaderTable*, const char*, BindingSet*)           { UNREACHABLE(); }
        int AddHitGroup(ShaderTable*, const char*, BindingSet*)             { UNREACHABLE(); }
        int AddCallableShader(ShaderTable*, const char*, BindingSet*)       { UNREACHABLE(); }
        void ClearMissShaders(ShaderTable*)                     { UNREACHABLE(); }
        void ClearHitShaders(ShaderTable*)                      { UNREACHABLE(); }
        void ClearCallableShaders(ShaderTable*)                 { UNREACHABLE(); }

        const PipelineDesc& GetDesc(Pipeline*)                  { UNREACHABLE(); }
        ShaderTableHandle CreateShaderTable(Pipeline*, const ShaderTableDesc&) { UNREACHABLE(); }
    }

    ShaderLibraryHandle CreateShaderLibrary(Device*, const void*, size_t) { return nullptr; }
    uint64 ExecuteCommandLists(Device*, CommandList* const*, size_t, CommandQueue) { return 0; }
    void QueueWaitForCommandList(Device*, CommandQueue, CommandQueue, uint64) { }
    void RunGarbageCollection(Device*) { }
    Object GetNativeQueue(Device*, ObjectType, CommandQueue) { return nullptr; }
    MessageCallback GetMessageCallback(Device* device) { return device->m_Context.messageCallback; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
