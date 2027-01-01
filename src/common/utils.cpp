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

namespace RHI::Utils
{
    BlendState::RenderTarget CreateAddBlendState(
        BlendFactor srcBlend,
        BlendFactor dstBlend)
    {
        BlendState::RenderTarget target;
        target.blendEnable = true;
        target.blendOp = BlendOp_Add;
        target.srcBlend = srcBlend;
        target.destBlend = dstBlend;
        target.srcBlendAlpha = BlendFactor_Zero;
        target.destBlendAlpha = BlendFactor_One;
        return target;
    }

    BufferDesc CreateStaticConstantBufferDesc(
        uint32 byteSize,
        StringView debugName)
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
        StringView debugName,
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
        RHI::Device* device,
        RHI::ShaderType visibility,
        uint32 registerSpace,
        const RHI::BindingSetDesc& bindingSetDesc,
        RHI::BindingLayoutHandle& bindingLayout,
        RHI::BindingSetHandle& bindingSet,
        bool registerSpaceIsDescriptorSet)
    {
        if (!bindingLayout)
        {
            RHI::BindingLayoutDesc bindingLayoutDesc;
            bindingLayoutDesc.visibility = visibility;
            bindingLayoutDesc.registerSpace = registerSpace;
            bindingLayoutDesc.registerSpaceIsDescriptorSet = registerSpaceIsDescriptorSet;

            ArenaScope scratch(ScratchBegin());
            bindingLayoutDesc.bindings = PushSlice<BindingLayoutItem>(scratch, bindingSetDesc.bindings.count);

            for (size_t i = 0; i < bindingSetDesc.bindings.count; i++)
            {
                const BindingSetItem& item = bindingSetDesc.bindings[i];
                BindingLayoutItem& layoutItem = bindingLayoutDesc.bindings[i];
                layoutItem.slot = item.slot;
                layoutItem.type = item.type;
                layoutItem.size = 1;
                if (item.type == ResourceType_PushConstants)
                    layoutItem.size = uint32(item.range.byteSize);
            }
            
            bindingLayout = CreateBindingLayout(device, bindingLayoutDesc);

            if (!bindingLayout)
                return false;
        }

        if (!bindingSet)
        {
            bindingSet = CreateBindingSet(device, bindingSetDesc, bindingLayout);

            if (!bindingSet)
                return false;
        }

        return true;
    }

    void ClearColorAttachment(CommandList* commandList, Framebuffer* framebuffer, uint32 attachmentIndex, Color color)
    {
        const FramebufferAttachment& att = GetDesc(framebuffer).colorAttachments[attachmentIndex];
        if (att.texture)
        {
            ClearTextureFloat(commandList, att.texture, att.subresources, color);
        }
    }

    void ClearDepthStencilAttachment(CommandList* commandList, Framebuffer* framebuffer, float depth, uint32 stencil)
    {
        const FramebufferAttachment& att = GetDesc(framebuffer).depthAttachment;
        if (att.texture)
        {
            const TextureDesc& textureDesc = GetDesc(att.texture);
            const FormatInfo& formatInfo = GetFormatInfo(textureDesc.format);
            ClearDepthStencilTexture(commandList, att.texture, att.subresources, formatInfo.hasDepth, depth,
                formatInfo.hasStencil, uint8(stencil));
        }
    }

    void BuildBottomLevelAccelStruct(CommandList* commandList, RT::AccelStruct* as, const RT::AccelStructDesc& desc)
    {
        BuildBottomLevelAccelStruct(commandList, as, 
            desc.bottomLevelGeometries.data,
            desc.bottomLevelGeometries.count,
            desc.buildFlags);
    }

    void TextureUavBarrier(CommandList* commandList, Texture* texture)
    {
        SetTextureState(commandList, texture, AllSubresources, ResourceStates_UnorderedAccess);
    }

    void BufferUavBarrier(CommandList* commandList, Buffer* buffer)
    {
        SetBufferState(commandList, buffer, ResourceStates_UnorderedAccess);
    }

    Format ChooseFormat(Device* device, RHI::FormatSupport requiredFeatures, const RHI::Format* requestedFormats, size_t requestedFormatCount)
    {
        ASSERT(device);
        ASSERT(requestedFormats || requestedFormatCount == 0);

        for (size_t i = 0; i < requestedFormatCount; i++)
        {
            if ((QueryFormatSupport(device, requestedFormats[i]) & requiredFeatures) == requiredFeatures)
                return requestedFormats[i];
        }

        return Format_UNKNOWN;
    }

    const char* GraphicsAPIToString(GraphicsAPI api)
    {
        switch (api)
        {
        case GraphicsAPI_D3D11:  return "D3D11";
        case GraphicsAPI_D3D12:  return "D3D12";
        case GraphicsAPI_VULKAN: return "Vulkan";
        default:                         return "<UNKNOWN>";
        }
    }

    const char* TextureDimensionToString(TextureDimension dimension)
    {
        switch (dimension)
        {
        case TextureDimension_Texture1D:           return "Texture1D";
        case TextureDimension_Texture1DArray:      return "Texture1DArray";
        case TextureDimension_Texture2D:           return "Texture2D";
        case TextureDimension_Texture2DArray:      return "Texture2DArray";
        case TextureDimension_TextureCube:         return "TextureCube";
        case TextureDimension_TextureCubeArray:    return "TextureCubeArray";
        case TextureDimension_Texture2DMS:         return "Texture2DMS";
        case TextureDimension_Texture2DMSArray:    return "Texture2DMSArray";
        case TextureDimension_Texture3D:           return "Texture3D";
        case TextureDimension_Unknown:             return "Unknown";
        default:                                    return "<INVALID>";
        }
    }

    StringView DebugNameToString(StringView debugName)
    {
        return StrEmpty(debugName) ? StringView("<UNNAMED>") : debugName;
    }


    const char* ShaderStageToString(ShaderType stage)
    {
        switch (stage)
        {
        case ShaderType_None:          return "None";
        case ShaderType_Compute:       return "Compute";
        case ShaderType_Vertex:        return "Vertex";
        case ShaderType_Hull:          return "Hull";
        case ShaderType_Domain:        return "Domain";
        case ShaderType_Geometry:      return "Geometry";
        case ShaderType_Pixel:         return "Pixel";
        case ShaderType_Amplification: return "Amplification";
        case ShaderType_Mesh:          return "Mesh";
        case ShaderType_AllGraphics:   return "AllGraphics";
        case ShaderType_RayGeneration: return "RayGeneration";
        case ShaderType_AnyHit:        return "AnyHit";
        case ShaderType_ClosestHit:    return "ClosestHit";
        case ShaderType_Miss:          return "Miss";
        case ShaderType_Intersection:  return "Intersection";
        case ShaderType_Callable:      return "Callable";
        case ShaderType_AllRayTracing: return "AllRayTracing";
        case ShaderType_All:           return "All";
        default:                        return "<INVALID>";
        }
    }

    const char* ResourceTypeToString(ResourceType type)
    {
        switch (type)
        {
        case ResourceType_None:                    return "None";
        case ResourceType_Texture_SRV:             return "Texture_SRV";
        case ResourceType_Texture_UAV:             return "Texture_UAV";
        case ResourceType_TypedBuffer_SRV:         return "Buffer_SRV";
        case ResourceType_TypedBuffer_UAV:         return "Buffer_UAV";
        case ResourceType_StructuredBuffer_SRV:    return "StructuredBuffer_SRV";
        case ResourceType_StructuredBuffer_UAV:    return "StructuredBuffer_UAV";
        case ResourceType_RawBuffer_SRV:           return "RawBuffer_SRV";
        case ResourceType_RawBuffer_UAV:           return "RawBuffer_UAV";
        case ResourceType_ConstantBuffer:          return "ConstantBuffer";
        case ResourceType_VolatileConstantBuffer:  return "VolatileConstantBuffer";
        case ResourceType_Sampler:                 return "Sampler";
        case ResourceType_RayTracingAccelStruct:   return "RayTracingAccelStruct";
        case ResourceType_PushConstants:           return "PushConstants";
        case ResourceType_Count:
        default:                                    return "<INVALID>";
        }
    }

    const char* FormatToString(Format format)
    {
        return GetFormatInfo(format).name;
    }

    const char* CommandQueueToString(CommandQueue queue)
    {
        switch(queue)
        {
        case CommandQueue_Graphics: return "Graphics";
        case CommandQueue_Compute:  return "Compute";
        case CommandQueue_Copy:     return "Copy";
        case CommandQueue_Count:
        default:
            return "<INVALID>";
        }
    }

    StringView GenerateHeapDebugName(Arena* arena, const HeapDesc& desc)
    {
        const char* typeName;
        switch(desc.type)
        {
        case HeapType_DeviceLocal: typeName = "DeviceLocal"; break;
        case HeapType_Upload:      typeName = "Upload"; break;
        case HeapType_Readback:    typeName = "Readback"; break;
        default:                    typeName = "Invalid-Type"; break;
        }

        return PushFormat(arena, "Unnamed %s Heap (%llu bytes)", typeName, (unsigned long long)desc.capacity);
    }

    StringView GenerateTextureDebugName(Arena* arena, const TextureDesc& desc)
    {
        ArenaScope scratch(ScratchBegin(arena));
        StringView name = PushFormat(scratch, "Unnamed %s (%s, Width = %u",
            TextureDimensionToString(desc.dimension), GetFormatInfo(desc.format).name, desc.width);

        if (desc.dimension >= TextureDimension_Texture2D)
            name = PushFormat(scratch, "%s, Height = %u", name.data, desc.height);

        if (desc.dimension == TextureDimension_Texture3D)
            name = PushFormat(scratch, "%s, Depth = %u", name.data, desc.depth);

        if (desc.dimension == TextureDimension_Texture1DArray ||
            desc.dimension == TextureDimension_Texture2DArray ||
            desc.dimension == TextureDimension_TextureCubeArray ||
            desc.dimension == TextureDimension_Texture2DMSArray)
            name = PushFormat(scratch, "%s, ArraySize = %u", name.data, desc.arraySize);

        if (desc.dimension == TextureDimension_Texture1D ||
            desc.dimension == TextureDimension_Texture1DArray ||
            desc.dimension == TextureDimension_Texture2D ||
            desc.dimension == TextureDimension_Texture2DArray ||
            desc.dimension == TextureDimension_TextureCube ||
            desc.dimension == TextureDimension_TextureCubeArray)
            name = PushFormat(scratch, "%s, MipLevels = %u", name.data, desc.mipLevels);

        if (desc.dimension == TextureDimension_Texture2DMS ||
            desc.dimension == TextureDimension_Texture2DMSArray)
            name = PushFormat(scratch, "%s, SampleCount = %u, SampleQuality = %u", name.data, desc.sampleCount, desc.sampleQuality);

        const char* isRenderTarget = desc.isRenderTarget ? ", IsRenderTarget" : "";
        const char* isUAV = desc.isUAV ? ", IsUAV" : "";
        const char* isTypeless = desc.isTypeless ? ", IsTypeless" : "";

        return PushFormat(arena, "%s%s%s%s)", name.data, isRenderTarget, isUAV, isTypeless);
    }

    StringView GenerateBufferDebugName(Arena* arena, const BufferDesc& desc)
    {
        ArenaScope scratch(ScratchBegin(arena));
        StringView name = PushFormat(scratch, "Unnamed Buffer (ByteSize = %llu", (unsigned long long)desc.byteSize);

        if (desc.format != Format_UNKNOWN)
            name = PushFormat(scratch, "%s, Format = %s", name.data, GetFormatInfo(desc.format).name);

        if (desc.structStride > 0)
            name = PushFormat(scratch, "%s, StructStride = %u", name.data, desc.structStride);

        if (desc.isVolatile)
            name = PushFormat(scratch, "%s, IsVolatile, MaxVersions = %u", name.data, desc.maxVersions);

        const char* canHaveUAVs = desc.canHaveUAVs ? ", CanHaveUAVs" : "";
        const char* canHaveTypedViews = desc.canHaveTypedViews ? ", CanHaveTypedViews" : "";
        const char* canHaveRawViews = desc.canHaveRawViews ? ", CanHaveRawViews" : "";
        const char* isVertexBuffer = desc.isVertexBuffer ? ", IsVertexBuffer" : "";
        const char* isIndexBuffer = desc.isIndexBuffer ? ", IsIndexBuffer" : "";
        const char* isConstantBuffer = desc.isConstantBuffer ? ", IsConstantBuffer" : "";
        const char* isDrawIndirectArgs = desc.isDrawIndirectArgs ? ", IsDrawIndirectArgs" : "";
        const char* isAccelStructBuildInput = desc.isAccelStructBuildInput ? ", IsAccelStructBuildInput" : "";
        const char* isAccelStructStorage = desc.isAccelStructStorage ? ", IsAccelStructStorage" : "";
        const char* isShaderBindingTable = desc.isShaderBindingTable ? ", IsShaderBindingTable" : "";

        return PushFormat(arena, "%s%s%s%s%s%s%s%s%s%s%s)", name.data, canHaveUAVs, canHaveTypedViews, canHaveRawViews, isVertexBuffer, isIndexBuffer, isConstantBuffer, isDrawIndirectArgs, isAccelStructBuildInput, isAccelStructStorage, isShaderBindingTable);
    }

    void NotImplemented()
    {
        ASSERT(!"Not Implemented");  // NOLINT(clang-diagnostic-string-conversion)
    }

    void NotSupported()
    {
        ASSERT(!"Not Supported");  // NOLINT(clang-diagnostic-string-conversion)
    }

    void InvalidEnum()
    {
        ASSERT(!"Invalid Enumeration Value");  // NOLINT(clang-diagnostic-string-conversion)
    }

    BitSetAllocator::BitSetAllocator(const size_t capacity, bool multithreaded)
        : m_MultiThreaded(multithreaded)
    {
        m_Allocated = (bool*)MemAlloc(capacity);
        memset(m_Allocated, 0, capacity);
        m_Capacity = capacity;
    }

    int BitSetAllocate(BitSetAllocator& allocator)
    {
        if (allocator.m_MultiThreaded)
            MutexLock(&allocator.m_Mutex);

        int result = -1;

        int capacity = static_cast<int>(allocator.m_Capacity);
        for (int i = 0; i < capacity; i++)
        {
            int ii = (allocator.m_NextAvailable + i) % capacity;

            if (!allocator.m_Allocated[ii])
            {
                result = ii;
                allocator.m_NextAvailable = (ii + 1) % capacity;
                allocator.m_Allocated[ii] = true;
                break;
            }
        }

        if (allocator.m_MultiThreaded)
            MutexUnlock(&allocator.m_Mutex);

        return result;
    }

    void BitSetRelease(BitSetAllocator& allocator, const int index)
    {
        if (index >= 0 && index < static_cast<int>(allocator.m_Capacity))
        {
            if (allocator.m_MultiThreaded)
                MutexLock(&allocator.m_Mutex);

            allocator.m_Allocated[index] = false;
            allocator.m_NextAvailable = min(allocator.m_NextAvailable, index);

            if (allocator.m_MultiThreaded)
                MutexUnlock(&allocator.m_Mutex);
        }
    }

}
