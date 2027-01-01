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

    TextureSlice TextureSlice::Resolve(const TextureDesc& desc) const
    {
        TextureSlice ret(*this);

        ASSERT(mipLevel < desc.mipLevels);

        if (width == uint32(-1))
            ret.width = max(desc.width >> mipLevel, 1u);

        if (height == uint32(-1))
            ret.height = max(desc.height >> mipLevel, 1u);

        if (depth == uint32(-1))
        {
            if (desc.dimension == TextureDimension_Texture3D)
                ret.depth = max(desc.depth >> mipLevel, 1u);
            else
                ret.depth = 1;
        }

        return ret;
    }
        
    TextureSubresourceSet TextureSubresourceSet::Resolve(const TextureDesc& desc, bool singleMipLevel) const
    {
        TextureSubresourceSet ret;
        ret.baseMipLevel = baseMipLevel;

        if (singleMipLevel)
        {
            ret.numMipLevels = 1;
        }
        else
        {
            int lastMipLevelPlusOne = min(baseMipLevel + numMipLevels, desc.mipLevels);
            ret.numMipLevels = MipLevel(max(0u, lastMipLevelPlusOne - baseMipLevel));
        }

        switch (desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case TextureDimension_Texture1DArray:
        case TextureDimension_Texture2DArray:
        case TextureDimension_TextureCube:
        case TextureDimension_TextureCubeArray:
        case TextureDimension_Texture2DMSArray: {
            ret.baseArraySlice = baseArraySlice;
            int lastArraySlicePlusOne = min(baseArraySlice + numArraySlices, desc.arraySize);
            ret.numArraySlices = ArraySlice(max(0u, lastArraySlicePlusOne - baseArraySlice));
            break;
        }
        default: 
            ret.baseArraySlice = 0;
            ret.numArraySlices = 1;
            break;
        }

        return ret;
    }

    bool TextureSubresourceSet::IsEntireTexture(const TextureDesc& desc) const
    {
        if (baseMipLevel > 0u || baseMipLevel + numMipLevels < desc.mipLevels)
            return false;

        switch (desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case TextureDimension_Texture1DArray:
        case TextureDimension_Texture2DArray:
        case TextureDimension_TextureCube:
        case TextureDimension_TextureCubeArray:
        case TextureDimension_Texture2DMSArray: 
            if (baseArraySlice > 0u || baseArraySlice + numArraySlices < desc.arraySize)
                return false;
        default:
            return true;
        }
    }
    
    BufferRange BufferRange::Resolve(const BufferDesc& desc) const
    {
        BufferRange result;
        result.byteOffset = min(byteOffset, desc.byteSize);
        if (byteSize == 0)
            result.byteSize = desc.byteSize - result.byteOffset;
        else
            result.byteSize = min(byteSize, desc.byteSize - result.byteOffset);
        return result;
    }
    
    bool BlendState::RenderTarget::UsesConstantColor() const
    {
        return srcBlend == BlendFactor_ConstantColor || srcBlend == BlendFactor_OneMinusConstantColor ||
            destBlend == BlendFactor_ConstantColor || destBlend == BlendFactor_OneMinusConstantColor ||
            srcBlendAlpha == BlendFactor_ConstantColor || srcBlendAlpha == BlendFactor_OneMinusConstantColor ||
            destBlendAlpha == BlendFactor_ConstantColor || destBlendAlpha == BlendFactor_OneMinusConstantColor;
    }

    bool BlendState::UsesConstantColor(uint32 numTargets) const
    {
        for (uint32 rt = 0; rt < numTargets; rt++)
        {
            if (targets[rt].UsesConstantColor())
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

        if (desc.depthAttachment.Valid())
        {
            const TextureDesc& textureDesc = GetDesc(desc.depthAttachment.texture);
            depthFormat = textureDesc.format;
            sampleCount = textureDesc.sampleCount;
            sampleQuality = textureDesc.sampleQuality;
        }
        else if (!ArrayEmpty(desc.colorAttachments) && desc.colorAttachments[0].Valid())
        {
            const TextureDesc& textureDesc = GetDesc(desc.colorAttachments[0].texture);
            sampleCount = textureDesc.sampleCount;
            sampleQuality = textureDesc.sampleQuality;
        }
    }

    FramebufferInfoEx::FramebufferInfoEx(const FramebufferDesc& desc)
        : FramebufferInfo(desc)
    {
        if (desc.depthAttachment.Valid())
        {
            const TextureDesc& textureDesc = GetDesc(desc.depthAttachment.texture);
            TextureSubresourceSet const subresources = desc.depthAttachment.subresources.Resolve(textureDesc, true);
            width = max(textureDesc.width >> subresources.baseMipLevel, 1u);
            height = max(textureDesc.height >> subresources.baseMipLevel, 1u);
            arraySize = subresources.numArraySlices;
        }
        else if (!ArrayEmpty(desc.colorAttachments) && desc.colorAttachments[0].Valid())
        {
            const TextureDesc& textureDesc = GetDesc(desc.colorAttachments[0].texture);
            TextureSubresourceSet const subresources = desc.colorAttachments[0].subresources.Resolve(textureDesc, true);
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

        if (desc.depthAttachment.Valid())
        {
            SetTextureState(commandList, desc.depthAttachment.texture, desc.depthAttachment.subresources,
                desc.depthAttachment.isReadOnly ? ResourceStates_DepthRead : ResourceStates_DepthWrite);
        }
        
        if (desc.shadingRateAttachment.Valid())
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
