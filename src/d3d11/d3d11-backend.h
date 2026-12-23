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

#pragma once

#include <nvrhi/d3d11.h>
#include <nvrhi/common/resourcebindingmap.h>
#include <nvrhi/utils.h>
#include "../common/dxgi-format.h"

#include <d3d11_1.h>

#ifndef NVRHI_D3D11_WITH_NVAPI
#define NVRHI_D3D11_WITH_NVAPI 0
#endif

#if NVRHI_D3D11_WITH_NVAPI
#include <nvapi.h>
#include <nvShaderExtnEnums.h>
#endif


namespace nvrhi::d3d11
{
    void SetDebugName(ID3D11DeviceChild* pObject, const char* name);

    D3D11_BLEND convertBlendValue(BlendFactor value);
    D3D11_BLEND_OP convertBlendOp(BlendOp value);
    D3D11_STENCIL_OP convertStencilOp(StencilOp value);
    D3D11_COMPARISON_FUNC convertComparisonFunc(ComparisonFunc value);
    D3D_PRIMITIVE_TOPOLOGY convertPrimType(PrimitiveType pt, uint32 controlPoints);
    D3D11_TEXTURE_ADDRESS_MODE convertSamplerAddressMode(SamplerAddressMode mode);
    UINT convertSamplerReductionType(SamplerReductionType reductionType);

    struct Context
    {
        RefCountPtr<ID3D11Device> device;
        RefCountPtr<ID3D11DeviceContext> immediateContext;
        RefCountPtr<ID3D11DeviceContext1> immediateContext1;
        RefCountPtr<ID3D11Buffer> pushConstantBuffer;
        IMessageCallback* messageCallback = nullptr;
        bool nvapiAvailable = false;

        void error(const String& message) const;
    };

    class Texture : public RefCounter<ITexture>
    {
    public:
        TextureDesc desc;
        RefCountPtr<ID3D11Resource> resource;
        HANDLE sharedHandle = nullptr;

        Texture(const Context& context) : m_Context(context) { }
        bool queryMemoryRequirements(MemoryRequirements&) override { utils::NotSupported(); return false; }
        Object getNativeObject(ObjectType objectType) override;

        ID3D11ShaderResourceView* getSRV(Format format, TextureSubresourceSet subresources, TextureDimension dimension);
        ID3D11RenderTargetView* getRTV(Format format, TextureSubresourceSet subresources);
        ID3D11DepthStencilView* getDSV(TextureSubresourceSet subresources, bool isReadOnly = false);
        ID3D11UnorderedAccessView* getUAV(Format format, TextureSubresourceSet subresources, TextureDimension dimension);

    private:
        const Context& m_Context;
        TextureBindingKey_HashMap<RefCountPtr<ID3D11ShaderResourceView>> m_ShaderResourceViews;
        TextureBindingKey_HashMap<RefCountPtr<ID3D11RenderTargetView>> m_RenderTargetViews;
        TextureBindingKey_HashMap<RefCountPtr<ID3D11DepthStencilView>> m_DepthStencilViews;
        TextureBindingKey_HashMap<RefCountPtr<ID3D11UnorderedAccessView>> m_UnorderedAccessViews;
    };

    inline const TextureDesc& getDesc(Texture* object) { return object->desc; }
    Object getNativeView(Texture* texture, ObjectType objectType, Format format, TextureSubresourceSet subresources, TextureDimension dimension, bool isReadOnlyDSV,
        uint16 overrideComponentMapping);

    class StagingTexture : public RefCounter<IStagingTexture>
    {
    public:
        RefCountPtr<Texture> texture;
        CpuAccessMode cpuAccess = CpuAccessMode::None;
        UINT mappedSubresource = UINT(-1);
    };

    inline const TextureDesc& getDesc(StagingTexture* object) { return object->texture->desc; }

    class Buffer : public RefCounter<IBuffer>
    {
    public:
        BufferDesc desc;
        RefCountPtr<ID3D11Buffer> resource;
        HANDLE sharedHandle = nullptr;
        
        Buffer(const Context& context) : m_Context(context) { }
        bool queryMemoryRequirements(MemoryRequirements&) override { utils::NotSupported(); return false; }
        Object getNativeObject(ObjectType objectType) override;

        ID3D11ShaderResourceView* getSRV(Format format, BufferRange range, ResourceType type);
        ID3D11UnorderedAccessView* getUAV(Format format, BufferRange range, ResourceType type);
        
    private:
        const Context& m_Context;
        HashMap<BufferBindingKey, RefCountPtr<ID3D11ShaderResourceView>> m_ShaderResourceViews;
        HashMap<BufferBindingKey, RefCountPtr<ID3D11UnorderedAccessView>> m_UnorderedAccessViews;
    };

    inline const BufferDesc& getDesc(Buffer* object) { return object->desc; }
    inline GpuVirtualAddress getGpuVirtualAddress(Buffer*) { nvrhi::utils::NotImplemented(); return 0; }

    class Shader : public RefCounter<IShader>
    {
    public:
        ShaderDesc desc;
        RefCountPtr<ID3D11VertexShader> VS;
        RefCountPtr<ID3D11HullShader> HS;
        RefCountPtr<ID3D11DomainShader> DS;
        RefCountPtr<ID3D11GeometryShader> GS;
        RefCountPtr<ID3D11PixelShader> PS;
        RefCountPtr<ID3D11ComputeShader> CS;
        Array<char> bytecode;
    };

    inline const ShaderDesc& getDesc(Shader* object) { return object->desc; }
    void getBytecode(Shader* shader, const void** ppBytecode, size_t* pSize);

    class Sampler : public RefCounter<ISampler>
    {
    public:
        SamplerDesc desc;
        RefCountPtr<ID3D11SamplerState> sampler;
    };

    inline const SamplerDesc& getDesc(Sampler* object) { return object->desc; }

    class EventQuery : public RefCounter<IEventQuery>
    {
    public:
        RefCountPtr<ID3D11Query> query;
        bool resolved = false;
    };

    class TimerQuery : public RefCounter<ITimerQuery>
    {
    public:
        RefCountPtr<ID3D11Query> start;
        RefCountPtr<ID3D11Query> end;
        RefCountPtr<ID3D11Query> disjoint;

        bool resolved = false;
        float time = 0.f;
    };
    
    class InputLayout : public RefCounter<IInputLayout>
    {
    public:
        RefCountPtr<ID3D11InputLayout> layout;
        Array<VertexAttributeDesc> attributes;
        // maps a binding slot number to a stride
        HashMap<uint32, uint32> elementStrides;
    };

    inline uint32 getNumAttributes(InputLayout* inputLayout) { return uint32(inputLayout->attributes.size()); }
    const VertexAttributeDesc* getAttributeDesc(InputLayout* inputLayout, uint32 index);


    class Framebuffer : public RefCounter<IFramebuffer>
    {
    public:
        FramebufferDesc desc;
        FramebufferInfoEx framebufferInfo;
        StaticArray<RefCountPtr<ID3D11RenderTargetView>, c_MaxRenderTargets> RTVs;
        RefCountPtr<ID3D11DepthStencilView> DSV;
    };

    inline const FramebufferDesc& getDesc(Framebuffer* object) { return object->desc; }
    inline const FramebufferInfoEx& getFramebufferInfo(Framebuffer* object) { return object->framebufferInfo; }

    struct DX11_ViewportState
    {
        uint32 numViewports = 0;
        D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_MAX_INDEX] = {};
        uint32 numScissorRects = 0;
        D3D11_RECT scissorRects[D3D11_VIEWPORT_AND_SCISSORRECT_MAX_INDEX] = {};
    };

    class GraphicsPipeline : public RefCounter<IGraphicsPipeline>
    {
    public:
        GraphicsPipelineDesc desc;
        ShaderType shaderMask = ShaderType::None;
        FramebufferInfo framebufferInfo;

        D3D11_PRIMITIVE_TOPOLOGY primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        InputLayout *inputLayout = nullptr;

        ID3D11RasterizerState *pRS = nullptr;

        ID3D11BlendState *pBlendState = nullptr;
        ID3D11DepthStencilState *pDepthStencilState = nullptr;
        bool requiresBlendFactor = false;
        bool pixelShaderHasUAVs = false;

        RefCountPtr<ID3D11VertexShader> pVS;
        RefCountPtr<ID3D11HullShader> pHS;
        RefCountPtr<ID3D11DomainShader> pDS;
        RefCountPtr<ID3D11GeometryShader> pGS;
        RefCountPtr<ID3D11PixelShader> pPS;
    };

    inline const GraphicsPipelineDesc& getDesc(GraphicsPipeline* object) { return object->desc; }
    inline const FramebufferInfo& getFramebufferInfo(GraphicsPipeline* object) { return object->framebufferInfo; }

    class ComputePipeline : public RefCounter<IComputePipeline>
    {
    public:
        ComputePipelineDesc desc;

        RefCountPtr<ID3D11ComputeShader> shader;
    };

    inline const ComputePipelineDesc& getDesc(ComputePipeline* object) { return object->desc; }

    class BindingLayout : public RefCounter<IBindingLayout>
    {
    public:
        BindingLayoutDesc desc;
    };

    inline const BindingLayoutDesc* getDesc(BindingLayout* object) { return &object->desc; }
    inline const BindlessLayoutDesc* getBindlessDesc(BindingLayout*) { return nullptr; }

    class BindingSet : public RefCounter<IBindingSet>
    {
    public:
        BindingSetDesc desc;
        BindingLayoutHandle layout;
        ShaderType visibility = ShaderType::None;

        ID3D11ShaderResourceView* SRVs[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT] = {};
        uint32 minSRVSlot = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
        uint32 maxSRVSlot = 0;

        ID3D11SamplerState* samplers[D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT] = {};
        uint32 minSamplerSlot = D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT;
        uint32 maxSamplerSlot = 0;

        ID3D11Buffer* constantBuffers[D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT] = {};
        UINT constantBufferOffsets[D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT] = {};
        UINT constantBufferCounts[D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT] = {};
        uint32 minConstantBufferSlot = D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT;
        uint32 maxConstantBufferSlot = 0;

        ID3D11UnorderedAccessView* UAVs[D3D11_1_UAV_SLOT_COUNT] = {};
        uint32 minUAVSlot = D3D11_1_UAV_SLOT_COUNT;
        uint32 maxUAVSlot = 0;

        Array<RefCountPtr<IResource>> resources;
        
        bool isSupersetOf(const BindingSet& other) const;
    };

    inline const BindingSetDesc* getDesc(BindingSet* object) { return &object->desc; }
    inline IBindingLayout* getLayout(BindingSet* object) { return object->layout; }

    class CommandList : public RefCounter<ICommandList>
    {
    public:
    public:
        explicit CommandList(const Context& context, IDevice* device, const CommandListParameters& params);
        ~CommandList() override;

        Object getNativeObject(ObjectType objectType) override;

        const Context& m_Context;
        IDevice* m_Device; // weak reference - to avoid a cyclic reference between Device and its ImmediateCommandList
        CommandListParameters m_Desc;

        RefCountPtr<ID3DUserDefinedAnnotation> m_UserDefinedAnnotation;

        int m_NumUAVOverlapCommands = 0;
        void enterUAVOverlapSection();
        void leaveUAVOverlapSection();

        // State cache.
        // Use strong references (handles) instead of just a copy of GraphicsState etc.
        // If user code creates some object, draws using it, and releases it, a weak pointer would become invalid.
        // Using strong references in all state objects would solve this problem, but it means there will be an extra AddRef/Release cost everywhere.

        GraphicsPipelineHandle m_CurrentGraphicsPipeline;
        FramebufferHandle m_CurrentFramebuffer;
        ViewportState m_CurrentViewports{};
        StaticArray<BindingSetHandle, c_MaxBindingLayouts> m_CurrentBindings;
        StaticArray<VertexBufferBinding, c_MaxVertexAttributes> m_CurrentVertexBufferBindings;
        IndexBufferBinding m_CurrentIndexBufferBinding{};
        StaticArray<BufferHandle, c_MaxVertexAttributes> m_CurrentVertexBuffers;
        BufferHandle m_CurrentIndexBuffer;
        ComputePipelineHandle m_CurrentComputePipeline;
        SinglePassStereoState m_CurrentSinglePassStereoState{};
        BufferHandle m_CurrentIndirectBuffer;
        Color m_CurrentBlendConstantColor{};
        uint8 m_CurrentStencilRefValue = 0;
        bool m_CurrentGraphicsStateValid = false;
        bool m_CurrentComputeStateValid = false;

        void copyTextureResource(ID3D11Resource* dst, const TextureDesc& dstDesc, const TextureSlice& dstSlice,
            ID3D11Resource* src, const TextureDesc& srcDesc, const TextureSlice& srcSlice);
        
        void bindGraphicsPipeline(const GraphicsPipeline* pso) const;

        void prepareToBindGraphicsResourceSets(
            const BindingSetVector& resourceSets,
            const StaticArray<BindingSetHandle, c_MaxBindingLayouts>* currentResourceSets,
            const IGraphicsPipeline* currentPipeline,
            const IGraphicsPipeline* newPipeline,
            bool updateFramebuffer,
            BindingSetVector& outSetsToBind) const;
        void bindGraphicsResourceSets(const BindingSetVector& setsToBind, const IGraphicsPipeline* newPipeline) const;
        void bindComputeResourceSets(const BindingSetVector& resourceSets, const StaticArray<BindingSetHandle, c_MaxBindingLayouts>* currentResourceSets) const;
    };

    void open(CommandList* commandList);
    void close(CommandList* commandList);
    void clearState(CommandList* commandList);
    void clearTextureFloat(CommandList* commandList, ITexture* t, TextureSubresourceSet subresources, const Color& clearColor);
    void clearDepthStencilTexture(CommandList* commandList, ITexture* t, TextureSubresourceSet subresources, bool clearDepth, float depth, bool clearStencil, uint8 stencil);
    void clearTextureUInt(CommandList* commandList, ITexture* t, TextureSubresourceSet subresources, uint32 clearColor);
    void clearSamplerFeedbackTexture(CommandList* commandList, ISamplerFeedbackTexture* texture);
    void decodeSamplerFeedbackTexture(CommandList* commandList, IBuffer* buffer, ISamplerFeedbackTexture* texture, Format format);
    void setSamplerFeedbackTextureState(CommandList* commandList, ISamplerFeedbackTexture* texture, ResourceStates stateBits);
    void copyTexture(CommandList* commandList, ITexture* dest, const TextureSlice& destSlice, ITexture* src, const TextureSlice& srcSlice);
    void copyTexture(CommandList* commandList, IStagingTexture* dest, const TextureSlice& destSlice, ITexture* src, const TextureSlice& srcSlice);
    void copyTexture(CommandList* commandList, ITexture* dest, const TextureSlice& destSlice, IStagingTexture* src, const TextureSlice& srcSlice);
    void writeTexture(CommandList* commandList, ITexture* dest, uint32 arraySlice, uint32 mipLevel, const void* data, size_t rowPitch, size_t depthPitch);
    void resolveTexture(CommandList* commandList, ITexture* dest, const TextureSubresourceSet& dstSubresources, ITexture* src, const TextureSubresourceSet& srcSubresources);
    void writeBuffer(CommandList* commandList, IBuffer* b, const void* data, size_t dataSize, uint64 destOffsetBytes = 0);
    void clearBufferUInt(CommandList* commandList, IBuffer* b, uint32 clearValue);
    void copyBuffer(CommandList* commandList, IBuffer* dest, uint64 destOffsetBytes, IBuffer* src, uint64 srcOffsetBytes, uint64 dataSizeBytes);
    void setPushConstants(CommandList* commandList, const void* data, size_t byteSize);
    void setGraphicsState(CommandList* commandList, const GraphicsState& state);
    void draw(CommandList* commandList, const DrawArguments& args);
    void drawIndexed(CommandList* commandList, const DrawArguments& args);
    void drawIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount);
    void drawIndexedIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount);
    void drawIndexedIndirectCount(CommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount);
    void setComputeState(CommandList* commandList, const ComputeState& state);
    void dispatch(CommandList* commandList, uint32 groupsX, uint32 groupsY = 1, uint32 groupsZ = 1);
    void dispatchIndirect(CommandList* commandList, uint32 offsetBytes);
    void setMeshletState(CommandList* commandList, const MeshletState& state);
    void dispatchMesh(CommandList* commandList, uint32 groupsX, uint32 groupsY = 1, uint32 groupsZ = 1);
    void dispatchMeshIndirect(CommandList* commandList, uint32 offsetBytes, uint32 maxDrawCount);
    void dispatchMeshIndirectCount(CommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount);
    void setRayTracingState(CommandList* commandList, const rt::State& state);
    void dispatchRays(CommandList* commandList, const rt::DispatchRaysArguments& args);
    void buildOpacityMicromap(CommandList* commandList, rt::IOpacityMicromap* omm, const rt::OpacityMicromapDesc& desc);
    void buildBottomLevelAccelStruct(CommandList* commandList, rt::IAccelStruct* as, const rt::GeometryDesc* pGeometries, size_t numGeometries, rt::AccelStructBuildFlags buildFlags);
    void compactBottomLevelAccelStructs(CommandList* commandList);
    void copyRaytracingAccelerationStructure(CommandList* commandList, rt::IAccelStruct* destination, rt::IAccelStruct* source);
    void buildTopLevelAccelStruct(CommandList* commandList, rt::IAccelStruct* as, const rt::InstanceDesc* pInstances, size_t numInstances, rt::AccelStructBuildFlags buildFlags);
    void buildTopLevelAccelStructFromBuffer(CommandList* commandList, rt::IAccelStruct* as, nvrhi::IBuffer* instanceBuffer, uint64 instanceBufferOffset, size_t numInstances, rt::AccelStructBuildFlags buildFlags = rt::AccelStructBuildFlags::None);
    void executeMultiIndirectClusterOperation(CommandList* commandList, const rt::cluster::OperationDesc& desc);
    void convertCoopVecMatrices(CommandList* commandList, coopvec::ConvertMatrixLayoutDesc const* convertDescs, size_t numDescs);
    void beginTimerQuery(CommandList* commandList, ITimerQuery* query);
    void endTimerQuery(CommandList* commandList, ITimerQuery* query);
    void beginMarker(CommandList* commandList, const char* name);
    void endMarker(CommandList* commandList);
    void setEnableUavBarriersForTexture(CommandList* commandList, ITexture* texture, bool enableBarriers);
    void setEnableUavBarriersForBuffer(CommandList* commandList, IBuffer* buffer, bool enableBarriers);
    inline void setEnableAutomaticBarriers(CommandList* commandList, bool enable) { (void)enable; }
    inline void setResourceStatesForBindingSet(CommandList* commandList, IBindingSet* bindingSet) { (void)bindingSet; }
    inline void beginTrackingTextureState(CommandList* commandList, ITexture* texture, TextureSubresourceSet subresources, ResourceStates stateBits) { (void)texture; (void)subresources; (void)stateBits; }
    inline void beginTrackingBufferState(CommandList* commandList, IBuffer* buffer, ResourceStates stateBits) { (void)buffer; (void)stateBits; }
    inline void setTextureState(CommandList* commandList, ITexture* texture, TextureSubresourceSet subresources, ResourceStates stateBits) { (void)texture; (void)subresources; (void)stateBits; }
    inline void setBufferState(CommandList* commandList, IBuffer* buffer, ResourceStates stateBits) { (void)buffer; (void)stateBits; }
    inline void setAccelStructState(CommandList* commandList, rt::IAccelStruct* as, ResourceStates stateBits) { (void)as; (void)stateBits; }
    inline void setPermanentTextureState(CommandList* commandList, ITexture* texture, ResourceStates stateBits) { (void)texture; (void)stateBits; }
    inline void setPermanentBufferState(CommandList* commandList, IBuffer* buffer, ResourceStates stateBits) { (void)buffer; (void)stateBits; }
    inline void commitBarriers(CommandList* commandList) { }
    inline ResourceStates getTextureSubresourceState(CommandList* commandList, ITexture* texture, ArraySlice arraySlice, MipLevel mipLevel) { (void)texture; (void)arraySlice; (void)mipLevel; return ResourceStates::Common; }
    inline ResourceStates getBufferState(CommandList* commandList, IBuffer* buffer) { (void)buffer; return ResourceStates::Common; }
    inline IDevice* getDevice(CommandList* commandList) { return commandList->m_Device; }
    inline const CommandListParameters& getDesc(CommandList* commandList) { return commandList->m_Desc; }
    inline CommandListMemoryUsage getInternalMemoryUsage(CommandList* commandList) { return CommandListMemoryUsage(); }

    class Device : public RefCounter<IDevice>
    {
    public:
    public:
        explicit Device(const DeviceDesc& desc);
        ~Device() override;

        Object getNativeObject(ObjectType objectType) override;

        Context m_Context;
        EventQueryHandle m_WaitForIdleQuery;
        CommandListHandle m_ImmediateCommandList;

        HashMap<size_t, RefCountPtr<ID3D11BlendState>> m_BlendStates;
        HashMap<size_t, RefCountPtr<ID3D11DepthStencilState>> m_DepthStencilStates;
        HashMap<size_t, RefCountPtr<ID3D11RasterizerState>> m_RasterizerStates;

        bool m_SinglePassStereoSupported = false;
        bool m_HlslExtensionsSupported = false;
        bool m_FastGeometryShaderSupported = false;

        TextureHandle createStagingBackingTexture(const TextureDesc& d, CpuAccessMode cpuAccess) const;

        ID3D11RenderTargetView* getRTVForAttachment(const FramebufferAttachment& attachment);
        ID3D11DepthStencilView* getDSVForAttachment(const FramebufferAttachment& attachment);

        ID3D11BlendState* getBlendState(const BlendState& blendState);
        ID3D11DepthStencilState* getDepthStencilState(const DepthStencilState& depthStencilState);
        ID3D11RasterizerState* getRasterizerState(const RasterState& rasterState);
    };

    HeapHandle createHeap(Device* device, const HeapDesc& d);
    TextureHandle createTexture(Device* device, const TextureDesc& d);
    MemoryRequirements getTextureMemoryRequirements(Device* device, ITexture* texture);
    bool bindTextureMemory(Device* device, ITexture* texture, IHeap* heap, uint64 offset);
    TextureHandle createHandleForNativeTexture(Device* device, ObjectType objectType, Object texture, const TextureDesc& desc);
    StagingTextureHandle createStagingTexture(Device* device, const TextureDesc& d, CpuAccessMode cpuAccess);
    void * mapStagingTexture(Device* device, IStagingTexture* tex, const TextureSlice& slice, CpuAccessMode cpuAccess, size_t *outRowPitch);
    void unmapStagingTexture(Device* device, IStagingTexture* tex);
    void getTextureTiling(Device* device, ITexture* texture, uint32* numTiles, PackedMipDesc* desc, TileShape* tileShape, uint32* subresourceTilingsNum, SubresourceTiling* subresourceTilings);
    void updateTextureTileMappings(Device* device, ITexture* texture, const TextureTilesMapping* tileMappings, uint32 numTileMappings, CommandQueue executionQueue = CommandQueue::Graphics);
    SamplerFeedbackTextureHandle createSamplerFeedbackTexture(Device* device, ITexture* pairedTexture, const SamplerFeedbackTextureDesc& desc);
    SamplerFeedbackTextureHandle createSamplerFeedbackForNativeTexture(Device* device, ObjectType objectType, Object texture, ITexture* pairedTexture);
    BufferHandle createBuffer(Device* device, const BufferDesc& d);
    void * mapBuffer(Device* device, IBuffer* b, CpuAccessMode mapFlags);
    void unmapBuffer(Device* device, IBuffer* b);
    MemoryRequirements getBufferMemoryRequirements(Device* device, IBuffer* buffer);
    bool queryTopLevelAccelStructPrebuildInfo(Device* device, const rt::AccelStructDesc& desc, uint32 instanceCount, rt::AccelStructPrebuildInfo& outInfo);
    bool bindBufferMemory(Device* device, IBuffer* buffer, IHeap* heap, uint64 offset);
    BufferHandle createHandleForNativeBuffer(Device* device, ObjectType objectType, Object buffer, const BufferDesc& desc);
    ShaderHandle createShader(Device* device, const ShaderDesc& d, const void* binary, const size_t binarySize);
    ShaderHandle createShaderSpecialization(Device* device, IShader* baseShader, const ShaderSpecialization* constants, uint32 numConstants);
    SamplerHandle createSampler(Device* device, const SamplerDesc& d);
    InputLayoutHandle createInputLayout(Device* device, const VertexAttributeDesc* d, uint32 attributeCount, IShader* vertexShader);
    EventQueryHandle createEventQuery(Device* device);
    void setEventQuery(Device* device, IEventQuery* query, CommandQueue queue);
    bool pollEventQuery(Device* device, IEventQuery* query);
    void waitEventQuery(Device* device, IEventQuery* query);
    void resetEventQuery(Device* device, IEventQuery* query);
    TimerQueryHandle createTimerQuery(Device* device);
    bool pollTimerQuery(Device* device, ITimerQuery* query);
    float getTimerQueryTime(Device* device, ITimerQuery* query);
    void resetTimerQuery(Device* device, ITimerQuery* query);
    GraphicsAPI getGraphicsAPI(Device* device);
    FramebufferHandle createFramebuffer(Device* device, const FramebufferDesc& desc);
    GraphicsPipelineHandle createGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, FramebufferInfo const& fbinfo);
    GraphicsPipelineHandle createGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, IFramebuffer* fb);
    ComputePipelineHandle createComputePipeline(Device* device, const ComputePipelineDesc& desc);
    MeshletPipelineHandle createMeshletPipeline(Device* device, const MeshletPipelineDesc& desc, FramebufferInfo const& fbinfo);
    MeshletPipelineHandle createMeshletPipeline(Device* device, const MeshletPipelineDesc& desc, IFramebuffer* fb);
    rt::PipelineHandle createRayTracingPipeline(Device* device, const rt::PipelineDesc& desc);
    BindingLayoutHandle createBindingLayout(Device* device, const BindingLayoutDesc& desc);
    BindingLayoutHandle createBindlessLayout(Device* device, const BindlessLayoutDesc& desc);
    BindingSetHandle createBindingSet(Device* device, const BindingSetDesc& desc, IBindingLayout* layout);
    DescriptorTableHandle createDescriptorTable(Device* device, IBindingLayout* layout);
    void resizeDescriptorTable(Device* device, IDescriptorTable* descriptorTable, uint32 newSize, bool keepContents = true);
    bool writeDescriptorTable(Device* device, IDescriptorTable* descriptorTable, const BindingSetItem& item);
    rt::OpacityMicromapHandle createOpacityMicromap(Device* device, const rt::OpacityMicromapDesc& desc);
    rt::AccelStructHandle createAccelStruct(Device* device, const rt::AccelStructDesc& desc);
    MemoryRequirements getAccelStructMemoryRequirements(Device* device, rt::IAccelStruct* as);
    rt::cluster::OperationSizeInfo getClusterOperationSizeInfo(Device* device, const rt::cluster::OperationParams& params);
    bool bindAccelStructMemory(Device* device, rt::IAccelStruct* as, IHeap* heap, uint64 offset);
    CommandListHandle createCommandList(Device* device, const CommandListParameters& params = CommandListParameters());
    bool waitForIdle(Device* device);
    CommandListLifetimeTrackerHandle createCommandListLifetimeTracker(Device* device, CommandQueue executionQueue);
    bool queryFeatureSupport(Device* device, Feature feature, void* pInfo = nullptr, size_t infoSize = 0);
    FormatSupport queryFormatSupport(Device* device, Format format);
    coopvec::DeviceFeatures queryCoopVecFeatures(Device* device);
    coopvec::MatMulFormatSupport queryCoopVecMatMulFormatSupport(Device* device, const coopvec::MatMulFormatCombo& combination);
    coopvec::TrainingFormatSupport queryCoopVecTrainingFormatSupport(Device* device, coopvec::DataType componentType);
    size_t getCoopVecMatrixSize(Device* device, coopvec::DataType type, coopvec::MatrixLayout layout, int rows, int columns);
    inline ShaderLibraryHandle createShaderLibrary(Device* device, const void* binary, const size_t binarySize) { (void)binary; (void)binarySize; return nullptr; }
    inline uint64 executeCommandLists(Device* device, ICommandList* const* pCommandLists, size_t numCommandLists, CommandQueue executionQueue = CommandQueue::Graphics) { (void)pCommandLists; (void)numCommandLists; (void)executionQueue; return 0; }
    inline void queueWaitForCommandList(Device* device, CommandQueue waitQueue, CommandQueue executionQueue, uint64 instance) { (void)waitQueue; (void)executionQueue; (void)instance; }
    inline void runGarbageCollection(Device* device) { }
    inline Object getNativeQueue(Device* device, ObjectType objectType, CommandQueue queue) { (void)objectType; (void)queue;  return nullptr; }
    inline IMessageCallback* getMessageCallback(Device* device) { return device->m_Context.messageCallback; }

} // namespace nvrhi::d3d11
