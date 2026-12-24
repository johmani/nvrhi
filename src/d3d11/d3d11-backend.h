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

#if !defined(NVRHI_BACKEND_D3D11) && !defined(NVRHI_BACKEND_D3D12) && !defined(NVRHI_BACKEND_VULKAN)
#define NVRHI_BACKEND_D3D11
#endif

#ifdef NVRHI_BACKEND_D3D11

#ifndef NVRHI_D3D11_WITH_NVAPI
#define NVRHI_D3D11_WITH_NVAPI 0
#endif

#if NVRHI_D3D11_WITH_NVAPI
#include <nvapi.h>
#include <nvShaderExtnEnums.h>
#endif


namespace nvrhi::d3d11
{
#ifndef NDEBUG
    inline volatile uint32 g_LiveResources = 0;

    struct LiveResource
    {
        LiveResource() { atomicIncrement(&g_LiveResources); }
        ~LiveResource() { atomicDecrement(&g_LiveResources); }
    };
    #define NVRHI_D3D11_LIVE_RESOURCE d3d11::LiveResource liveResource;
#else
    #define NVRHI_D3D11_LIVE_RESOURCE
#endif

    // Reference counting helpers for backend structs
    template <typename T>
    uint32 addRefImpl(T* object)
    {
        return atomicIncrement(&object->refCount);
    }

    template <typename T>
    uint32 releaseImpl(T* object)
    {
        CORE_ASSERT(object->refCount > 0);
        const uint32 result = atomicDecrement(&object->refCount);
        if (result == 0)
            delete object;
        return result;
    }

    // Owns a reference to a COM object
    template <typename T>
    struct ComPtr
    {
        T* ptr = nullptr;

        ComPtr() = default;
        ComPtr(NullPtr) { }
        ComPtr(T* other) : ptr(other) { if (ptr) ptr->AddRef(); }
        ComPtr(const ComPtr& other) : ComPtr(other.ptr) { }
        ComPtr(ComPtr&& other) noexcept : ptr(other.ptr) { other.ptr = nullptr; }
        ~ComPtr() { Reset(); }

        ComPtr& operator=(T* other)
        {
            if (other) other->AddRef();
            Reset();
            ptr = other;
            return *this;
        }
        ComPtr& operator=(const ComPtr& other) { return *this = other.ptr; }
        ComPtr& operator=(ComPtr&& other) noexcept
        {
            T* taken = other.ptr;
            other.ptr = nullptr;
            Reset();
            ptr = taken;
            return *this;
        }

        T* Get() const { return ptr; }
        operator T*() const { return ptr; }
        T* operator->() const { return ptr; }
        // releases the current object and returns the address, for out parameters
        T** operator&() { Reset(); return &ptr; }

        void Reset()
        {
            T* old = ptr;
            ptr = nullptr;
            if (old) old->Release();
        }

        // takes over a reference without adding one
        static ComPtr Create(T* other) { ComPtr result; result.ptr = other; return result; }
    };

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
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> immediateContext;
        ComPtr<ID3D11DeviceContext1> immediateContext1;
        ComPtr<ID3D11Buffer> pushConstantBuffer;
        MessageCallback messageCallback;
        bool nvapiAvailable = false;

        void error(const String& message) const;
    };

    struct DX11_ViewportState
    {
        uint32 numViewports = 0;
        D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_MAX_INDEX] = {};
        uint32 numScissorRects = 0;
        D3D11_RECT scissorRects[D3D11_VIEWPORT_AND_SCISSORRECT_MAX_INDEX] = {};
    };

} // namespace nvrhi::d3d11


namespace nvrhi
{
    struct Texture
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        TextureDesc desc;
        d3d11::ComPtr<ID3D11Resource> resource;
        HANDLE sharedHandle = nullptr;

        Texture(const d3d11::Context& context) : m_Context(context) { }

        ID3D11ShaderResourceView* getSRV(Format format, TextureSubresourceSet subresources, TextureDimension dimension);
        ID3D11RenderTargetView* getRTV(Format format, TextureSubresourceSet subresources);
        ID3D11DepthStencilView* getDSV(TextureSubresourceSet subresources, bool isReadOnly = false);
        ID3D11UnorderedAccessView* getUAV(Format format, TextureSubresourceSet subresources, TextureDimension dimension);

        const d3d11::Context& m_Context;
        TextureBindingKey_HashMap<d3d11::ComPtr<ID3D11ShaderResourceView>> m_ShaderResourceViews;
        TextureBindingKey_HashMap<d3d11::ComPtr<ID3D11RenderTargetView>> m_RenderTargetViews;
        TextureBindingKey_HashMap<d3d11::ComPtr<ID3D11DepthStencilView>> m_DepthStencilViews;
        TextureBindingKey_HashMap<d3d11::ComPtr<ID3D11UnorderedAccessView>> m_UnorderedAccessViews;
    };

    inline bool queryMemoryRequirements(Texture*, MemoryRequirements&) { utils::NotSupported(); return false; }
    inline const TextureDesc& getDesc(Texture* object) { return object->desc; }

    struct StagingTexture
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        RefCountPtr<Texture> texture;
        CpuAccessMode cpuAccess = CpuAccessMode::None;
        UINT mappedSubresource = UINT(-1);
    };

    inline const TextureDesc& getDesc(StagingTexture* object) { return object->texture->desc; }

    struct Buffer
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        BufferDesc desc;
        d3d11::ComPtr<ID3D11Buffer> resource;
        HANDLE sharedHandle = nullptr;

        Buffer(const d3d11::Context& context) : m_Context(context) { }

        ID3D11ShaderResourceView* getSRV(Format format, BufferRange range, ResourceType type);
        ID3D11UnorderedAccessView* getUAV(Format format, BufferRange range, ResourceType type);

        const d3d11::Context& m_Context;
        HashMap<BufferBindingKey, d3d11::ComPtr<ID3D11ShaderResourceView>> m_ShaderResourceViews;
        HashMap<BufferBindingKey, d3d11::ComPtr<ID3D11UnorderedAccessView>> m_UnorderedAccessViews;
    };

    inline bool queryMemoryRequirements(Buffer*, MemoryRequirements&) { utils::NotSupported(); return false; }
    inline const BufferDesc& getDesc(Buffer* object) { return object->desc; }
    inline GpuVirtualAddress getGpuVirtualAddress(Buffer*) { utils::NotImplemented(); return 0; }

    struct Shader
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        ShaderDesc desc;
        d3d11::ComPtr<ID3D11VertexShader> VS;
        d3d11::ComPtr<ID3D11HullShader> HS;
        d3d11::ComPtr<ID3D11DomainShader> DS;
        d3d11::ComPtr<ID3D11GeometryShader> GS;
        d3d11::ComPtr<ID3D11PixelShader> PS;
        d3d11::ComPtr<ID3D11ComputeShader> CS;
        Array<char> bytecode;
    };

    inline const ShaderDesc& getDesc(Shader* object) { return object->desc; }

    struct Sampler
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        SamplerDesc desc;
        d3d11::ComPtr<ID3D11SamplerState> sampler;
    };

    inline const SamplerDesc& getDesc(Sampler* object) { return object->desc; }

    struct EventQuery
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        d3d11::ComPtr<ID3D11Query> query;
        bool resolved = false;
    };

    struct TimerQuery
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        d3d11::ComPtr<ID3D11Query> start;
        d3d11::ComPtr<ID3D11Query> end;
        d3d11::ComPtr<ID3D11Query> disjoint;

        bool resolved = false;
        float time = 0.f;
    };

    struct InputLayout
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        d3d11::ComPtr<ID3D11InputLayout> layout;
        Array<VertexAttributeDesc> attributes;
        // maps a binding slot number to a stride
        HashMap<uint32, uint32> elementStrides;
    };

    inline uint32 getNumAttributes(InputLayout* inputLayout) { return uint32(inputLayout->attributes.size()); }

    struct Framebuffer
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        FramebufferDesc desc;
        FramebufferInfoEx framebufferInfo;
        StaticArray<d3d11::ComPtr<ID3D11RenderTargetView>, c_MaxRenderTargets> RTVs;
        d3d11::ComPtr<ID3D11DepthStencilView> DSV;
    };

    inline const FramebufferDesc& getDesc(Framebuffer* object) { return object->desc; }
    inline const FramebufferInfoEx& getFramebufferInfo(Framebuffer* object) { return object->framebufferInfo; }

    struct GraphicsPipeline
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        GraphicsPipelineDesc desc;
        ShaderType shaderMask = ShaderType::None;
        FramebufferInfo framebufferInfo;

        D3D11_PRIMITIVE_TOPOLOGY primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        InputLayout* inputLayout = nullptr;

        ID3D11RasterizerState* pRS = nullptr;

        ID3D11BlendState* pBlendState = nullptr;
        ID3D11DepthStencilState* pDepthStencilState = nullptr;
        bool requiresBlendFactor = false;
        bool pixelShaderHasUAVs = false;

        d3d11::ComPtr<ID3D11VertexShader> pVS;
        d3d11::ComPtr<ID3D11HullShader> pHS;
        d3d11::ComPtr<ID3D11DomainShader> pDS;
        d3d11::ComPtr<ID3D11GeometryShader> pGS;
        d3d11::ComPtr<ID3D11PixelShader> pPS;
    };

    inline const GraphicsPipelineDesc& getDesc(GraphicsPipeline* object) { return object->desc; }
    inline const FramebufferInfo& getFramebufferInfo(GraphicsPipeline* object) { return object->framebufferInfo; }

    struct ComputePipeline
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        ComputePipelineDesc desc;

        d3d11::ComPtr<ID3D11ComputeShader> shader;
    };

    inline const ComputePipelineDesc& getDesc(ComputePipeline* object) { return object->desc; }

    struct BindingLayout
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        BindingLayoutDesc desc;
    };

    inline const BindingLayoutDesc* getDesc(BindingLayout* object) { return &object->desc; }
    inline const BindlessLayoutDesc* getBindlessDesc(BindingLayout*) { return nullptr; }

    struct BindingSet
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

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

        Array<BindingSetItem> resources; // one reference each

        BindingSet() = default;
        ~BindingSet();

        bool isSupersetOf(const BindingSet& other) const;
    };

    inline const BindingSetDesc* getDesc(BindingSet* object) { return &object->desc; }
    inline BindingLayout* getLayout(BindingSet* object) { return object->layout; }

    struct CommandList
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        explicit CommandList(const d3d11::Context& context, Device* device, const CommandListParameters& params);
        ~CommandList();

        const d3d11::Context& m_Context;
        Device* m_Device; // weak reference - to avoid a cyclic reference between Device and its ImmediateCommandList
        CommandListParameters m_Desc;

        d3d11::ComPtr<ID3DUserDefinedAnnotation> m_UserDefinedAnnotation;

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
            const GraphicsPipeline* currentPipeline,
            const GraphicsPipeline* newPipeline,
            bool updateFramebuffer,
            BindingSetVector& outSetsToBind) const;
        void bindGraphicsResourceSets(const BindingSetVector& setsToBind, const GraphicsPipeline* newPipeline) const;
        void bindComputeResourceSets(const BindingSetVector& resourceSets, const StaticArray<BindingSetHandle, c_MaxBindingLayouts>* currentResourceSets) const;
    };

    inline void setEnableAutomaticBarriers(CommandList*, bool) { }
    inline void setResourceStatesForBindingSet(CommandList*, BindingSet*) { }
    inline void beginTrackingTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    inline void beginTrackingBufferState(CommandList*, Buffer*, ResourceStates) { }
    inline void setTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    inline void setBufferState(CommandList*, Buffer*, ResourceStates) { }
    inline void setAccelStructState(CommandList*, rt::AccelStruct*, ResourceStates) { }
    inline void setPermanentTextureState(CommandList*, Texture*, ResourceStates) { }
    inline void setPermanentBufferState(CommandList*, Buffer*, ResourceStates) { }
    inline void commitBarriers(CommandList*) { }
    inline ResourceStates getTextureSubresourceState(CommandList*, Texture*, ArraySlice, MipLevel) { return ResourceStates::Common; }
    inline ResourceStates getBufferState(CommandList*, Buffer*) { return ResourceStates::Common; }
    inline Device* getDevice(CommandList* commandList) { return commandList->m_Device; }
    inline const CommandListParameters& getDesc(CommandList* commandList) { return commandList->m_Desc; }
    inline CommandListMemoryUsage getInternalMemoryUsage(CommandList*) { return CommandListMemoryUsage(); }

    struct Device
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        explicit Device(const d3d11::DeviceDesc& desc);
        ~Device();

        d3d11::Context m_Context;
        EventQueryHandle m_WaitForIdleQuery;
        CommandListHandle m_ImmediateCommandList;

        HashMap<size_t, d3d11::ComPtr<ID3D11BlendState>> m_BlendStates;
        HashMap<size_t, d3d11::ComPtr<ID3D11DepthStencilState>> m_DepthStencilStates;
        HashMap<size_t, d3d11::ComPtr<ID3D11RasterizerState>> m_RasterizerStates;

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

    inline ShaderLibraryHandle createShaderLibrary(Device*, const void*, size_t) { return nullptr; }
    inline uint64 executeCommandLists(Device*, CommandList* const*, size_t, CommandQueue) { return 0; }
    inline void queueWaitForCommandList(Device*, CommandQueue, CommandQueue, uint64) { }
    inline void runGarbageCollection(Device*) { }
    inline Object getNativeQueue(Device*, ObjectType, CommandQueue) { return nullptr; }
    inline MessageCallback getMessageCallback(Device* device) { return device->m_Context.messageCallback; }

} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
