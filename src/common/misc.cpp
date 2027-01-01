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

#include <nvrhi/nvrhi.h>
#include <nvrhi/utils.h>
namespace RHI
{
    // Do not move this function into the header.
    bool VerifyHeaderVersion(uint32 version)
    {
        return version == c_HeaderVersion;
    }

    TextureSlice Resolve(const TextureSlice& slice, const TextureDesc& desc)
    {
        TextureSlice ret(slice);

        ASSERT(slice.mipLevel < desc.mipLevels);

        if (slice.width == uint32(-1))
            ret.width = max(desc.width >> slice.mipLevel, 1u);

        if (slice.height == uint32(-1))
            ret.height = max(desc.height >> slice.mipLevel, 1u);

        if (slice.depth == uint32(-1))
        {
            if (desc.dimension == TextureDimension_Texture3D)
                ret.depth = max(desc.depth >> slice.mipLevel, 1u);
            else
                ret.depth = 1;
        }

        return ret;
    }
        
    TextureSubresourceSet Resolve(const TextureSubresourceSet& set, const TextureDesc& desc, bool singleMipLevel)
    {
        TextureSubresourceSet ret;
        ret.baseMipLevel = set.baseMipLevel;

        if (singleMipLevel)
        {
            ret.numMipLevels = 1;
        }
        else
        {
            int lastMipLevelPlusOne = min(set.baseMipLevel + set.numMipLevels, desc.mipLevels);
            ret.numMipLevels = MipLevel(max(0u, lastMipLevelPlusOne - set.baseMipLevel));
        }

        switch (desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case TextureDimension_Texture1DArray:
        case TextureDimension_Texture2DArray:
        case TextureDimension_TextureCube:
        case TextureDimension_TextureCubeArray:
        case TextureDimension_Texture2DMSArray: {
            ret.baseArraySlice = set.baseArraySlice;
            int lastArraySlicePlusOne = min(set.baseArraySlice + set.numArraySlices, desc.arraySize);
            ret.numArraySlices = ArraySlice(max(0u, lastArraySlicePlusOne - set.baseArraySlice));
            break;
        }
        default: 
            ret.baseArraySlice = 0;
            ret.numArraySlices = 1;
            break;
        }

        return ret;
    }

    bool IsEntireTexture(const TextureSubresourceSet& set, const TextureDesc& desc)
    {
        if (set.baseMipLevel > 0u || set.baseMipLevel + set.numMipLevels < desc.mipLevels)
            return false;

        switch (desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case TextureDimension_Texture1DArray:
        case TextureDimension_Texture2DArray:
        case TextureDimension_TextureCube:
        case TextureDimension_TextureCubeArray:
        case TextureDimension_Texture2DMSArray: 
            if (set.baseArraySlice > 0u || set.baseArraySlice + set.numArraySlices < desc.arraySize)
                return false;
        default:
            return true;
        }
    }
    
    BufferRange Resolve(const BufferRange& range, const BufferDesc& desc)
    {
        BufferRange result;
        result.byteOffset = min(range.byteOffset, desc.byteSize);
        if (range.byteSize == 0)
            result.byteSize = desc.byteSize - result.byteOffset;
        else
            result.byteSize = min(range.byteSize, desc.byteSize - result.byteOffset);
        return result;
    }
    
    bool UsesConstantColor(const BlendState::RenderTarget& target)
    {
        return target.srcBlend == BlendFactor_ConstantColor || target.srcBlend == BlendFactor_OneMinusConstantColor ||
            target.destBlend == BlendFactor_ConstantColor || target.destBlend == BlendFactor_OneMinusConstantColor ||
            target.srcBlendAlpha == BlendFactor_ConstantColor || target.srcBlendAlpha == BlendFactor_OneMinusConstantColor ||
            target.destBlendAlpha == BlendFactor_ConstantColor || target.destBlendAlpha == BlendFactor_OneMinusConstantColor;
    }

    bool UsesConstantColor(const BlendState& state, uint32 numTargets)
    {
        for (uint32 rt = 0; rt < numTargets; rt++)
        {
            if (UsesConstantColor(state.targets[rt]))
                return true;
        }

        return false;
    }
    
    FramebufferInfo::FramebufferInfo(const FramebufferDesc& desc)
    {
        for (size_t i = 0; i < desc.colorAttachments.size; i++)
        {
            const FramebufferAttachment& attachment = desc.colorAttachments[i];
            ArrayPush(colorFormats, attachment.format == Format_UNKNOWN && attachment.texture ? GetDesc(attachment.texture).format : attachment.format);
        }

        if (Valid(desc.depthAttachment))
        {
            const TextureDesc& textureDesc = GetDesc(desc.depthAttachment.texture);
            depthFormat = textureDesc.format;
            sampleCount = textureDesc.sampleCount;
            sampleQuality = textureDesc.sampleQuality;
        }
        else if (!ArrayEmpty(desc.colorAttachments) && Valid(desc.colorAttachments[0]))
        {
            const TextureDesc& textureDesc = GetDesc(desc.colorAttachments[0].texture);
            sampleCount = textureDesc.sampleCount;
            sampleQuality = textureDesc.sampleQuality;
        }
    }

    FramebufferInfoEx::FramebufferInfoEx(const FramebufferDesc& desc)
        : FramebufferInfo(desc)
    {
        if (Valid(desc.depthAttachment))
        {
            const TextureDesc& textureDesc = GetDesc(desc.depthAttachment.texture);
            TextureSubresourceSet const subresources = Resolve(desc.depthAttachment.subresources, textureDesc, true);
            width = max(textureDesc.width >> subresources.baseMipLevel, 1u);
            height = max(textureDesc.height >> subresources.baseMipLevel, 1u);
            arraySize = subresources.numArraySlices;
        }
        else if (!ArrayEmpty(desc.colorAttachments) && Valid(desc.colorAttachments[0]))
        {
            const TextureDesc& textureDesc = GetDesc(desc.colorAttachments[0].texture);
            TextureSubresourceSet const subresources = Resolve(desc.colorAttachments[0].subresources, textureDesc, true);
            width = max(textureDesc.width >> subresources.baseMipLevel, 1u);
            height = max(textureDesc.height >> subresources.baseMipLevel, 1u);
            arraySize = subresources.numArraySlices;
        }
    }

    void SetResourceStatesForFramebuffer(CommandList* commandList, Framebuffer* framebuffer)
    {
        const FramebufferDesc& desc = RHI::GetDesc(framebuffer);

        for (const auto& attachment : desc.colorAttachments)
        {
            SetTextureState(commandList, attachment.texture, attachment.subresources,
                ResourceStates_RenderTarget);
        }

        if (Valid(desc.depthAttachment))
        {
            SetTextureState(commandList, desc.depthAttachment.texture, desc.depthAttachment.subresources,
                desc.depthAttachment.isReadOnly ? ResourceStates_DepthRead : ResourceStates_DepthWrite);
        }
        
        if (Valid(desc.shadingRateAttachment))
        {
            SetTextureState(commandList, desc.shadingRateAttachment.texture, desc.shadingRateAttachment.subresources,
                RHI::ResourceStates_ShadingRateSurface);
        }
    }
    
    size_t CoopVec::GetDataTypeSize(CoopVec::DataType type)
    {
        switch (type)
        {
        case CoopVec::DataType_UInt8:
        case CoopVec::DataType_SInt8:
            return 1;
        case CoopVec::DataType_UInt8Packed:
        case CoopVec::DataType_SInt8Packed:
            // Not sure if this is correct or even relevant because packed types
            // cannot be used in matrices accessible from the host side.
            return 1;
        case CoopVec::DataType_UInt16:
        case CoopVec::DataType_SInt16:
            return 2;
        case CoopVec::DataType_UInt32:
        case CoopVec::DataType_SInt32:
            return 4;
        case CoopVec::DataType_UInt64:
        case CoopVec::DataType_SInt64:
            return 8;
        case CoopVec::DataType_FloatE4M3:
        case CoopVec::DataType_FloatE5M2:
            return 1;
        case CoopVec::DataType_Float16:
        case CoopVec::DataType_BFloat16:
            return 2;
        case CoopVec::DataType_Float32:
            return 4;
        case CoopVec::DataType_Float64:
            return 8;
        default:
            Utils::InvalidEnum();
            return 0;
        }
    }

    size_t CoopVec::GetOptimalMatrixStride(CoopVec::DataType type, CoopVec::MatrixLayout layout, uint32 rows, uint32 columns)
    {
        size_t const dataTypeSize = CoopVec::GetDataTypeSize(type);
        
        switch (layout)
        {
        case CoopVec::MatrixLayout_RowMajor:
            return dataTypeSize * columns;
            break;
        case CoopVec::MatrixLayout_ColumnMajor:
            return dataTypeSize * rows;
            break;
        default:
            return 0;
        }
    }

} // namespace nvrhi
