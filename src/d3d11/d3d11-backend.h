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
        ASSERT(object->refCount > 0);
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

    // Copies text and a terminator to cursor, then moves cursor past them
    inline StringView CopyString(char*& cursor, StringView text)
    {
        char* copy = cursor;
        if (text.size())
            memcpy(copy, text.data(), text.size());
        copy[text.size()] = 0;
        cursor += text.size() + 1;
        return StringView(copy, text.size());
    }

    // The views of one texture or buffer. A list on the heap, because it dies with its resource
    template <class TKey, class TView>
    struct ViewCache
    {
        struct Node
        {
            Node* next = nullptr;
            TKey key;
            ComPtr<TView> view;
        };

        Node* first = nullptr;

        ViewCache() = default;
        ViewCache(const ViewCache&) = delete;
        ViewCache& operator=(const ViewCache&) = delete;

        ~ViewCache()
        {
            for (Node* node = first, *next = nullptr; node; node = next)
            {
                next = node->next;
                node->~Node();
                memFree(node);
            }
        }

        // the view for this key, empty when it is new
        ComPtr<TView>& Get(const TKey& key)
        {
            for (Node* node = first; node; node = node->next)
                if (node->key == key)
                    return node->view;

            void* memory = memAlloc(sizeof(Node));
            Node* node = new (PlacementTag{}, memory) Node();
            node->key = key;
            node->next = first;
            first = node;
            return node->view;
        }
    };

    void SetDebugName(ID3D11DeviceChild* pObject, StringView name);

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

        void error(StringView message) const;

#if defined(__GNUC__) || defined(__clang__)
        __attribute__((format(printf, 2, 3)))
#endif
        void errorf(const char* fmt, ...) const;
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
        d3d11::ViewCache<TextureBindingKey, ID3D11ShaderResourceView> m_ShaderResourceViews;
        d3d11::ViewCache<TextureBindingKey, ID3D11RenderTargetView> m_RenderTargetViews;
        d3d11::ViewCache<TextureBindingKey, ID3D11DepthStencilView> m_DepthStencilViews;
        d3d11::ViewCache<TextureBindingKey, ID3D11UnorderedAccessView> m_UnorderedAccessViews;
    };

    struct StagingTexture
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        RefCountPtr<Texture> texture;
        CpuAccessMode cpuAccess = CpuAccessMode::None;
        UINT mappedSubresource = UINT(-1);
    };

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
        d3d11::ViewCache<BufferBindingKey, ID3D11ShaderResourceView> m_ShaderResourceViews;
        d3d11::ViewCache<BufferBindingKey, ID3D11UnorderedAccessView> m_UnorderedAccessViews;
    };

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
        Slice<char> bytecode; // vertex shaders only, in this heap block
    };

    struct Sampler
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        SamplerDesc desc;
        d3d11::ComPtr<ID3D11SamplerState> sampler;
    };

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
        Slice<VertexAttributeDesc> attributes; // in this heap block
        // maps a binding slot number to a stride
        uint32 elementStrides[c_MaxVertexAttributes] = {}; // 0 means unset
    };

    struct Framebuffer
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        FramebufferDesc desc;
        FramebufferInfoEx framebufferInfo;
        StaticArray<d3d11::ComPtr<ID3D11RenderTargetView>, c_MaxRenderTargets> RTVs;
        d3d11::ComPtr<ID3D11DepthStencilView> DSV;
    };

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

    struct ComputePipeline
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        ComputePipelineDesc desc;

        d3d11::ComPtr<ID3D11ComputeShader> shader;
    };

    struct BindingLayout
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        BindingLayoutDesc desc;
    };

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

        Slice<BindingSetItem> resources; // one reference each, in this heap block

        BindingSet() = default;
        ~BindingSet();

        bool isSupersetOf(const BindingSet& other) const;
    };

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

    // A texture or buffer with the debug name of its desc in the same heap block
    template <typename T, typename TDesc>
    T* NewNamedResource(const d3d11::Context& context, const TDesc& desc)
    {
        const size_t size = sizeof(T) + desc.debugName.size() + 1;
        void* memory = operator new(size);
        T* resource = new (PlacementTag{}, memory) T(context);
        char* strings = (char*)(resource + 1);
        resource->desc = desc;
        resource->desc.debugName = d3d11::CopyString(strings, desc.debugName);
        return resource;
    }

    struct Device
    {
        volatile uint32 refCount = 1; // changed atomically
        NVRHI_D3D11_LIVE_RESOURCE

        explicit Device(const d3d11::DeviceDesc& desc);
        ~Device();

        d3d11::Context m_Context;
        EventQueryHandle m_WaitForIdleQuery;
        CommandListHandle m_ImmediateCommandList;

        Arena* m_CacheArena = nullptr; // nodes of the state caches
        Map<size_t, ID3D11BlendState*> m_BlendStates; // one reference each, released by ~Device
        Map<size_t, ID3D11DepthStencilState*> m_DepthStencilStates; // one reference each, released by ~Device
        Map<size_t, ID3D11RasterizerState*> m_RasterizerStates; // one reference each, released by ~Device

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

} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
