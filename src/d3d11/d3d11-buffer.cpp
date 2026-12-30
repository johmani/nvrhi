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

#include <nvrhi/common/misc.h>
#include <nvrhi/utils.h>

namespace nvrhi
{

    Object getNativeObject(Buffer* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::D3D11_Resource:
        case ObjectTypes::D3D11_Buffer:
            return Object(object->resource.Get());
        case ObjectTypes::SharedHandle:
            return Object(object->sharedHandle);
        default:
            return nullptr;
        }
    }

    BufferHandle createBuffer(Device* device, const BufferDesc& d)
    {
        ASSERT(d.byteSize <= c_MaxUint32);

        D3D11_BUFFER_DESC desc11 = {};
        desc11.ByteWidth = (UINT)d.byteSize;

        // These don't map exactly, but it should be generally correct
        switch(d.cpuAccess)
        {
            case CpuAccessMode::None:
                desc11.Usage = D3D11_USAGE_DEFAULT;
                desc11.CPUAccessFlags = 0;
                break;

            case CpuAccessMode::Read:
                desc11.Usage = D3D11_USAGE_STAGING;
                desc11.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                break;

            case CpuAccessMode::Write:
                desc11.Usage = D3D11_USAGE_DYNAMIC;
                desc11.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                break;
        }

        if (d.isConstantBuffer)
        {
            desc11.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            desc11.ByteWidth = align(desc11.ByteWidth, 16u);
        }
        else 
        {
            desc11.BindFlags = 0;

            if (desc11.Usage != D3D11_USAGE_STAGING)
                desc11.BindFlags |= D3D11_BIND_SHADER_RESOURCE;
            
            if (d.canHaveUAVs)
                desc11.BindFlags |= D3D11_BIND_UNORDERED_ACCESS;

            if (d.isIndexBuffer)
                desc11.BindFlags |= D3D11_BIND_INDEX_BUFFER;

            if (d.isVertexBuffer)
                desc11.BindFlags |= D3D11_BIND_VERTEX_BUFFER;
        }

        desc11.MiscFlags = 0;
        if (d.isDrawIndirectArgs)
            desc11.MiscFlags |= D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;

        if (d.structStride != 0)
            desc11.MiscFlags |= D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;

        if (d.canHaveRawViews)
            desc11.MiscFlags |= D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;

        desc11.StructureByteStride = (UINT)d.structStride;

        bool isShared = false;
        if ((d.sharedResourceFlags & SharedResourceFlags::Shared_NTHandle) != 0) {
            desc11.MiscFlags |= D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
            isShared = true;
        }
        else if ((d.sharedResourceFlags & SharedResourceFlags::Shared) != 0) {
            desc11.MiscFlags |= D3D11_RESOURCE_MISC_SHARED;
            isShared = true;
        }

        d3d11::ComPtr<ID3D11Buffer> newBuffer;
        const HRESULT res = device->m_Context.device->CreateBuffer(&desc11, nullptr, &newBuffer);
        if (FAILED(res))
        {
            const StringView debugName = utils::DebugNameToString(d.debugName);
            device->m_Context.errorf("CreataeBuffer call failed for buffer %.*s, HRESULT = 0x%08x", int(debugName.size()), debugName.data(), (unsigned)res);
            return nullptr;
        }

        HANDLE sharedHandle = nullptr;
        if (isShared)
        {
            d3d11::ComPtr<IDXGIResource1> pDxgiResource1;
            if (SUCCEEDED(newBuffer->QueryInterface(IID_PPV_ARGS(&pDxgiResource1))))
                pDxgiResource1->GetSharedHandle(&sharedHandle);
        }

        if (!d.debugName.empty())
            d3d11::SetDebugName(newBuffer, d.debugName);

        Buffer* buffer = NewNamedResource<Buffer>(device->m_Context, d);
        buffer->resource = newBuffer;
        buffer->sharedHandle = sharedHandle;
        return BufferHandle::Create(buffer);
    }

    void writeBuffer(CommandList* commandList, Buffer* buffer, const void* data, size_t dataSize, uint64 destOffsetBytes)
    {
        ASSERT(destOffsetBytes + dataSize <= c_MaxUint32);

        if (buffer->desc.cpuAccess == CpuAccessMode::Write)
        {
            // we can map if it it's D3D11_USAGE_DYNAMIC, but not UpdateSubresource
            D3D11_MAPPED_SUBRESOURCE mappedData;
            D3D11_MAP mapType = D3D11_MAP_WRITE_DISCARD;
            if (destOffsetBytes > 0 || dataSize + destOffsetBytes < buffer->desc.byteSize)
                mapType = D3D11_MAP_WRITE;

            const HRESULT res = commandList->m_Context.immediateContext->Map(buffer->resource, 0, mapType, 0, &mappedData);
            if (FAILED(res))
            {
                const StringView debugName = utils::DebugNameToString(buffer->desc.debugName);
                commandList->m_Context.errorf("Map call failed for buffer %.*s, HRESULT = 0x%08x", int(debugName.size()), debugName.data(), (unsigned)res);
                return;
            }

            memcpy((char*)mappedData.pData + destOffsetBytes, data, dataSize);
            commandList->m_Context.immediateContext->Unmap(buffer->resource, 0);
        }
        else
        {
            D3D11_BOX box = { UINT(destOffsetBytes), 0, 0, UINT(destOffsetBytes + dataSize), 1, 1 };
            bool useBox = destOffsetBytes > 0 || dataSize < buffer->desc.byteSize;

            commandList->m_Context.immediateContext->UpdateSubresource(buffer->resource, 0, useBox ? &box : nullptr, data, (UINT)dataSize, 0);
        }
    }

    void clearBufferUInt(CommandList* commandList, Buffer* buffer, uint32 clearValue)
    {
        const BufferDesc& bufferDesc = getDesc(buffer);
        ResourceType viewType = bufferDesc.structStride != 0
            ? ResourceType::StructuredBuffer_UAV
            : (bufferDesc.canHaveRawViews && bufferDesc.format == Format::UNKNOWN)
                ? ResourceType::RawBuffer_UAV
                : ResourceType::TypedBuffer_UAV;
        ID3D11UnorderedAccessView* uav = buffer->getUAV(Format::UNKNOWN, EntireBuffer, viewType);

        UINT clearValues[4] = { clearValue, clearValue, clearValue, clearValue };
        commandList->m_Context.immediateContext->ClearUnorderedAccessViewUint(uav, clearValues);
    }

    void copyBuffer(CommandList* commandList, Buffer* dest, uint64 destOffsetBytes, Buffer* src, uint64 srcOffsetBytes, uint64 dataSizeBytes)
    {
        ASSERT(destOffsetBytes + dataSizeBytes <= c_MaxUint32);
        ASSERT(srcOffsetBytes + dataSizeBytes <= c_MaxUint32);

        //Do a 1D copy
        D3D11_BOX srcBox;
        srcBox.left = (UINT)srcOffsetBytes;
        srcBox.right = (UINT)(srcOffsetBytes + dataSizeBytes);
        srcBox.bottom = 1;
        srcBox.top = 0;
        srcBox.front = 0;
        srcBox.back = 1;
        commandList->m_Context.immediateContext->CopySubresourceRegion(dest->resource, 0, (UINT)destOffsetBytes, 0, 0, src->resource, 0, &srcBox);
    }
    
    void * mapBuffer(Device* device, Buffer* buffer, CpuAccessMode flags)
    {
        D3D11_MAP mapType;
        switch(flags)  // NOLINT(clang-diagnostic-switch-enum)
        {
            case CpuAccessMode::Read:
                ASSERT(buffer->desc.cpuAccess == CpuAccessMode::Read);
                mapType = D3D11_MAP_READ;
                break;

            case CpuAccessMode::Write:
                ASSERT(buffer->desc.cpuAccess == CpuAccessMode::Write);
                mapType = D3D11_MAP_WRITE_DISCARD;
                break;

            default:
                device->m_Context.error("Unsupported CpuAccessMode in mapBuffer");
                return nullptr;
        }

        D3D11_MAPPED_SUBRESOURCE res;
        if (SUCCEEDED(device->m_Context.immediateContext->Map(buffer->resource, 0, mapType, 0, &res)))
        {
            return res.pData;
        } else {
            return nullptr;
        }
    }

    void unmapBuffer(Device* device, Buffer* buffer)
    {
        device->m_Context.immediateContext->Unmap(buffer->resource, 0);
    }

    MemoryRequirements getBufferMemoryRequirements(Device* device, Buffer*)
    {
        utils::NotSupported();
        return MemoryRequirements();
    }

    bool bindBufferMemory(Device* device, Buffer*, Heap*, uint64)
    {
        utils::NotSupported();
        return false;
    }

    BufferHandle createHandleForNativeBuffer(Device* device, ObjectType objectType, Object _buffer, const BufferDesc& desc)
    {
        if (!_buffer.pointer)
            return nullptr;

        if (objectType != ObjectTypes::D3D11_Buffer)
            return nullptr;

        ID3D11Buffer* pBuffer = static_cast<ID3D11Buffer*>(_buffer.pointer);

        Buffer* buffer = NewNamedResource<Buffer>(device->m_Context, desc);
        buffer->resource = pBuffer;
        return BufferHandle::Create(buffer);
    }

    ID3D11ShaderResourceView* Buffer::getSRV(Format format, BufferRange range, ResourceType type)
    {
        if (format == Format::UNKNOWN)
        {
            format = desc.format;
        }

        range = range.resolve(desc);

        d3d11::ComPtr<ID3D11ShaderResourceView>& srv = m_ShaderResourceViews.Get(BufferBindingKey(range, format, type));
        if (srv)
            return srv;


        D3D11_SHADER_RESOURCE_VIEW_DESC desc11;
        desc11.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        desc11.BufferEx.Flags = 0;

        switch (type)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case ResourceType::StructuredBuffer_SRV:
            ASSERT(desc.structStride != 0);
            desc11.Format = DXGI_FORMAT_UNKNOWN;
            desc11.BufferEx.FirstElement = (UINT)(range.byteOffset / desc.structStride);
            desc11.BufferEx.NumElements = (UINT)(range.byteSize / desc.structStride);
            break;

        case ResourceType::RawBuffer_SRV:
            desc11.Format = DXGI_FORMAT_R32_TYPELESS;
            desc11.BufferEx.FirstElement = (UINT)(range.byteOffset / 4);
            desc11.BufferEx.NumElements = (UINT)(range.byteSize / 4);
            desc11.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
            break;

        case ResourceType::TypedBuffer_SRV:
        {
            ASSERT(format != Format::UNKNOWN);
            const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(format);
            const FormatInfo& formatInfo = getFormatInfo(format);

            desc11.Format = formatMapping.srvFormat;
            desc11.BufferEx.FirstElement = (UINT)(range.byteOffset / formatInfo.bytesPerBlock);
            desc11.BufferEx.NumElements = (UINT)(range.byteSize / formatInfo.bytesPerBlock);
            break;
        }

        default: 
            utils::InvalidEnum();
            return nullptr;
        }

        const HRESULT res = m_Context.device->CreateShaderResourceView(resource, &desc11, &srv);
        if (FAILED(res))
        {
            const StringView debugName = utils::DebugNameToString(desc.debugName);
            m_Context.errorf("CreateUnorderedAccessView call failed for buffer %.*s, HRESULT = 0x%08x", int(debugName.size()), debugName.data(), (unsigned)res);
        }

        return srv;
    }

    ID3D11UnorderedAccessView* Buffer::getUAV(Format format, BufferRange range, ResourceType type)
    {
        if (format == Format::UNKNOWN)
        {
            format = desc.format;
        }

        range = range.resolve(desc);

        d3d11::ComPtr<ID3D11UnorderedAccessView>& uav = m_UnorderedAccessViews.Get(BufferBindingKey(range, format, type));
        if (uav)
            return uav;
        
        D3D11_UNORDERED_ACCESS_VIEW_DESC desc11;
        desc11.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        desc11.Buffer.Flags = 0;

        switch (type)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case ResourceType::StructuredBuffer_UAV:
            ASSERT(desc.structStride != 0);
            desc11.Format = DXGI_FORMAT_UNKNOWN;
            desc11.Buffer.FirstElement = (UINT)(range.byteOffset / desc.structStride);
            desc11.Buffer.NumElements = (UINT)(range.byteSize / desc.structStride);
            break;

        case ResourceType::RawBuffer_UAV:
            desc11.Format = DXGI_FORMAT_R32_TYPELESS;
            desc11.Buffer.FirstElement = (UINT)(range.byteOffset / 4);
            desc11.Buffer.NumElements = (UINT)(range.byteSize / 4);
            desc11.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
            break;

        case ResourceType::TypedBuffer_UAV:
        {
            ASSERT(format != Format::UNKNOWN);
            const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(format);
            const FormatInfo& formatInfo = getFormatInfo(format);

            desc11.Format = formatMapping.srvFormat;
            desc11.Buffer.FirstElement = (UINT)(range.byteOffset / formatInfo.bytesPerBlock);
            desc11.Buffer.NumElements = (UINT)(range.byteSize / formatInfo.bytesPerBlock);
            break;
        }

        default:
            utils::InvalidEnum();
            return nullptr;
        }

        const HRESULT res = m_Context.device->CreateUnorderedAccessView(resource, &desc11, &uav);
        if (FAILED(res))
        {
            const StringView debugName = utils::DebugNameToString(desc.debugName);
            m_Context.errorf("CreateUnorderedAccessView call failed for buffer %.*s, HRESULT = 0x%08x", int(debugName.size()), debugName.data(), (unsigned)res);
        }

        return uav;
    }

    bool queryMemoryRequirements(Buffer*, MemoryRequirements&) { utils::NotSupported(); return false; }
    const BufferDesc& getDesc(Buffer* object) { return object->desc; }
    GpuVirtualAddress getGpuVirtualAddress(Buffer*) { utils::NotImplemented(); return 0; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11