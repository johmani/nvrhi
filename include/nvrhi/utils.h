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

#include <nvrhi/nvrhi.h>

namespace RHI::Utils
{
    NVRHI_API BlendState::RenderTarget CreateAddBlendState(
        BlendFactor srcBlend,
        BlendFactor dstBlend);


    NVRHI_API BufferDesc CreateStaticConstantBufferDesc(
        uint32 byteSize,
        StringView debugName);

    NVRHI_API BufferDesc CreateVolatileConstantBufferDesc(
        uint32 byteSize,
        StringView debugName,
        uint32 maxVersions);

    NVRHI_API bool CreateBindingSetAndLayout(
        Device* device, 
        RHI::ShaderType visibility,
        uint32 registerSpace,
        const BindingSetDesc& bindingSetDesc, 
        BindingLayoutHandle& bindingLayout, 
        BindingSetHandle& bindingSet,
        bool registerSpaceIsDescriptorSet = false);

    NVRHI_API void ClearColorAttachment(
        CommandList* commandList,
        Framebuffer* framebuffer,
        uint32 attachmentIndex,
        Color color
    );

    NVRHI_API void ClearDepthStencilAttachment(
        CommandList* commandList,
        Framebuffer* framebuffer,
        float depth,
        uint32 stencil
    );

    NVRHI_API void BuildBottomLevelAccelStruct(
        CommandList* commandList,
        RT::AccelStruct* as,
        const RT::AccelStructDesc& desc
    );

    // Places a UAV barrier on the provided texture.
    // Useful when doing multiple consecutive dispatch calls with the same resources but different constants.
    // Ignored if there was a call to setEnableUavBarriersForTexrure(..., false) on this texture.
    NVRHI_API void TextureUavBarrier(
        CommandList* commandList,
        Texture* texture);

    // Places a UAV barrier on the provided buffer.
    // Useful when doing multiple consecutive dispatch calls with the same resources but different constants.
    // Ignored if there was a call to setEnableUavBarriersForBuffer(..., false) on this buffer.
    NVRHI_API void BufferUavBarrier(
        CommandList* commandList,
        Buffer* buffer);

    // Selects a format from the supplied list that supports all the required features on the given device.
    // The formats are tested in the same order they're provided, and the first matching one is returned.
    // If no formats are matching, Format_UNKNOWN is returned.
    NVRHI_API Format ChooseFormat(
        Device* device,
        RHI::FormatSupport requiredFeatures,
        const RHI::Format* requestedFormats,
        size_t requestedFormatCount);
    
    NVRHI_API const char* GraphicsAPIToString(GraphicsAPI api);
    NVRHI_API const char* TextureDimensionToString(TextureDimension dimension);
    NVRHI_API StringView DebugNameToString(StringView debugName);
    NVRHI_API const char* ShaderStageToString(ShaderType stage);
    NVRHI_API const char* ResourceTypeToString(ResourceType type);
    NVRHI_API const char* FormatToString(Format format);
    NVRHI_API const char* CommandQueueToString(CommandQueue queue);

    StringView GenerateHeapDebugName(Arena* arena, const HeapDesc& desc);
    StringView GenerateTextureDebugName(Arena* arena, const TextureDesc& desc);
    StringView GenerateBufferDebugName(Arena* arena, const BufferDesc& desc);

    void NotImplemented();
    void NotSupported();
    void InvalidEnum();

    struct BitSetAllocator
    {
        explicit BitSetAllocator(size_t capacity, bool multithreaded);

        ~BitSetAllocator() { MemFree(m_Allocated); }

        int m_NextAvailable = 0;
        bool* m_Allocated = nullptr;
        size_t m_Capacity = 0;
        bool m_MultiThreaded;
        Mutex m_Mutex;
    };

    int BitSetAllocate(BitSetAllocator& allocator);
    void BitSetRelease(BitSetAllocator& allocator, int index);
    [[nodiscard]] inline size_t BitSetCapacity(const BitSetAllocator& allocator) { return allocator.m_Capacity; }

    // Automatic begin/end marker for command list
    struct ScopedMarker
    {
        CommandList* m_commandList;
        ScopedMarker(CommandList* commandList, const char* markerName) : m_commandList(commandList)
        {
            BeginMarker(m_commandList, markerName);
        }

        ScopedMarker(CommandListHandle* commandList, const char* markerName) :
            ScopedMarker(commandList->Get(), markerName)
        {}

        ~ScopedMarker()
        {
            EndMarker(m_commandList);
        }
    };

}
