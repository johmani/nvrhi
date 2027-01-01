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
#include <nvrhi/common/misc.h>

namespace RHI
{

    Object GetNativeObject(Texture* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::c_D3D11_Resource:
            return Object(object->resource);
        case ObjectTypes::c_SharedHandle:
            return Object(object->resource);
        default:
            return nullptr;
        }
    }

    Object GetNativeView(Texture* texture, ObjectType objectType, Format format, TextureSubresourceSet subresources, TextureDimension dimension, bool isReadOnlyDSV,
        uint16 overrideComponentMapping)
    {
        switch (objectType)
        {
        case ObjectTypes::c_D3D11_RenderTargetView:
            return GetRTV(texture, format, subresources);
        case ObjectTypes::c_D3D11_DepthStencilView:
            return GetDSV(texture, subresources, isReadOnlyDSV);
        case ObjectTypes::c_D3D11_ShaderResourceView:
        {
                // D3D11_SHADER_RESOURCE_VIEW_DESC has no component-mapping field.
                ComponentMapping mapping = ResolveComponentMapping(overrideComponentMapping, texture->desc.defaultComponentMapping);
                if (!ComponentMappingIsIdentity(mapping))
                    Utils::NotSupported();
                return GetSRV(texture, format, subresources, dimension);
        }
        case ObjectTypes::c_D3D11_UnorderedAccessView:
            return GetUAV(texture, format, subresources, dimension);
        default:
            return nullptr;
        }
    }

    TextureHandle CreateStagingBackingTexture(const Device* device, const TextureDesc& d, CpuAccessMode cpuAccess)
    {
        if (d.isVirtual)
        {
            Utils::NotSupported();
            return nullptr;
        }

        D3D11_USAGE usage = (cpuAccess == CpuAccessMode_None ? D3D11_USAGE_DEFAULT : D3D11_USAGE_STAGING);

        const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(d.format);
        const FormatInfo& formatInfo = GetFormatInfo(d.format);

        // convert flags
        UINT bindFlags;
        bindFlags = 0;
        if (cpuAccess == CpuAccessMode_None)
        {
            if (d.isShaderResource)
                bindFlags |= D3D11_BIND_SHADER_RESOURCE;
            if (d.isRenderTarget)
                bindFlags |= (formatInfo.hasDepth || formatInfo.hasStencil) ? D3D11_BIND_DEPTH_STENCIL : D3D11_BIND_RENDER_TARGET;
            if (d.isUAV)
                bindFlags |= D3D11_BIND_UNORDERED_ACCESS;
        }

        UINT cpuAccessFlags = 0;
        if (cpuAccess == CpuAccessMode_Read)
            cpuAccessFlags = D3D11_CPU_ACCESS_READ;
        if (cpuAccess == CpuAccessMode_Write)
            cpuAccessFlags = D3D11_CPU_ACCESS_WRITE;

        UINT miscFlags = 0;
        bool isShared = false;
        if ((d.sharedResourceFlags & SharedResourceFlags_Shared_NTHandle) != 0) {
            miscFlags |= D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
            isShared = true;
        }
        else if ((d.sharedResourceFlags & SharedResourceFlags_Shared) != 0) {
            miscFlags |= D3D11_RESOURCE_MISC_SHARED;
            isShared = true;
        }

        D3D11::ComPtr<ID3D11Resource> pResource;

        switch (d.dimension)
        {
        case TextureDimension_Texture1D:
        case TextureDimension_Texture1DArray: {

            D3D11_TEXTURE1D_DESC desc11;
            desc11.Width = d.width;
            desc11.MipLevels = d.mipLevels;
            desc11.ArraySize = d.arraySize;
            desc11.Format = d.isTypeless ? formatMapping.resourceFormat : formatMapping.rtvFormat;
            desc11.Usage = usage;
            desc11.BindFlags = bindFlags;
            desc11.CPUAccessFlags = cpuAccessFlags;
            desc11.MiscFlags = miscFlags;

            D3D11::ComPtr<ID3D11Texture1D> newTexture;
            const HRESULT res = device->m_Context.device->CreateTexture1D(&desc11, nullptr, &newTexture);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(d.debugName);
                ContextErrorf(device->m_Context, "CreateTexture1D call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
                return nullptr;
            }

            pResource = newTexture;
            break;
        }
        case TextureDimension_Texture2D:
        case TextureDimension_Texture2DArray:
        case TextureDimension_TextureCube:
        case TextureDimension_TextureCubeArray:
        case TextureDimension_Texture2DMS:
        case TextureDimension_Texture2DMSArray: {

            D3D11_TEXTURE2D_DESC desc11;
            desc11.Width = d.width;
            desc11.Height = d.height;
            desc11.MipLevels = d.mipLevels;
            desc11.ArraySize = d.arraySize;
            desc11.Format = d.isTypeless ? formatMapping.resourceFormat : formatMapping.rtvFormat;
            desc11.SampleDesc.Count = d.sampleCount;
            desc11.SampleDesc.Quality = d.sampleQuality;
            desc11.Usage = usage;
            desc11.BindFlags = bindFlags;
            desc11.CPUAccessFlags = cpuAccessFlags;

            if (d.dimension == TextureDimension_TextureCube || d.dimension == TextureDimension_TextureCubeArray)
                desc11.MiscFlags = miscFlags | D3D11_RESOURCE_MISC_TEXTURECUBE;
            else
                desc11.MiscFlags = miscFlags;

            D3D11::ComPtr<ID3D11Texture2D> newTexture;
            const HRESULT res = device->m_Context.device->CreateTexture2D(&desc11, nullptr, &newTexture);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(d.debugName);
                ContextErrorf(device->m_Context, "CreateTexture2D call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
                return nullptr;
            }

            pResource = newTexture;
            break;
        }

        case TextureDimension_Texture3D: {

            D3D11_TEXTURE3D_DESC desc11;
            desc11.Width = d.width;
            desc11.Height = d.height;
            desc11.Depth = d.depth;
            desc11.MipLevels = d.mipLevels;
            desc11.Format = d.isTypeless ? formatMapping.resourceFormat : formatMapping.rtvFormat;
            desc11.Usage = usage;
            desc11.BindFlags = bindFlags;
            desc11.CPUAccessFlags = cpuAccessFlags;
            desc11.MiscFlags = miscFlags;

            D3D11::ComPtr<ID3D11Texture3D> newTexture;
            HRESULT res = device->m_Context.device->CreateTexture3D(&desc11, nullptr, &newTexture);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(d.debugName);
                ContextErrorf(device->m_Context, "CreateTexture3D call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
                return nullptr;
            }

            pResource = newTexture;
            break;
        }

        case TextureDimension_Unknown:
        default:
            Utils::InvalidEnum();
            return nullptr;
        }

        if (!StrEmpty(d.debugName))
            D3D11::SetDebugName(pResource, d.debugName);
        
        HANDLE sharedHandle = nullptr;
        if(isShared)
        {
            D3D11::ComPtr<IDXGIResource1> pDxgiResource1;
            if (SUCCEEDED(pResource->QueryInterface(IID_PPV_ARGS(&pDxgiResource1))))
                pDxgiResource1->GetSharedHandle(&sharedHandle);    
        }

        Texture* texture = NewNamedResource<Texture>(device->m_Context, d);
        texture->resource = pResource;
        texture->sharedHandle = sharedHandle;
        return TextureHandle::Create(texture);
    }

    TextureHandle CreateTexture(Device* device, const TextureDesc& d)
    {
        return CreateStagingBackingTexture(device, d, CpuAccessMode_None);
    }

    MemoryRequirements GetTextureMemoryRequirements(Device* device, Texture*)
    {
        Utils::NotSupported();
        return MemoryRequirements();
    }

    bool BindTextureMemory(Device* device, Texture*, Heap*, uint64)
    {
        Utils::NotSupported();
        return false;
    }
    
    TextureHandle CreateHandleForNativeTexture(Device* device, ObjectType objectType, Object _texture, const TextureDesc& desc)
    {
        if (!_texture.pointer)
            return nullptr;

        if (objectType != ObjectTypes::c_D3D11_Resource)
            return nullptr;

        Texture* texture = NewNamedResource<Texture>(device->m_Context, desc);
        texture->resource = static_cast<ID3D11Resource*>(_texture.pointer);

        return TextureHandle::Create(texture);
    }
    
    StagingTextureHandle CreateStagingTexture(Device* device, const TextureDesc& d, CpuAccessMode cpuAccess)
    {
        ASSERT(cpuAccess != CpuAccessMode_None);
        StagingTexture *ret = new StagingTexture();
        ret->texture = CreateStagingBackingTexture(device, d, cpuAccess);
        ret->cpuAccess = cpuAccess;
        return StagingTextureHandle::Create(ret);
    }

    void ClearTextureFloat(CommandList* commandList, Texture* texture, TextureSubresourceSet subresources, const Color& clearColor)
    {

#ifdef _DEBUG
        const FormatInfo& formatInfo = GetFormatInfo(texture->desc.format);
        ASSERT(!formatInfo.hasDepth && !formatInfo.hasStencil);
        ASSERT(texture->desc.isUAV || texture->desc.isRenderTarget);
#endif

        subresources = Resolve(subresources, texture->desc, false);
        
        for(MipLevel mipLevel = subresources.baseMipLevel; mipLevel < subresources.baseMipLevel + subresources.numMipLevels; mipLevel++)
        {
            TextureSubresourceSet currentMipSlice = TextureSubresourceSet(mipLevel, 1, subresources.baseArraySlice, subresources.numArraySlices);
            
            if (texture->desc.isUAV)
            {
                ID3D11UnorderedAccessView* uav = GetUAV(texture, Format_UNKNOWN, currentMipSlice, TextureDimension_Unknown);

                commandList->m_Context.immediateContext->ClearUnorderedAccessViewFloat(uav, &clearColor.r);
            }
            else if (texture->desc.isRenderTarget)
            {
                ID3D11RenderTargetView* rtv = GetRTV(texture, Format_UNKNOWN, currentMipSlice);

                commandList->m_Context.immediateContext->ClearRenderTargetView(rtv, &clearColor.r);
            }
            else
            {
                break;
            }
        }
    }

    void ClearDepthStencilTexture(CommandList* commandList, Texture* texture, TextureSubresourceSet subresources, bool clearDepth, float depth, bool clearStencil, uint8 stencil)
    {
        if (!clearDepth && !clearStencil)
        {
            return;
        }

#ifdef _DEBUG
        const FormatInfo& formatInfo = GetFormatInfo(texture->desc.format);
        ASSERT(texture->desc.isRenderTarget);
        ASSERT(formatInfo.hasDepth || formatInfo.hasStencil);
#endif

        subresources = Resolve(subresources, texture->desc, false);

        for (MipLevel mipLevel = subresources.baseMipLevel; mipLevel < subresources.baseMipLevel + subresources.numMipLevels; mipLevel++)
        {
            TextureSubresourceSet currentMipSlice = TextureSubresourceSet(mipLevel, 1, subresources.baseArraySlice, subresources.numArraySlices);

            ID3D11DepthStencilView* dsv = GetDSV(texture, currentMipSlice);

            if (dsv)
            {
                UINT clearFlags = 0;
                if (clearDepth)   clearFlags |= D3D11_CLEAR_DEPTH;
                if (clearStencil) clearFlags |= D3D11_CLEAR_STENCIL;
                commandList->m_Context.immediateContext->ClearDepthStencilView(dsv, clearFlags, depth, stencil);
            }
        }
    }

    void ClearTextureUInt(CommandList* commandList, Texture* texture, TextureSubresourceSet subresources, uint32 clearColor)
    {
        const FormatInfo& formatInfo = GetFormatInfo(texture->desc.format);
#ifdef _DEBUG
        ASSERT(!formatInfo.hasDepth && !formatInfo.hasStencil);
        ASSERT(texture->desc.isUAV || texture->desc.isRenderTarget);
        ASSERT(formatInfo.blockSize == 1);
#endif

        Format interpretFormat = texture->desc.format;
        if (texture->desc.isTypeless)
        {
            if (!(formatInfo.hasDepth || formatInfo.hasStencil))
            {
                switch (formatInfo.bytesPerBlock)
                {
                    case 1:
                        interpretFormat = Format_R8_UINT;
                        break;
                    case 2:
                        interpretFormat = Format_R16_UINT;
                        break;
                    case 4:
                        interpretFormat = Format_R32_UINT;
                        break;
                    case 8:
                        interpretFormat = Format_RG32_UINT;
                        break;
                    case 12:
                        interpretFormat = Format_RGB32_UINT;
                        break;
                    case 16:
                        interpretFormat = Format_RGBA32_UINT;
                        break;
                }
            }
        }

        subresources = Resolve(subresources, texture->desc, false);

        for (MipLevel mipLevel = subresources.baseMipLevel; mipLevel < subresources.baseMipLevel + subresources.numMipLevels; mipLevel++)
        {
            TextureSubresourceSet currentMipSlice = TextureSubresourceSet(mipLevel, 1, subresources.baseArraySlice, subresources.numArraySlices);

            if (texture->desc.isUAV)
            {
                ID3D11UnorderedAccessView* uav = GetUAV(texture, interpretFormat, currentMipSlice, TextureDimension_Unknown);

                uint32 clearValues[4] = { clearColor, clearColor, clearColor, clearColor };
                commandList->m_Context.immediateContext->ClearUnorderedAccessViewUint(uav, clearValues);
            }
            else if (texture->desc.isRenderTarget)
            {
                ID3D11RenderTargetView* rtv = GetRTV(texture, Format_UNKNOWN, currentMipSlice);

                float clearValues[4] = { float(clearColor), float(clearColor), float(clearColor), float(clearColor) };
                commandList->m_Context.immediateContext->ClearRenderTargetView(rtv, clearValues);
            }
            else
            {
                break;
            }
        }
    }

    void ClearSamplerFeedbackTexture(CommandList* commandList, SamplerFeedbackTexture* texture)
    {
        (void)texture;

        Utils::NotSupported();
    }

    void DecodeSamplerFeedbackTexture(CommandList* commandList, Buffer* buffer, SamplerFeedbackTexture* texture, Format format)
    {
        (void)buffer;
        (void)texture;
        (void)format;

        Utils::NotSupported();
    }

    void SetSamplerFeedbackTextureState(CommandList* commandList, SamplerFeedbackTexture* texture, ResourceStates stateBits)
    {
        (void)texture;
        (void)stateBits;

        Utils::NotSupported();
    }

    void CopyTextureResource(CommandList* commandList,
        ID3D11Resource *dst, const TextureDesc& dstDesc, const TextureSlice& dstSlice,
                                             ID3D11Resource *src, const TextureDesc& srcDesc, const TextureSlice& srcSlice)
    {
        auto resolvedSrcSlice = Resolve(srcSlice, srcDesc);
        auto resolvedDstSlice = Resolve(dstSlice, dstDesc);

        ASSERT(resolvedDstSlice.width == resolvedSrcSlice.width);
        ASSERT(resolvedDstSlice.height == resolvedSrcSlice.height);

        UINT srcSubresource = D3D11CalcSubresource(resolvedSrcSlice.mipLevel, resolvedSrcSlice.arraySlice, srcDesc.mipLevels);
        UINT dstSubresource = D3D11CalcSubresource(resolvedDstSlice.mipLevel, resolvedDstSlice.arraySlice, dstDesc.mipLevels);

        D3D11_BOX srcBox;
        srcBox.left = resolvedSrcSlice.x;
        srcBox.top = resolvedSrcSlice.y;
        srcBox.front = resolvedSrcSlice.z;
        srcBox.right = resolvedSrcSlice.x + resolvedSrcSlice.width;
        srcBox.bottom = resolvedSrcSlice.y + resolvedSrcSlice.height;
        srcBox.back = resolvedSrcSlice.z + resolvedSrcSlice.depth;

        commandList->m_Context.immediateContext->CopySubresourceRegion(dst,
                                       dstSubresource,
                                       resolvedDstSlice.x, resolvedDstSlice.y, resolvedDstSlice.z,
                                       src,
                                       srcSubresource,
                                       &srcBox);
    }

    void CopyTexture(CommandList* commandList, Texture* dst, const TextureSlice& dstSlice, Texture* src, const TextureSlice& srcSlice)
    {
        CopyTextureResource(commandList, dst->resource, dst->desc, dstSlice,
                    src->resource, src->desc, srcSlice);
    }

    void CopyTexture(CommandList* commandList, StagingTexture* dst, const TextureSlice& dstSlice, Texture* src, const TextureSlice& srcSlice)
    {
        CopyTextureResource(commandList, dst->texture->resource, dst->texture->desc, dstSlice,
                    src->resource, src->desc, srcSlice);
    }

    void CopyTexture(CommandList* commandList, Texture* dst, const TextureSlice& dstSlice, StagingTexture* src, const TextureSlice& srcSlice)
    {
        CopyTextureResource(commandList, dst->resource, dst->desc, dstSlice,
                    src->texture->resource, src->texture->desc, srcSlice);
    }

    void WriteTexture(CommandList* commandList, Texture* dest, uint32 arraySlice, uint32 mipLevel, const void* data, size_t rowPitch, size_t depthPitch)
    {
        UINT subresource = D3D11CalcSubresource(mipLevel, arraySlice, dest->desc.mipLevels);

        commandList->m_Context.immediateContext->UpdateSubresource(dest->resource, subresource, nullptr, data, UINT(rowPitch), UINT(depthPitch));
    }

    void ResolveTexture(CommandList* commandList, Texture* dest, const TextureSubresourceSet& dstSubresources, Texture* src, const TextureSubresourceSet& srcSubresources)
    {
        TextureSubresourceSet dstSR = Resolve(dstSubresources, dest->desc, false);
        TextureSubresourceSet srcSR = Resolve(srcSubresources, src->desc, false);

        if (dstSR.numArraySlices != srcSR.numArraySlices || dstSR.numMipLevels != srcSR.numMipLevels)
            // let the validation layer handle the messages
            return;

        const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(dest->desc.format);

        for (ArraySlice arrayIndex = 0; arrayIndex < dstSR.numArraySlices; arrayIndex++)
        {
            for (MipLevel mipLevel = 0; mipLevel < dstSR.numMipLevels; mipLevel++)
            {
                uint32 dstSubresource = D3D11CalcSubresource(mipLevel + dstSR.baseMipLevel, arrayIndex + dstSR.baseArraySlice, dest->desc.mipLevels);
                uint32 srcSubresource = D3D11CalcSubresource(mipLevel + srcSR.baseMipLevel, arrayIndex + srcSR.baseArraySlice, src->desc.mipLevels);
                commandList->m_Context.immediateContext->ResolveSubresource(dest->resource, dstSubresource, src->resource, srcSubresource, formatMapping.rtvFormat);
            }
        }
    }

    void * MapStagingTexture(Device* device, StagingTexture* stagingTexture, const TextureSlice& slice, CpuAccessMode cpuAccess, size_t *outRowPitch)
    {
        ASSERT(slice.x == 0);
        ASSERT(slice.y == 0);
        ASSERT(cpuAccess != CpuAccessMode_None);

        Texture *t = stagingTexture->texture;
        auto resolvedSlice = Resolve(slice, t->desc);

        D3D11_MAP mapType;
        switch(cpuAccess)  // NOLINT(clang-diagnostic-switch-enum)
        {
            case CpuAccessMode_Read:
                ASSERT(stagingTexture->cpuAccess == CpuAccessMode_Read);
                mapType = D3D11_MAP_READ;
                break;

            case CpuAccessMode_Write:
                ASSERT(stagingTexture->cpuAccess == CpuAccessMode_Write);
                mapType = D3D11_MAP_WRITE;
                break;

            default:
                ContextError(device->m_Context, "Unsupported CpuAccessMode in mapStagingTexture");
                return nullptr;
        }

        UINT subresource = D3D11CalcSubresource(resolvedSlice.mipLevel, resolvedSlice.arraySlice, t->desc.mipLevels);

        D3D11_MAPPED_SUBRESOURCE res;
        if (SUCCEEDED(device->m_Context.immediateContext->Map(t->resource, subresource, mapType, 0, &res)))
        {
            stagingTexture->mappedSubresource = subresource;
            *outRowPitch = (size_t) res.RowPitch;
            return res.pData;
        } else {
            return nullptr;
        }
    }

    void UnmapStagingTexture(Device* device, StagingTexture* t)
    {
        ASSERT(t->mappedSubresource != UINT(-1));
        device->m_Context.immediateContext->Unmap(t->texture->resource, t->mappedSubresource);
        t->mappedSubresource = UINT(-1);
    }
    
    ID3D11ShaderResourceView* GetSRV(Texture* texture, Format format, TextureSubresourceSet subresources, TextureDimension dimension)
    {
        if (format == Format_UNKNOWN)
        {
            format = texture->desc.format;
        }

        if (dimension == TextureDimension_Unknown)
        {
            dimension = texture->desc.dimension;
        }

        subresources = Resolve(subresources, texture->desc, false);

        D3D11::ComPtr<ID3D11ShaderResourceView>& srvPtr = ViewCacheGet(texture->m_ShaderResourceViews, TextureBindingKey(subresources, format));
        if (srvPtr == nullptr)
        {
            //we haven't seen texture one before
            D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
            viewDesc.Format = getDxgiFormatMapping(format).srvFormat;

            switch (dimension)  // NOLINT(clang-diagnostic-switch-enum)
            {
            case TextureDimension_Texture1D:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1D.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.Texture1D.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_Texture1DArray:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE1DARRAY;
                viewDesc.Texture1DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture1DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture1DArray.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.Texture1DArray.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_Texture2D:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2D.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.Texture2D.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_Texture2DArray:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
                viewDesc.Texture2DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture2DArray.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.Texture2DArray.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_TextureCube:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
                viewDesc.TextureCube.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.TextureCube.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_TextureCubeArray:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY;
                viewDesc.TextureCubeArray.First2DArrayFace = subresources.baseArraySlice;
                viewDesc.TextureCubeArray.NumCubes = subresources.numArraySlices / 6;
                viewDesc.TextureCubeArray.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.TextureCubeArray.MipLevels = subresources.numMipLevels;
                break;
            case TextureDimension_Texture2DMS:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMS;
                break;
            case TextureDimension_Texture2DMSArray:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY;
                viewDesc.Texture2DMSArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DMSArray.ArraySize = subresources.numArraySlices;
                break;
            case TextureDimension_Texture3D:
                viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
                viewDesc.Texture3D.MostDetailedMip = subresources.baseMipLevel;
                viewDesc.Texture3D.MipLevels = subresources.numMipLevels;
                break;
            default: {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                const char* dimension = Utils::TextureDimensionToString(texture->desc.dimension);
                ContextErrorf(texture->m_Context, "Texture %.*s has unsupported dimension for SRV: %s", int(debugName.size), debugName.data, dimension);
                return nullptr;
            }
            }

            const HRESULT res = texture->m_Context.device->CreateShaderResourceView(texture->resource, &viewDesc, &srvPtr);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                ContextErrorf(texture->m_Context, "CreateShaderResourceView call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
            }
        }
        return srvPtr;
    }

    ID3D11RenderTargetView* GetRTVForAttachment(Device* device, const FramebufferAttachment& attachment)
    {
        Texture* texture = attachment.texture;

        if (texture)
            return GetRTV(texture, attachment.format, attachment.subresources);

        return nullptr;
    }

    ID3D11RenderTargetView* GetRTV(Texture* texture, Format format, TextureSubresourceSet subresources)
    {
        if (format == Format_UNKNOWN)
        {
            format = texture->desc.format;
        }

        subresources = Resolve(subresources, texture->desc, true);

        D3D11::ComPtr<ID3D11RenderTargetView>& rtvPtr = ViewCacheGet(texture->m_RenderTargetViews, TextureBindingKey(subresources, format));
        if (rtvPtr == nullptr)
        {
            //we haven't seen texture one before
            D3D11_RENDER_TARGET_VIEW_DESC viewDesc;
            viewDesc.Format = getDxgiFormatMapping(format).rtvFormat;

            switch (texture->desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
            {
            case TextureDimension_Texture1D:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture1DArray:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE1DARRAY;
                viewDesc.Texture1DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture1DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture1DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2D:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2DArray:
            case TextureDimension_TextureCube:
            case TextureDimension_TextureCubeArray:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
                viewDesc.Texture2DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture2DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2DMS:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DMS;
                break;
            case TextureDimension_Texture2DMSArray:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY;
                viewDesc.Texture2DMSArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DMSArray.ArraySize = subresources.numArraySlices;
                break;
            case TextureDimension_Texture3D:
                viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
                viewDesc.Texture3D.FirstWSlice = subresources.baseArraySlice;
                viewDesc.Texture3D.WSize = subresources.numArraySlices;
                viewDesc.Texture3D.MipSlice = subresources.baseMipLevel;
                break;
            default: {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                const char* dimension = Utils::TextureDimensionToString(texture->desc.dimension);
                ContextErrorf(texture->m_Context, "Texture %.*s has unsupported dimension for RTV: %s", int(debugName.size), debugName.data, dimension);
                return nullptr;
            }
            }

            const HRESULT res = texture->m_Context.device->CreateRenderTargetView(texture->resource, &viewDesc, &rtvPtr);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                ContextErrorf(texture->m_Context, "CreateRenderTargetView call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
            }
        }
        return rtvPtr;
    }

    ID3D11DepthStencilView* GetDSVForAttachment(Device* device, const FramebufferAttachment& attachment)
    {
        Texture* texture = attachment.texture;

        if (texture)
            return GetDSV(texture, attachment.subresources, attachment.isReadOnly);

        return nullptr;
    }

    ID3D11DepthStencilView* GetDSV(Texture* texture, TextureSubresourceSet subresources, bool isReadOnly)
    {
        subresources = Resolve(subresources, texture->desc, true);


        D3D11::ComPtr<ID3D11DepthStencilView>& dsvPtr = ViewCacheGet(texture->m_DepthStencilViews, TextureBindingKey(subresources, texture->desc.format, isReadOnly));
        if (dsvPtr == nullptr)
        {
            //we haven't seen texture one before
            D3D11_DEPTH_STENCIL_VIEW_DESC viewDesc;
            viewDesc.Format = getDxgiFormatMapping(texture->desc.format).rtvFormat;
            viewDesc.Flags = 0;

            if (isReadOnly)
            {
                viewDesc.Flags |= D3D11_DSV_READ_ONLY_DEPTH;
                if (viewDesc.Format == DXGI_FORMAT_D24_UNORM_S8_UINT || viewDesc.Format == DXGI_FORMAT_D32_FLOAT_S8X24_UINT)
                    viewDesc.Flags |= D3D11_DSV_READ_ONLY_STENCIL;
            }

            switch (texture->desc.dimension)  // NOLINT(clang-diagnostic-switch-enum)
            {
            case TextureDimension_Texture1D:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture1DArray:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE1DARRAY;
                viewDesc.Texture1DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture1DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture1DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2D:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2DArray:
            case TextureDimension_TextureCube:
            case TextureDimension_TextureCubeArray:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
                viewDesc.Texture2DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture2DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2DMS:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS;
                break;
            case TextureDimension_Texture2DMSArray:
                viewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY;
                viewDesc.Texture2DMSArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DMSArray.ArraySize = subresources.numArraySlices;
                break;
            default: {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                const char* dimension = Utils::TextureDimensionToString(texture->desc.dimension);
                ContextErrorf(texture->m_Context, "Texture %.*s has unsupported dimension for DSV: %s", int(debugName.size), debugName.data, dimension);
                return nullptr;
            }
            }

            const HRESULT res = texture->m_Context.device->CreateDepthStencilView(texture->resource, &viewDesc, &dsvPtr);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                ContextErrorf(texture->m_Context, "CreateDepthStencilView call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
            }
        }
        return dsvPtr;
    }

    ID3D11UnorderedAccessView* GetUAV(Texture* texture, Format format, TextureSubresourceSet subresources, TextureDimension dimension)
    {
        if (format == Format_UNKNOWN)
        {
            format = texture->desc.format;
        }

        if (dimension == TextureDimension_Unknown)
        {
            dimension = texture->desc.dimension;
        }

        subresources = Resolve(subresources, texture->desc, true);

        D3D11::ComPtr<ID3D11UnorderedAccessView>& uavPtr = ViewCacheGet(texture->m_UnorderedAccessViews, TextureBindingKey(subresources, format));
        if (uavPtr == nullptr)
        {
            D3D11_UNORDERED_ACCESS_VIEW_DESC viewDesc;
            viewDesc.Format = getDxgiFormatMapping(format).srvFormat;

            switch (dimension)  // NOLINT(clang-diagnostic-switch-enum)
            {
            case TextureDimension_Texture1D:
                viewDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture1DArray:
                viewDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE1DARRAY;
                viewDesc.Texture1DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture1DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture1DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2D:
                viewDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2D.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture2DArray:
            case TextureDimension_TextureCube:
            case TextureDimension_TextureCubeArray:
                viewDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2DARRAY;
                viewDesc.Texture2DArray.FirstArraySlice = subresources.baseArraySlice;
                viewDesc.Texture2DArray.ArraySize = subresources.numArraySlices;
                viewDesc.Texture2DArray.MipSlice = subresources.baseMipLevel;
                break;
            case TextureDimension_Texture3D:
                viewDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE3D;
                viewDesc.Texture3D.FirstWSlice = 0;
                viewDesc.Texture3D.WSize = texture->desc.depth;
                viewDesc.Texture3D.MipSlice = subresources.baseMipLevel;
                break;
            default: {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                const char* dimension = Utils::TextureDimensionToString(texture->desc.dimension);
                ContextErrorf(texture->m_Context, "Texture %.*s has unsupported dimension for UAV: %s", int(debugName.size), debugName.data, dimension);
                return nullptr;
            }
            }

            const HRESULT res = texture->m_Context.device->CreateUnorderedAccessView(texture->resource, &viewDesc, &uavPtr);
            if (FAILED(res))
            {
                const StringView debugName = Utils::DebugNameToString(texture->desc.debugName);
                ContextErrorf(texture->m_Context, "CreateUnorderedAccessView call failed for texture %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
            }
        }
        return uavPtr;
    }

    bool QueryMemoryRequirements(Texture*, MemoryRequirements&) { Utils::NotSupported(); return false; }
    const TextureDesc& GetDesc(Texture* object) { return object->desc; }
    const TextureDesc& GetDesc(StagingTexture* object) { return object->texture->desc; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11