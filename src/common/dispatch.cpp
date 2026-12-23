#include "../d3d11/d3d11-backend.h"

namespace nvrhi
{
    GraphicsAPI IDevice::api = GraphicsAPI::D3D11;

    const HeapDesc& getDesc(IHeap*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    const TextureDesc& getDesc(ITexture* texture)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::Texture*>(texture));
        default: CORE_UNREACHABLE();
        }
    }

    Object getNativeView(ITexture* texture, ObjectType objectType, Format format, TextureSubresourceSet subresources, TextureDimension dimension, bool isReadOnlyDSV, uint16 overrideComponentMapping)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getNativeView(static_cast<d3d11::Texture*>(texture), objectType, format, subresources, dimension, isReadOnlyDSV, overrideComponentMapping);
        default: CORE_UNREACHABLE();
        }
    }

    const TextureDesc& getDesc(IStagingTexture* stagingTexture)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::StagingTexture*>(stagingTexture));
        default: CORE_UNREACHABLE();
        }
    }

    const SamplerFeedbackTextureDesc& getDesc(ISamplerFeedbackTexture*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    TextureHandle getPairedTexture(ISamplerFeedbackTexture*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    uint32 getNumAttributes(IInputLayout* inputLayout)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getNumAttributes(static_cast<d3d11::InputLayout*>(inputLayout));
        default: CORE_UNREACHABLE();
        }
    }

    const VertexAttributeDesc* getAttributeDesc(IInputLayout* inputLayout, uint32 index)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getAttributeDesc(static_cast<d3d11::InputLayout*>(inputLayout), index);
        default: CORE_UNREACHABLE();
        }
    }

    const BufferDesc& getDesc(IBuffer* buffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::Buffer*>(buffer));
        default: CORE_UNREACHABLE();
        }
    }

    GpuVirtualAddress getGpuVirtualAddress(IBuffer* buffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getGpuVirtualAddress(static_cast<d3d11::Buffer*>(buffer));
        default: CORE_UNREACHABLE();
        }
    }

    const ShaderDesc& getDesc(IShader* shader)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::Shader*>(shader));
        default: CORE_UNREACHABLE();
        }
    }

    void getBytecode(IShader* shader, const void** ppBytecode, size_t* pSize)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getBytecode(static_cast<d3d11::Shader*>(shader), ppBytecode, pSize);
        default: CORE_UNREACHABLE();
        }
    }

    void getBytecode(IShaderLibrary*, const void**, size_t*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    ShaderHandle getShader(IShaderLibrary*, const char*, ShaderType)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    const SamplerDesc& getDesc(ISampler* sampler)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::Sampler*>(sampler));
        default: CORE_UNREACHABLE();
        }
    }

    const FramebufferDesc& getDesc(IFramebuffer* framebuffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::Framebuffer*>(framebuffer));
        default: CORE_UNREACHABLE();
        }
    }

    const FramebufferInfoEx& getFramebufferInfo(IFramebuffer* framebuffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getFramebufferInfo(static_cast<d3d11::Framebuffer*>(framebuffer));
        default: CORE_UNREACHABLE();
        }
    }

    const BindingLayoutDesc* getDesc(IBindingLayout* bindingLayout)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::BindingLayout*>(bindingLayout));
        default: CORE_UNREACHABLE();
        }
    }

    const BindlessLayoutDesc* getBindlessDesc(IBindingLayout* bindingLayout)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getBindlessDesc(static_cast<d3d11::BindingLayout*>(bindingLayout));
        default: CORE_UNREACHABLE();
        }
    }

    const BindingSetDesc* getDesc(IBindingSet* bindingSet)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::BindingSet*>(bindingSet));
        default: CORE_UNREACHABLE();
        }
    }

    IBindingLayout* getLayout(IBindingSet* bindingSet)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getLayout(static_cast<d3d11::BindingSet*>(bindingSet));
        default: CORE_UNREACHABLE();
        }
    }

    uint32 getCapacity(IDescriptorTable*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    uint32 getFirstDescriptorIndexInHeap(IDescriptorTable*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    const GraphicsPipelineDesc& getDesc(IGraphicsPipeline* graphicsPipeline)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::GraphicsPipeline*>(graphicsPipeline));
        default: CORE_UNREACHABLE();
        }
    }

    const FramebufferInfo& getFramebufferInfo(IGraphicsPipeline* graphicsPipeline)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getFramebufferInfo(static_cast<d3d11::GraphicsPipeline*>(graphicsPipeline));
        default: CORE_UNREACHABLE();
        }
    }

    const ComputePipelineDesc& getDesc(IComputePipeline* computePipeline)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::ComputePipeline*>(computePipeline));
        default: CORE_UNREACHABLE();
        }
    }
    namespace rt
    {
        const OpacityMicromapDesc& getDesc(IOpacityMicromap*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        bool isCompacted(IOpacityMicromap*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        uint64 getDeviceAddress(IOpacityMicromap*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }
    }
    namespace rt
    {
        const AccelStructDesc& getDesc(IAccelStruct*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        bool isCompacted(IAccelStruct*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        uint64 getDeviceAddress(IAccelStruct*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }
    }
    namespace rt
    {
        ShaderTableDesc const& getDesc(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        uint32 getNumEntries(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        IPipeline* getPipeline(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        void setRayGenerationShader(IShaderTable*, const char*, IBindingSet*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        int addMissShader(IShaderTable*, const char*, IBindingSet*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        int addHitGroup(IShaderTable*, const char*, IBindingSet*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        int addCallableShader(IShaderTable*, const char*, IBindingSet*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        void clearMissShaders(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        void clearHitShaders(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        void clearCallableShaders(IShaderTable*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }
    }
    namespace rt
    {
        const rt::PipelineDesc& getDesc(IPipeline*)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }

        ShaderTableHandle createShaderTable(IPipeline*, ShaderTableDesc const&)
        {
            // D3D11 has no such object
            CORE_UNREACHABLE();
        }
    }
    const MeshletPipelineDesc& getDesc(IMeshletPipeline*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }

    const FramebufferInfo& getFramebufferInfo(IMeshletPipeline*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }
    void open(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::open(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    void close(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::close(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    void clearState(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearState(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    void clearTextureFloat(ICommandList* commandList, ITexture* t, TextureSubresourceSet subresources, const Color& clearColor)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearTextureFloat(static_cast<d3d11::CommandList*>(commandList), t, subresources, clearColor);
        default: CORE_UNREACHABLE();
        }
    }

    void clearDepthStencilTexture(ICommandList* commandList, ITexture* t, TextureSubresourceSet subresources, bool clearDepth, float depth, bool clearStencil, uint8 stencil)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearDepthStencilTexture(static_cast<d3d11::CommandList*>(commandList), t, subresources, clearDepth, depth, clearStencil, stencil);
        default: CORE_UNREACHABLE();
        }
    }

    void clearTextureUInt(ICommandList* commandList, ITexture* t, TextureSubresourceSet subresources, uint32 clearColor)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearTextureUInt(static_cast<d3d11::CommandList*>(commandList), t, subresources, clearColor);
        default: CORE_UNREACHABLE();
        }
    }

    void copyTexture(ICommandList* commandList, ITexture* dest, const TextureSlice& destSlice, ITexture* src, const TextureSlice& srcSlice)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::copyTexture(static_cast<d3d11::CommandList*>(commandList), dest, destSlice, src, srcSlice);
        default: CORE_UNREACHABLE();
        }
    }

    void copyTexture(ICommandList* commandList, IStagingTexture* dest, const TextureSlice& destSlice, ITexture* src, const TextureSlice& srcSlice)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::copyTexture(static_cast<d3d11::CommandList*>(commandList), dest, destSlice, src, srcSlice);
        default: CORE_UNREACHABLE();
        }
    }

    void copyTexture(ICommandList* commandList, ITexture* dest, const TextureSlice& destSlice, IStagingTexture* src, const TextureSlice& srcSlice)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::copyTexture(static_cast<d3d11::CommandList*>(commandList), dest, destSlice, src, srcSlice);
        default: CORE_UNREACHABLE();
        }
    }

    void writeTexture(ICommandList* commandList, ITexture* dest, uint32 arraySlice, uint32 mipLevel, const void* data, size_t rowPitch, size_t depthPitch)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::writeTexture(static_cast<d3d11::CommandList*>(commandList), dest, arraySlice, mipLevel, data, rowPitch, depthPitch);
        default: CORE_UNREACHABLE();
        }
    }

    void resolveTexture(ICommandList* commandList, ITexture* dest, const TextureSubresourceSet& dstSubresources, ITexture* src, const TextureSubresourceSet& srcSubresources)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::resolveTexture(static_cast<d3d11::CommandList*>(commandList), dest, dstSubresources, src, srcSubresources);
        default: CORE_UNREACHABLE();
        }
    }

    void writeBuffer(ICommandList* commandList, IBuffer* b, const void* data, size_t dataSize, uint64 destOffsetBytes)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::writeBuffer(static_cast<d3d11::CommandList*>(commandList), b, data, dataSize, destOffsetBytes);
        default: CORE_UNREACHABLE();
        }
    }

    void clearBufferUInt(ICommandList* commandList, IBuffer* b, uint32 clearValue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearBufferUInt(static_cast<d3d11::CommandList*>(commandList), b, clearValue);
        default: CORE_UNREACHABLE();
        }
    }

    void copyBuffer(ICommandList* commandList, IBuffer* dest, uint64 destOffsetBytes, IBuffer* src, uint64 srcOffsetBytes, uint64 dataSizeBytes)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::copyBuffer(static_cast<d3d11::CommandList*>(commandList), dest, destOffsetBytes, src, srcOffsetBytes, dataSizeBytes);
        default: CORE_UNREACHABLE();
        }
    }

    void clearSamplerFeedbackTexture(ICommandList* commandList, ISamplerFeedbackTexture* texture)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::clearSamplerFeedbackTexture(static_cast<d3d11::CommandList*>(commandList), texture);
        default: CORE_UNREACHABLE();
        }
    }

    void decodeSamplerFeedbackTexture(ICommandList* commandList, IBuffer* buffer, ISamplerFeedbackTexture* texture, nvrhi::Format format)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::decodeSamplerFeedbackTexture(static_cast<d3d11::CommandList*>(commandList), buffer, texture, format);
        default: CORE_UNREACHABLE();
        }
    }

    void setSamplerFeedbackTextureState(ICommandList* commandList, ISamplerFeedbackTexture* texture, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setSamplerFeedbackTextureState(static_cast<d3d11::CommandList*>(commandList), texture, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setPushConstants(ICommandList* commandList, const void* data, size_t byteSize)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setPushConstants(static_cast<d3d11::CommandList*>(commandList), data, byteSize);
        default: CORE_UNREACHABLE();
        }
    }

    void setGraphicsState(ICommandList* commandList, const GraphicsState& state)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setGraphicsState(static_cast<d3d11::CommandList*>(commandList), state);
        default: CORE_UNREACHABLE();
        }
    }

    void draw(ICommandList* commandList, const DrawArguments& args)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::draw(static_cast<d3d11::CommandList*>(commandList), args);
        default: CORE_UNREACHABLE();
        }
    }

    void drawIndexed(ICommandList* commandList, const DrawArguments& args)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::drawIndexed(static_cast<d3d11::CommandList*>(commandList), args);
        default: CORE_UNREACHABLE();
        }
    }

    void drawIndirect(ICommandList* commandList, uint32 offsetBytes, uint32 drawCount)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::drawIndirect(static_cast<d3d11::CommandList*>(commandList), offsetBytes, drawCount);
        default: CORE_UNREACHABLE();
        }
    }

    void drawIndexedIndirect(ICommandList* commandList, uint32 offsetBytes, uint32 drawCount)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::drawIndexedIndirect(static_cast<d3d11::CommandList*>(commandList), offsetBytes, drawCount);
        default: CORE_UNREACHABLE();
        }
    }

    void drawIndexedIndirectCount(ICommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::drawIndexedIndirectCount(static_cast<d3d11::CommandList*>(commandList), paramOffsetBytes, countOffsetBytes, maxDrawCount);
        default: CORE_UNREACHABLE();
        }
    }

    void setComputeState(ICommandList* commandList, const ComputeState& state)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setComputeState(static_cast<d3d11::CommandList*>(commandList), state);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatch(ICommandList* commandList, uint32 groupsX, uint32 groupsY, uint32 groupsZ)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatch(static_cast<d3d11::CommandList*>(commandList), groupsX, groupsY, groupsZ);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatchIndirect(ICommandList* commandList, uint32 offsetBytes)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatchIndirect(static_cast<d3d11::CommandList*>(commandList), offsetBytes);
        default: CORE_UNREACHABLE();
        }
    }

    void setMeshletState(ICommandList* commandList, const MeshletState& state)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setMeshletState(static_cast<d3d11::CommandList*>(commandList), state);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatchMesh(ICommandList* commandList, uint32 groupsX, uint32 groupsY, uint32 groupsZ)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatchMesh(static_cast<d3d11::CommandList*>(commandList), groupsX, groupsY, groupsZ);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatchMeshIndirect(ICommandList* commandList, uint32 offsetBytes, uint32 maxDrawCount)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatchMeshIndirect(static_cast<d3d11::CommandList*>(commandList), offsetBytes, maxDrawCount);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatchMeshIndirectCount(ICommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatchMeshIndirectCount(static_cast<d3d11::CommandList*>(commandList), paramOffsetBytes, countOffsetBytes, maxDrawCount);
        default: CORE_UNREACHABLE();
        }
    }

    void setRayTracingState(ICommandList* commandList, const rt::State& state)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setRayTracingState(static_cast<d3d11::CommandList*>(commandList), state);
        default: CORE_UNREACHABLE();
        }
    }

    void dispatchRays(ICommandList* commandList, const rt::DispatchRaysArguments& args)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::dispatchRays(static_cast<d3d11::CommandList*>(commandList), args);
        default: CORE_UNREACHABLE();
        }
    }

    void buildOpacityMicromap(ICommandList* commandList, rt::IOpacityMicromap* omm, const rt::OpacityMicromapDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::buildOpacityMicromap(static_cast<d3d11::CommandList*>(commandList), omm, desc);
        default: CORE_UNREACHABLE();
        }
    }

    void buildBottomLevelAccelStruct(ICommandList* commandList, rt::IAccelStruct* as, const rt::GeometryDesc* pGeometries, size_t numGeometries, rt::AccelStructBuildFlags buildFlags)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::buildBottomLevelAccelStruct(static_cast<d3d11::CommandList*>(commandList), as, pGeometries, numGeometries, buildFlags);
        default: CORE_UNREACHABLE();
        }
    }

    void compactBottomLevelAccelStructs(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::compactBottomLevelAccelStructs(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    void copyRaytracingAccelerationStructure(ICommandList* commandList, rt::IAccelStruct* destination, rt::IAccelStruct* source)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::copyRaytracingAccelerationStructure(static_cast<d3d11::CommandList*>(commandList), destination, source);
        default: CORE_UNREACHABLE();
        }
    }

    void buildTopLevelAccelStruct(ICommandList* commandList, rt::IAccelStruct* as, const rt::InstanceDesc* pInstances, size_t numInstances, rt::AccelStructBuildFlags buildFlags)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::buildTopLevelAccelStruct(static_cast<d3d11::CommandList*>(commandList), as, pInstances, numInstances, buildFlags);
        default: CORE_UNREACHABLE();
        }
    }

    void executeMultiIndirectClusterOperation(ICommandList* commandList, const rt::cluster::OperationDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::executeMultiIndirectClusterOperation(static_cast<d3d11::CommandList*>(commandList), desc);
        default: CORE_UNREACHABLE();
        }
    }

    void buildTopLevelAccelStructFromBuffer(ICommandList* commandList, rt::IAccelStruct* as, nvrhi::IBuffer* instanceBuffer, uint64 instanceBufferOffset, size_t numInstances, rt::AccelStructBuildFlags buildFlags)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::buildTopLevelAccelStructFromBuffer(static_cast<d3d11::CommandList*>(commandList), as, instanceBuffer, instanceBufferOffset, numInstances, buildFlags);
        default: CORE_UNREACHABLE();
        }
    }

    void convertCoopVecMatrices(ICommandList* commandList, coopvec::ConvertMatrixLayoutDesc const* convertDescs, size_t numDescs)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::convertCoopVecMatrices(static_cast<d3d11::CommandList*>(commandList), convertDescs, numDescs);
        default: CORE_UNREACHABLE();
        }
    }

    void beginTimerQuery(ICommandList* commandList, ITimerQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::beginTimerQuery(static_cast<d3d11::CommandList*>(commandList), query);
        default: CORE_UNREACHABLE();
        }
    }

    void endTimerQuery(ICommandList* commandList, ITimerQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::endTimerQuery(static_cast<d3d11::CommandList*>(commandList), query);
        default: CORE_UNREACHABLE();
        }
    }

    void beginMarker(ICommandList* commandList, const char* name)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::beginMarker(static_cast<d3d11::CommandList*>(commandList), name);
        default: CORE_UNREACHABLE();
        }
    }

    void endMarker(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::endMarker(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    void setEnableAutomaticBarriers(ICommandList* commandList, bool enable)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setEnableAutomaticBarriers(static_cast<d3d11::CommandList*>(commandList), enable);
        default: CORE_UNREACHABLE();
        }
    }

    void setResourceStatesForBindingSet(ICommandList* commandList, IBindingSet* bindingSet)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setResourceStatesForBindingSet(static_cast<d3d11::CommandList*>(commandList), bindingSet);
        default: CORE_UNREACHABLE();
        }
    }

    void setEnableUavBarriersForTexture(ICommandList* commandList, ITexture* texture, bool enableBarriers)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setEnableUavBarriersForTexture(static_cast<d3d11::CommandList*>(commandList), texture, enableBarriers);
        default: CORE_UNREACHABLE();
        }
    }

    void setEnableUavBarriersForBuffer(ICommandList* commandList, IBuffer* buffer, bool enableBarriers)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setEnableUavBarriersForBuffer(static_cast<d3d11::CommandList*>(commandList), buffer, enableBarriers);
        default: CORE_UNREACHABLE();
        }
    }

    void beginTrackingTextureState(ICommandList* commandList, ITexture* texture, TextureSubresourceSet subresources, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::beginTrackingTextureState(static_cast<d3d11::CommandList*>(commandList), texture, subresources, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void beginTrackingBufferState(ICommandList* commandList, IBuffer* buffer, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::beginTrackingBufferState(static_cast<d3d11::CommandList*>(commandList), buffer, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setTextureState(ICommandList* commandList, ITexture* texture, TextureSubresourceSet subresources, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setTextureState(static_cast<d3d11::CommandList*>(commandList), texture, subresources, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setBufferState(ICommandList* commandList, IBuffer* buffer, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setBufferState(static_cast<d3d11::CommandList*>(commandList), buffer, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setAccelStructState(ICommandList* commandList, rt::IAccelStruct* as, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setAccelStructState(static_cast<d3d11::CommandList*>(commandList), as, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setPermanentTextureState(ICommandList* commandList, ITexture* texture, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setPermanentTextureState(static_cast<d3d11::CommandList*>(commandList), texture, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void setPermanentBufferState(ICommandList* commandList, IBuffer* buffer, ResourceStates stateBits)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setPermanentBufferState(static_cast<d3d11::CommandList*>(commandList), buffer, stateBits);
        default: CORE_UNREACHABLE();
        }
    }

    void commitBarriers(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::commitBarriers(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    ResourceStates getTextureSubresourceState(ICommandList* commandList, ITexture* texture, ArraySlice arraySlice, MipLevel mipLevel)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getTextureSubresourceState(static_cast<d3d11::CommandList*>(commandList), texture, arraySlice, mipLevel);
        default: CORE_UNREACHABLE();
        }
    }

    ResourceStates getBufferState(ICommandList* commandList, IBuffer* buffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getBufferState(static_cast<d3d11::CommandList*>(commandList), buffer);
        default: CORE_UNREACHABLE();
        }
    }

    IDevice* getDevice(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDevice(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    const CommandListParameters& getDesc(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getDesc(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }

    CommandListMemoryUsage getInternalMemoryUsage(ICommandList* commandList)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getInternalMemoryUsage(static_cast<d3d11::CommandList*>(commandList));
        default: CORE_UNREACHABLE();
        }
    }
    HeapHandle createHeap(IDevice* device, const HeapDesc& d)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createHeap(static_cast<d3d11::Device*>(device), d);
        default: CORE_UNREACHABLE();
        }
    }

    bool queryTopLevelAccelStructPrebuildInfo(IDevice* device, const rt::AccelStructDesc& desc, uint32 instanceCount, rt::AccelStructPrebuildInfo& outInfo)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryTopLevelAccelStructPrebuildInfo(static_cast<d3d11::Device*>(device), desc, instanceCount, outInfo);
        default: CORE_UNREACHABLE();
        }
    }

    TextureHandle createTexture(IDevice* device, const TextureDesc& d)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createTexture(static_cast<d3d11::Device*>(device), d);
        default: CORE_UNREACHABLE();
        }
    }

    MemoryRequirements getTextureMemoryRequirements(IDevice* device, ITexture* texture)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getTextureMemoryRequirements(static_cast<d3d11::Device*>(device), texture);
        default: CORE_UNREACHABLE();
        }
    }

    bool bindTextureMemory(IDevice* device, ITexture* texture, IHeap* heap, uint64 offset)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::bindTextureMemory(static_cast<d3d11::Device*>(device), texture, heap, offset);
        default: CORE_UNREACHABLE();
        }
    }

    TextureHandle createHandleForNativeTexture(IDevice* device, ObjectType objectType, Object texture, const TextureDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createHandleForNativeTexture(static_cast<d3d11::Device*>(device), objectType, texture, desc);
        default: CORE_UNREACHABLE();
        }
    }

    StagingTextureHandle createStagingTexture(IDevice* device, const TextureDesc& d, CpuAccessMode cpuAccess)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createStagingTexture(static_cast<d3d11::Device*>(device), d, cpuAccess);
        default: CORE_UNREACHABLE();
        }
    }

    void* mapStagingTexture(IDevice* device, IStagingTexture* tex, const TextureSlice& slice, CpuAccessMode cpuAccess, size_t* outRowPitch)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::mapStagingTexture(static_cast<d3d11::Device*>(device), tex, slice, cpuAccess, outRowPitch);
        default: CORE_UNREACHABLE();
        }
    }

    void unmapStagingTexture(IDevice* device, IStagingTexture* tex)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::unmapStagingTexture(static_cast<d3d11::Device*>(device), tex);
        default: CORE_UNREACHABLE();
        }
    }

    void getTextureTiling(IDevice* device, ITexture* texture, uint32* numTiles, PackedMipDesc* desc, TileShape* tileShape, uint32* subresourceTilingsNum, SubresourceTiling* subresourceTilings)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getTextureTiling(static_cast<d3d11::Device*>(device), texture, numTiles, desc, tileShape, subresourceTilingsNum, subresourceTilings);
        default: CORE_UNREACHABLE();
        }
    }

    void updateTextureTileMappings(IDevice* device, ITexture* texture, const TextureTilesMapping* tileMappings, uint32 numTileMappings, CommandQueue executionQueue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::updateTextureTileMappings(static_cast<d3d11::Device*>(device), texture, tileMappings, numTileMappings, executionQueue);
        default: CORE_UNREACHABLE();
        }
    }

    SamplerFeedbackTextureHandle createSamplerFeedbackTexture(IDevice* device, ITexture* pairedTexture, const SamplerFeedbackTextureDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createSamplerFeedbackTexture(static_cast<d3d11::Device*>(device), pairedTexture, desc);
        default: CORE_UNREACHABLE();
        }
    }

    SamplerFeedbackTextureHandle createSamplerFeedbackForNativeTexture(IDevice* device, ObjectType objectType, Object texture, ITexture* pairedTexture)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createSamplerFeedbackForNativeTexture(static_cast<d3d11::Device*>(device), objectType, texture, pairedTexture);
        default: CORE_UNREACHABLE();
        }
    }

    BufferHandle createBuffer(IDevice* device, const BufferDesc& d)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createBuffer(static_cast<d3d11::Device*>(device), d);
        default: CORE_UNREACHABLE();
        }
    }

    void* mapBuffer(IDevice* device, IBuffer* buffer, CpuAccessMode cpuAccess)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::mapBuffer(static_cast<d3d11::Device*>(device), buffer, cpuAccess);
        default: CORE_UNREACHABLE();
        }
    }

    void unmapBuffer(IDevice* device, IBuffer* buffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::unmapBuffer(static_cast<d3d11::Device*>(device), buffer);
        default: CORE_UNREACHABLE();
        }
    }

    MemoryRequirements getBufferMemoryRequirements(IDevice* device, IBuffer* buffer)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getBufferMemoryRequirements(static_cast<d3d11::Device*>(device), buffer);
        default: CORE_UNREACHABLE();
        }
    }

    bool bindBufferMemory(IDevice* device, IBuffer* buffer, IHeap* heap, uint64 offset)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::bindBufferMemory(static_cast<d3d11::Device*>(device), buffer, heap, offset);
        default: CORE_UNREACHABLE();
        }
    }

    BufferHandle createHandleForNativeBuffer(IDevice* device, ObjectType objectType, Object buffer, const BufferDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createHandleForNativeBuffer(static_cast<d3d11::Device*>(device), objectType, buffer, desc);
        default: CORE_UNREACHABLE();
        }
    }

    ShaderHandle createShader(IDevice* device, const ShaderDesc& d, const void* binary, size_t binarySize)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createShader(static_cast<d3d11::Device*>(device), d, binary, binarySize);
        default: CORE_UNREACHABLE();
        }
    }

    ShaderHandle createShaderSpecialization(IDevice* device, IShader* baseShader, const ShaderSpecialization* constants, uint32 numConstants)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createShaderSpecialization(static_cast<d3d11::Device*>(device), baseShader, constants, numConstants);
        default: CORE_UNREACHABLE();
        }
    }

    ShaderLibraryHandle createShaderLibrary(IDevice* device, const void* binary, size_t binarySize)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createShaderLibrary(static_cast<d3d11::Device*>(device), binary, binarySize);
        default: CORE_UNREACHABLE();
        }
    }

    SamplerHandle createSampler(IDevice* device, const SamplerDesc& d)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createSampler(static_cast<d3d11::Device*>(device), d);
        default: CORE_UNREACHABLE();
        }
    }

    InputLayoutHandle createInputLayout(IDevice* device, const VertexAttributeDesc* d, uint32 attributeCount, IShader* vertexShader)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createInputLayout(static_cast<d3d11::Device*>(device), d, attributeCount, vertexShader);
        default: CORE_UNREACHABLE();
        }
    }

    EventQueryHandle createEventQuery(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createEventQuery(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    void setEventQuery(IDevice* device, IEventQuery* query, CommandQueue queue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::setEventQuery(static_cast<d3d11::Device*>(device), query, queue);
        default: CORE_UNREACHABLE();
        }
    }

    bool pollEventQuery(IDevice* device, IEventQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::pollEventQuery(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    void waitEventQuery(IDevice* device, IEventQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::waitEventQuery(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    void resetEventQuery(IDevice* device, IEventQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::resetEventQuery(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    TimerQueryHandle createTimerQuery(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createTimerQuery(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    bool pollTimerQuery(IDevice* device, ITimerQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::pollTimerQuery(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    float getTimerQueryTime(IDevice* device, ITimerQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getTimerQueryTime(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    void resetTimerQuery(IDevice* device, ITimerQuery* query)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::resetTimerQuery(static_cast<d3d11::Device*>(device), query);
        default: CORE_UNREACHABLE();
        }
    }

    GraphicsAPI getGraphicsAPI(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getGraphicsAPI(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    FramebufferHandle createFramebuffer(IDevice* device, const FramebufferDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createFramebuffer(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    GraphicsPipelineHandle createGraphicsPipeline(IDevice* device, const GraphicsPipelineDesc& desc, FramebufferInfo const& fbinfo)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createGraphicsPipeline(static_cast<d3d11::Device*>(device), desc, fbinfo);
        default: CORE_UNREACHABLE();
        }
    }

    GraphicsPipelineHandle createGraphicsPipeline(IDevice* device, const GraphicsPipelineDesc& desc, IFramebuffer* fb)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createGraphicsPipeline(static_cast<d3d11::Device*>(device), desc, fb);
        default: CORE_UNREACHABLE();
        }
    }

    ComputePipelineHandle createComputePipeline(IDevice* device, const ComputePipelineDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createComputePipeline(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    MeshletPipelineHandle createMeshletPipeline(IDevice* device, const MeshletPipelineDesc& desc, FramebufferInfo const& fbinfo)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createMeshletPipeline(static_cast<d3d11::Device*>(device), desc, fbinfo);
        default: CORE_UNREACHABLE();
        }
    }

    MeshletPipelineHandle createMeshletPipeline(IDevice* device, const MeshletPipelineDesc& desc, IFramebuffer* fb)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createMeshletPipeline(static_cast<d3d11::Device*>(device), desc, fb);
        default: CORE_UNREACHABLE();
        }
    }

    rt::PipelineHandle createRayTracingPipeline(IDevice* device, const rt::PipelineDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createRayTracingPipeline(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    BindingLayoutHandle createBindingLayout(IDevice* device, const BindingLayoutDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createBindingLayout(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    BindingLayoutHandle createBindlessLayout(IDevice* device, const BindlessLayoutDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createBindlessLayout(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    BindingSetHandle createBindingSet(IDevice* device, const BindingSetDesc& desc, IBindingLayout* layout)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createBindingSet(static_cast<d3d11::Device*>(device), desc, layout);
        default: CORE_UNREACHABLE();
        }
    }

    DescriptorTableHandle createDescriptorTable(IDevice* device, IBindingLayout* layout)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createDescriptorTable(static_cast<d3d11::Device*>(device), layout);
        default: CORE_UNREACHABLE();
        }
    }

    void resizeDescriptorTable(IDevice* device, IDescriptorTable* descriptorTable, uint32 newSize, bool keepContents)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::resizeDescriptorTable(static_cast<d3d11::Device*>(device), descriptorTable, newSize, keepContents);
        default: CORE_UNREACHABLE();
        }
    }

    bool writeDescriptorTable(IDevice* device, IDescriptorTable* descriptorTable, const BindingSetItem& item)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::writeDescriptorTable(static_cast<d3d11::Device*>(device), descriptorTable, item);
        default: CORE_UNREACHABLE();
        }
    }

    rt::OpacityMicromapHandle createOpacityMicromap(IDevice* device, const rt::OpacityMicromapDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createOpacityMicromap(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    rt::AccelStructHandle createAccelStruct(IDevice* device, const rt::AccelStructDesc& desc)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createAccelStruct(static_cast<d3d11::Device*>(device), desc);
        default: CORE_UNREACHABLE();
        }
    }

    MemoryRequirements getAccelStructMemoryRequirements(IDevice* device, rt::IAccelStruct* as)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getAccelStructMemoryRequirements(static_cast<d3d11::Device*>(device), as);
        default: CORE_UNREACHABLE();
        }
    }

    rt::cluster::OperationSizeInfo getClusterOperationSizeInfo(IDevice* device, const rt::cluster::OperationParams& params)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getClusterOperationSizeInfo(static_cast<d3d11::Device*>(device), params);
        default: CORE_UNREACHABLE();
        }
    }

    bool bindAccelStructMemory(IDevice* device, rt::IAccelStruct* as, IHeap* heap, uint64 offset)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::bindAccelStructMemory(static_cast<d3d11::Device*>(device), as, heap, offset);
        default: CORE_UNREACHABLE();
        }
    }

    CommandListHandle createCommandList(IDevice* device, const CommandListParameters& params)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createCommandList(static_cast<d3d11::Device*>(device), params);
        default: CORE_UNREACHABLE();
        }
    }

    uint64 executeCommandLists(IDevice* device, ICommandList* const* pCommandLists, size_t numCommandLists, CommandQueue executionQueue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::executeCommandLists(static_cast<d3d11::Device*>(device), pCommandLists, numCommandLists, executionQueue);
        default: CORE_UNREACHABLE();
        }
    }

    void queueWaitForCommandList(IDevice* device, CommandQueue waitQueue, CommandQueue executionQueue, uint64 instance)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queueWaitForCommandList(static_cast<d3d11::Device*>(device), waitQueue, executionQueue, instance);
        default: CORE_UNREACHABLE();
        }
    }

    bool waitForIdle(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::waitForIdle(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    CommandListLifetimeTrackerHandle createCommandListLifetimeTracker(IDevice* device, CommandQueue executionQueue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::createCommandListLifetimeTracker(static_cast<d3d11::Device*>(device), executionQueue);
        default: CORE_UNREACHABLE();
        }
    }

    void runGarbageCollection(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::runGarbageCollection(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    bool queryFeatureSupport(IDevice* device, Feature feature, void* pInfo, size_t infoSize)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryFeatureSupport(static_cast<d3d11::Device*>(device), feature, pInfo, infoSize);
        default: CORE_UNREACHABLE();
        }
    }

    FormatSupport queryFormatSupport(IDevice* device, Format format)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryFormatSupport(static_cast<d3d11::Device*>(device), format);
        default: CORE_UNREACHABLE();
        }
    }

    coopvec::DeviceFeatures queryCoopVecFeatures(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryCoopVecFeatures(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }

    coopvec::MatMulFormatSupport queryCoopVecMatMulFormatSupport(IDevice* device, const coopvec::MatMulFormatCombo& combination)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryCoopVecMatMulFormatSupport(static_cast<d3d11::Device*>(device), combination);
        default: CORE_UNREACHABLE();
        }
    }

    coopvec::TrainingFormatSupport queryCoopVecTrainingFormatSupport(IDevice* device, coopvec::DataType componentType)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::queryCoopVecTrainingFormatSupport(static_cast<d3d11::Device*>(device), componentType);
        default: CORE_UNREACHABLE();
        }
    }

    size_t getCoopVecMatrixSize(IDevice* device, coopvec::DataType type, coopvec::MatrixLayout layout, int rows, int columns)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getCoopVecMatrixSize(static_cast<d3d11::Device*>(device), type, layout, rows, columns);
        default: CORE_UNREACHABLE();
        }
    }

    Object getNativeQueue(IDevice* device, ObjectType objectType, CommandQueue queue)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getNativeQueue(static_cast<d3d11::Device*>(device), objectType, queue);
        default: CORE_UNREACHABLE();
        }
    }

    IMessageCallback* getMessageCallback(IDevice* device)
    {
        switch (IDevice::api)
        {
        case GraphicsAPI::D3D11: return d3d11::getMessageCallback(static_cast<d3d11::Device*>(device));
        default: CORE_UNREACHABLE();
        }
    }
    void runGarbageCollection(ICommandListLifetimeTracker*)
    {
        // D3D11 has no such object
        CORE_UNREACHABLE();
    }
} // namespace nvrhi
