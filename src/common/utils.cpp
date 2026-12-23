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

#include <nvrhi/utils.h>

namespace nvrhi::utils
{
    BlendState::RenderTarget CreateAddBlendState(
        BlendFactor srcBlend,
        BlendFactor dstBlend)
    {
        BlendState::RenderTarget target;
        target.blendEnable = true;
        target.blendOp = BlendOp::Add;
        target.srcBlend = srcBlend;
        target.destBlend = dstBlend;
        target.srcBlendAlpha = BlendFactor::Zero;
        target.destBlendAlpha = BlendFactor::One;
        return target;
    }

    BufferDesc CreateStaticConstantBufferDesc(
        uint32 byteSize,
        const char* debugName)
    {
        BufferDesc constantBufferDesc;
        constantBufferDesc.byteSize = byteSize;
        constantBufferDesc.debugName = debugName;
        constantBufferDesc.isConstantBuffer = true;
        constantBufferDesc.isVolatile = false;
        return constantBufferDesc;
    }

    BufferDesc CreateVolatileConstantBufferDesc(
        uint32 byteSize,
        const char* debugName,
        uint32 maxVersions)
    {
        BufferDesc constantBufferDesc;
        constantBufferDesc.byteSize = byteSize;
        constantBufferDesc.debugName = debugName;
        constantBufferDesc.isConstantBuffer = true;
        constantBufferDesc.isVolatile = true;
        constantBufferDesc.maxVersions = maxVersions;
        return constantBufferDesc;
    }

    bool CreateBindingSetAndLayout(
        nvrhi::IDevice* device,
        nvrhi::ShaderType visibility,
        uint32 registerSpace,
        const nvrhi::BindingSetDesc& bindingSetDesc,
        nvrhi::BindingLayoutHandle& bindingLayout,
        nvrhi::BindingSetHandle& bindingSet,
        bool registerSpaceIsDescriptorSet)
    {
        auto convertSetToLayout = [](const Array<BindingSetItem>& setDesc, Array<BindingLayoutItem>& layoutDesc)
        {
            for (auto& item : setDesc)
            {
                BindingLayoutItem layoutItem{};
                layoutItem.slot = item.slot;
                layoutItem.type = item.type;
                layoutItem.size = 1;
                if (item.type == ResourceType::PushConstants)
                    layoutItem.size = uint32(item.range.byteSize);
                layoutDesc.push_back(layoutItem);
            }
        };

        if (!bindingLayout)
        {
            nvrhi::BindingLayoutDesc bindingLayoutDesc;
            bindingLayoutDesc.visibility = visibility;
            bindingLayoutDesc.registerSpace = registerSpace;
            bindingLayoutDesc.registerSpaceIsDescriptorSet = registerSpaceIsDescriptorSet;
            convertSetToLayout(bindingSetDesc.bindings, bindingLayoutDesc.bindings);
            
            bindingLayout = createBindingLayout(device, bindingLayoutDesc);

            if (!bindingLayout)
                return false;
        }

        if (!bindingSet)
        {
            bindingSet = createBindingSet(device, bindingSetDesc, bindingLayout);

            if (!bindingSet)
                return false;
        }

        return true;
    }

    void ClearColorAttachment(ICommandList* commandList, IFramebuffer* framebuffer, uint32 attachmentIndex, Color color)
    {
        const FramebufferAttachment& att = getDesc(framebuffer).colorAttachments[attachmentIndex];
        if (att.texture)
        {
            clearTextureFloat(commandList, att.texture, att.subresources, color);
        }
    }

    void ClearDepthStencilAttachment(ICommandList* commandList, IFramebuffer* framebuffer, float depth, uint32 stencil)
    {
        const FramebufferAttachment& att = getDesc(framebuffer).depthAttachment;
        if (att.texture)
        {
            const TextureDesc& textureDesc = getDesc(att.texture);
            const FormatInfo& formatInfo = getFormatInfo(textureDesc.format);
            clearDepthStencilTexture(commandList, att.texture, att.subresources, formatInfo.hasDepth, depth,
                formatInfo.hasStencil, uint8(stencil));
        }
    }

    void BuildBottomLevelAccelStruct(ICommandList* commandList, rt::IAccelStruct* as, const rt::AccelStructDesc& desc)
    {
        buildBottomLevelAccelStruct(commandList, as, 
            desc.bottomLevelGeometries.data(),
            desc.bottomLevelGeometries.size(),
            desc.buildFlags);
    }

    void TextureUavBarrier(ICommandList* commandList, ITexture* texture)
    {
        setTextureState(commandList, texture, AllSubresources, ResourceStates::UnorderedAccess);
    }

    void BufferUavBarrier(ICommandList* commandList, IBuffer* buffer)
    {
        setBufferState(commandList, buffer, ResourceStates::UnorderedAccess);
    }

    Format ChooseFormat(IDevice* device, nvrhi::FormatSupport requiredFeatures, const nvrhi::Format* requestedFormats, size_t requestedFormatCount)
    {
        CORE_ASSERT(device);
        CORE_ASSERT(requestedFormats || requestedFormatCount == 0);

        for (size_t i = 0; i < requestedFormatCount; i++)
        {
            if ((queryFormatSupport(device, requestedFormats[i]) & requiredFeatures) == requiredFeatures)
                return requestedFormats[i];
        }

        return Format::UNKNOWN;
    }

    const char* GraphicsAPIToString(GraphicsAPI api)
    {
        switch (api)
        {
        case GraphicsAPI::D3D11:  return "D3D11";
        case GraphicsAPI::D3D12:  return "D3D12";
        case GraphicsAPI::VULKAN: return "Vulkan";
        default:                         return "<UNKNOWN>";
        }
    }

    const char* TextureDimensionToString(TextureDimension dimension)
    {
        switch (dimension)
        {
        case TextureDimension::Texture1D:           return "Texture1D";
        case TextureDimension::Texture1DArray:      return "Texture1DArray";
        case TextureDimension::Texture2D:           return "Texture2D";
        case TextureDimension::Texture2DArray:      return "Texture2DArray";
        case TextureDimension::TextureCube:         return "TextureCube";
        case TextureDimension::TextureCubeArray:    return "TextureCubeArray";
        case TextureDimension::Texture2DMS:         return "Texture2DMS";
        case TextureDimension::Texture2DMSArray:    return "Texture2DMSArray";
        case TextureDimension::Texture3D:           return "Texture3D";
        case TextureDimension::Unknown:             return "Unknown";
        default:                                    return "<INVALID>";
        }
    }

    const char* DebugNameToString(const String& debugName)
    {
        return debugName.empty() ? "<UNNAMED>" : debugName.c_str();
    }


    const char* ShaderStageToString(ShaderType stage)
    {
        switch (stage)
        {
        case ShaderType::None:          return "None";
        case ShaderType::Compute:       return "Compute";
        case ShaderType::Vertex:        return "Vertex";
        case ShaderType::Hull:          return "Hull";
        case ShaderType::Domain:        return "Domain";
        case ShaderType::Geometry:      return "Geometry";
        case ShaderType::Pixel:         return "Pixel";
        case ShaderType::Amplification: return "Amplification";
        case ShaderType::Mesh:          return "Mesh";
        case ShaderType::AllGraphics:   return "AllGraphics";
        case ShaderType::RayGeneration: return "RayGeneration";
        case ShaderType::AnyHit:        return "AnyHit";
        case ShaderType::ClosestHit:    return "ClosestHit";
        case ShaderType::Miss:          return "Miss";
        case ShaderType::Intersection:  return "Intersection";
        case ShaderType::Callable:      return "Callable";
        case ShaderType::AllRayTracing: return "AllRayTracing";
        case ShaderType::All:           return "All";
        default:                        return "<INVALID>";
        }
    }

    const char* ResourceTypeToString(ResourceType type)
    {
        switch (type)
        {
        case ResourceType::None:                    return "None";
        case ResourceType::Texture_SRV:             return "Texture_SRV";
        case ResourceType::Texture_UAV:             return "Texture_UAV";
        case ResourceType::TypedBuffer_SRV:         return "Buffer_SRV";
        case ResourceType::TypedBuffer_UAV:         return "Buffer_UAV";
        case ResourceType::StructuredBuffer_SRV:    return "StructuredBuffer_SRV";
        case ResourceType::StructuredBuffer_UAV:    return "StructuredBuffer_UAV";
        case ResourceType::RawBuffer_SRV:           return "RawBuffer_SRV";
        case ResourceType::RawBuffer_UAV:           return "RawBuffer_UAV";
        case ResourceType::ConstantBuffer:          return "ConstantBuffer";
        case ResourceType::VolatileConstantBuffer:  return "VolatileConstantBuffer";
        case ResourceType::Sampler:                 return "Sampler";
        case ResourceType::RayTracingAccelStruct:   return "RayTracingAccelStruct";
        case ResourceType::PushConstants:           return "PushConstants";
        case ResourceType::Count:
        default:                                    return "<INVALID>";
        }
    }

    const char* FormatToString(Format format)
    {
        return getFormatInfo(format).name;
    }

    const char* CommandQueueToString(CommandQueue queue)
    {
        switch(queue)
        {
        case CommandQueue::Graphics: return "Graphics";
        case CommandQueue::Compute:  return "Compute";
        case CommandQueue::Copy:     return "Copy";
        case CommandQueue::Count:
        default:
            return "<INVALID>";
        }
    }

    String GenerateHeapDebugName(const HeapDesc& desc)
    {
        const char* typeName;
        switch(desc.type)
        {
        case HeapType::DeviceLocal: typeName = "DeviceLocal"; break;
        case HeapType::Upload:      typeName = "Upload"; break;
        case HeapType::Readback:    typeName = "Readback"; break;
        default:                    typeName = "Invalid-Type"; break;
        }

        return formatString("Unnamed %s Heap (%llu bytes)", typeName, (unsigned long long)desc.capacity);
    }

    String GenerateTextureDebugName(const TextureDesc& desc)
    {
        String s = formatString("Unnamed %s (%s, Width = %u",
            TextureDimensionToString(desc.dimension), getFormatInfo(desc.format).name, desc.width);

        if (desc.dimension >= TextureDimension::Texture2D)
            s += formatString(", Height = %u", desc.height);

        if (desc.dimension == TextureDimension::Texture3D)
            s += formatString(", Depth = %u", desc.depth);

        if (desc.dimension == TextureDimension::Texture1DArray ||
            desc.dimension == TextureDimension::Texture2DArray ||
            desc.dimension == TextureDimension::TextureCubeArray ||
            desc.dimension == TextureDimension::Texture2DMSArray)
            s += formatString(", ArraySize = %u", desc.arraySize);

        if (desc.dimension == TextureDimension::Texture1D ||
            desc.dimension == TextureDimension::Texture1DArray ||
            desc.dimension == TextureDimension::Texture2D ||
            desc.dimension == TextureDimension::Texture2DArray ||
            desc.dimension == TextureDimension::TextureCube ||
            desc.dimension == TextureDimension::TextureCubeArray)
            s += formatString(", MipLevels = %u", desc.mipLevels);

        if (desc.dimension == TextureDimension::Texture2DMS ||
            desc.dimension == TextureDimension::Texture2DMSArray)
            s += formatString(", SampleCount = %u, SampleQuality = %u", desc.sampleCount, desc.sampleQuality);

        if (desc.isRenderTarget) s += ", IsRenderTarget";
        if (desc.isUAV)          s += ", IsUAV";
        if (desc.isTypeless)     s += ", IsTypeless";

        s += ")";

        return s;
    }

    String GenerateBufferDebugName(const BufferDesc& desc)
    {
        String s = formatString("Unnamed Buffer (ByteSize = %llu", (unsigned long long)desc.byteSize);

        if (desc.format != Format::UNKNOWN)
            s += formatString(", Format = %s", getFormatInfo(desc.format).name);

        if (desc.structStride > 0)
            s += formatString(", StructStride = %u", desc.structStride);

        if (desc.isVolatile)
            s += formatString(", IsVolatile, MaxVersions = %u", desc.maxVersions);

        if (desc.canHaveUAVs) s += ", CanHaveUAVs";
        if (desc.canHaveTypedViews) s += ", CanHaveTypedViews";
        if (desc.canHaveRawViews) s += ", CanHaveRawViews";
        if (desc.isVertexBuffer) s += ", IsVertexBuffer";
        if (desc.isIndexBuffer) s += ", IsIndexBuffer";
        if (desc.isConstantBuffer) s += ", IsConstantBuffer";
        if (desc.isDrawIndirectArgs) s += ", IsDrawIndirectArgs";
        if (desc.isAccelStructBuildInput) s += ", IsAccelStructBuildInput";
        if (desc.isAccelStructStorage) s += ", IsAccelStructStorage";
        if (desc.isShaderBindingTable) s += ", IsShaderBindingTable";

        s += ")";

        return s;
    }

    void NotImplemented()
    {
        CORE_ASSERT(!"Not Implemented");  // NOLINT(clang-diagnostic-string-conversion)
    }

    void NotSupported()
    {
        CORE_ASSERT(!"Not Supported");  // NOLINT(clang-diagnostic-string-conversion)
    }

    void InvalidEnum()
    {
        CORE_ASSERT(!"Invalid Enumeration Value");  // NOLINT(clang-diagnostic-string-conversion)
    }

    BitSetAllocator::BitSetAllocator(const size_t capacity, bool multithreaded)
        : m_MultiThreaded(multithreaded)
    {
        m_Allocated.resize(capacity);
    }

    int BitSetAllocator::allocate()
    {
        if (m_MultiThreaded)
            m_Mutex.lock();

        int result = -1;

        int capacity = static_cast<int>(m_Allocated.size());
        for (int i = 0; i < capacity; i++)
        {
            int ii = (m_NextAvailable + i) % capacity;

            if (!m_Allocated[ii])
            {
                result = ii;
                m_NextAvailable = (ii + 1) % capacity;
                m_Allocated[ii] = true;
                break;
            }
        }

        if (m_MultiThreaded)
            m_Mutex.unlock();

        return result;
    }

    void BitSetAllocator::release(const int index)
    {
        if (index >= 0 && index < static_cast<int>(m_Allocated.size()))
        {
            if (m_MultiThreaded)
                m_Mutex.lock();

            m_Allocated[index] = false;
            m_NextAvailable = min(m_NextAvailable, index);

            if (m_MultiThreaded)
                m_Mutex.unlock();
        }
    }

}
