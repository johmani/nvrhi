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



namespace RHI
{
static void addRefResource(const BindingSetItem& item)
{
    switch (item.type)
    {
    case ResourceType_Texture_SRV:
    case ResourceType_Texture_UAV:
        AddRef(static_cast<Texture*>(item.resourceHandle));
        break;
    case ResourceType_TypedBuffer_SRV:
    case ResourceType_TypedBuffer_UAV:
    case ResourceType_StructuredBuffer_SRV:
    case ResourceType_StructuredBuffer_UAV:
    case ResourceType_RawBuffer_SRV:
    case ResourceType_RawBuffer_UAV:
    case ResourceType_ConstantBuffer:
    case ResourceType_VolatileConstantBuffer:
        AddRef(static_cast<Buffer*>(item.resourceHandle));
        break;
    case ResourceType_Sampler:
        AddRef(static_cast<Sampler*>(item.resourceHandle));
        break;
    default:
        ASSERT(!"binding type without a D3D11 resource");
        break;
    }
}

static void releaseResource(const BindingSetItem& item)
{
    switch (item.type)
    {
    case ResourceType_Texture_SRV:
    case ResourceType_Texture_UAV:
        Release(static_cast<Texture*>(item.resourceHandle));
        break;
    case ResourceType_TypedBuffer_SRV:
    case ResourceType_TypedBuffer_UAV:
    case ResourceType_StructuredBuffer_SRV:
    case ResourceType_StructuredBuffer_UAV:
    case ResourceType_RawBuffer_SRV:
    case ResourceType_RawBuffer_UAV:
    case ResourceType_ConstantBuffer:
    case ResourceType_VolatileConstantBuffer:
        Release(static_cast<Buffer*>(item.resourceHandle));
        break;
    case ResourceType_Sampler:
        Release(static_cast<Sampler*>(item.resourceHandle));
        break;
    default:
        ASSERT(!"binding type without a D3D11 resource");
        break;
    }
}

BindingSet::~BindingSet()
{
    for (const BindingSetItem& item : resources)
        releaseResource(item);
}


BindingLayoutHandle CreateBindingLayout(Device* device, const BindingLayoutDesc& desc)
{
    // the bindings follow the struct in the same heap block
    void* memory = operator new(sizeof(BindingLayout) + desc.bindings.count * sizeof(BindingLayoutItem));
    BindingLayout* layout = new (PlacementTag{}, memory) BindingLayout();

    BindingLayoutItem* bindings = (BindingLayoutItem*)(layout + 1);
    for (size_t i = 0; i < desc.bindings.count; i++)
        bindings[i] = desc.bindings[i];

    layout->desc = desc;
    layout->desc.bindings = Slice<BindingLayoutItem>(bindings, desc.bindings.count);
    return BindingLayoutHandle::Create(layout);
}

BindingLayoutHandle CreateBindlessLayout(Device* device, const BindlessLayoutDesc&)
{
    return nullptr;
}

BindingSetHandle CreateBindingSet(Device* device, const BindingSetDesc& desc, BindingLayout* layout)
{
    // the bindings and then the referenced resources follow the struct in the same heap block
    void* memory = operator new(sizeof(BindingSet) + 2 * desc.bindings.count * sizeof(BindingSetItem));
    BindingSet* ret = new (PlacementTag{}, memory) BindingSet();

    BindingSetItem* bindings = (BindingSetItem*)(ret + 1);
    for (size_t i = 0; i < desc.bindings.count; i++)
        bindings[i] = desc.bindings[i];

    ret->desc = desc;
    ret->desc.bindings = Slice<BindingSetItem>(bindings, desc.bindings.count);
    ret->resources = Slice<BindingSetItem>(bindings + desc.bindings.count, 0);
    ret->layout = layout;
    ret->visibility = GetDesc(layout)->visibility;

    // See https://learn.microsoft.com/en-us/windows/win32/api/d3d11_1/nf-d3d11_1-id3d11devicecontext1-vssetconstantbuffers1 
    const uint32 sizeOfConstantInBytes = 16u;

    for (const BindingSetItem& binding : desc.bindings)
    {
        uint32 slot = binding.slot + binding.arrayElement;

        switch (binding.type)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case ResourceType_Texture_SRV:
        {
            const auto texture = static_cast<Texture*>(binding.resourceHandle);

            // D3D11_SHADER_RESOURCE_VIEW_DESC has no component-mapping field.
            ComponentMapping mapping = ResolveComponentMapping(binding.overrideComponentMapping, texture->desc.defaultComponentMapping);
            if (!ComponentMappingIsIdentity(mapping))
                Utils::NotSupported();

            ASSERT(ret->SRVs[slot] == nullptr);
            ret->SRVs[slot] = GetSRV(texture, binding.format, binding.subresources, binding.dimension);

            ret->minSRVSlot = min(ret->minSRVSlot, slot);
            ret->maxSRVSlot = max(ret->maxSRVSlot, slot);
        }

        break;

        case ResourceType_Texture_UAV:
        {
            const auto texture = static_cast<Texture*>(binding.resourceHandle);

            ret->UAVs[slot] = GetUAV(texture, binding.format, binding.subresources, binding.dimension);

            ret->minUAVSlot = min(ret->minUAVSlot, slot);
            ret->maxUAVSlot = max(ret->maxUAVSlot, slot);
        }

        break;

        case ResourceType_TypedBuffer_SRV:
        case ResourceType_StructuredBuffer_SRV:
        case ResourceType_RawBuffer_SRV:
        {
            const auto buffer = static_cast<Buffer*>(binding.resourceHandle);

            ASSERT(ret->SRVs[slot] == nullptr);
            ret->SRVs[slot] = GetSRV(buffer, binding.format, binding.range, binding.type);

            ret->minSRVSlot = min(ret->minSRVSlot, slot);
            ret->maxSRVSlot = max(ret->maxSRVSlot, slot);
        }

        break;

        case ResourceType_TypedBuffer_UAV:
        case ResourceType_StructuredBuffer_UAV:
        case ResourceType_RawBuffer_UAV:
        {
            const auto buffer = static_cast<Buffer*>(binding.resourceHandle);
            ret->UAVs[slot] = GetUAV(buffer, binding.format, binding.range, binding.type);

            ret->minUAVSlot = min(ret->minUAVSlot, slot);
            ret->maxUAVSlot = max(ret->maxUAVSlot, slot);
        }

        break;

        // DX11 makes no distinction between regular and volatile CBs
        case ResourceType_ConstantBuffer:
        case ResourceType_VolatileConstantBuffer:
        {
            ASSERT(ret->constantBuffers[slot] == nullptr);

            const auto buffer = static_cast<Buffer*>(binding.resourceHandle);
            const BufferRange range = Resolve(binding.range, buffer->desc);

            ret->constantBuffers[slot] = buffer->resource.Get();

            // Calculate the offset and size of the CB range, in 16-byte constants.
            ret->constantBufferOffsets[slot] = (UINT)range.byteOffset / sizeOfConstantInBytes;
            ret->constantBufferCounts[slot] = Align((UINT)range.byteSize, c_ConstantBufferOffsetSizeAlignment) / sizeOfConstantInBytes;

            ret->minConstantBufferSlot = min(ret->minConstantBufferSlot, slot);
            ret->maxConstantBufferSlot = max(ret->maxConstantBufferSlot, slot);
        }

        break;

        case ResourceType_Sampler:
        {
            ASSERT(ret->samplers[slot] == nullptr);

            const auto sampler = static_cast<Sampler*>(binding.resourceHandle);
            ret->samplers[slot] = sampler->sampler.Get();

            ret->minSamplerSlot = min(ret->minSamplerSlot, slot);
            ret->maxSamplerSlot = max(ret->maxSamplerSlot, slot);
        }

        break;

        case ResourceType_PushConstants:
        {
            ret->constantBuffers[slot] = device->m_Context.pushConstantBuffer;
            // Set the offset and size of the CB range, in 16-byte constants, same as for constant buffers.
            ret->constantBufferOffsets[slot] = 0;
            ret->constantBufferCounts[slot] = Align(c_MaxPushConstantSize, c_ConstantBufferOffsetSizeAlignment) / sizeOfConstantInBytes;

            ret->minConstantBufferSlot = min(ret->minConstantBufferSlot, slot);
            ret->maxConstantBufferSlot = max(ret->maxConstantBufferSlot, slot);
        }

        break;

        default: {
            const char* type = Utils::ResourceTypeToString(binding.type);
            ContextErrorf(device->m_Context, "Unsupported resource binding type: %s", type);
            continue;
        }
        }

        if (binding.resourceHandle)
        {
            addRefResource(binding);
            ret->resources.data[ret->resources.count++] = binding;
        }
    }

    return BindingSetHandle::Create(ret);
}

DescriptorTableHandle CreateDescriptorTable(Device* device, BindingLayout*)
{
    return nullptr;
}

void ResizeDescriptorTable(Device* device, DescriptorTable*, uint32, bool)
{
    Utils::NotSupported();
}

bool WriteDescriptorTable(Device* device, DescriptorTable*, const BindingSetItem&)
{
    Utils::NotSupported();
    return false;
}

static ID3D11Buffer *NullCBs[D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT] = { nullptr };
static ID3D11ShaderResourceView *NullSRVs[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT] = { nullptr };
static ID3D11SamplerState *NullSamplers[D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT] = { nullptr };
static ID3D11UnorderedAccessView *NullUAVs[D3D11_PS_CS_UAV_REGISTER_COUNT] = { 0 };
static UINT NullUAVInitialCounts[D3D11_PS_CS_UAV_REGISTER_COUNT] = { 0 };

bool IsSupersetOf(const BindingSet& set, const BindingSet& other)
{
    return set.minSRVSlot <= other.minSRVSlot && set.maxSRVSlot >= other.maxSRVSlot
        && set.minUAVSlot <= other.minUAVSlot && set.maxUAVSlot >= other.maxUAVSlot
        && set.minSamplerSlot <= other.minSamplerSlot && set.maxSamplerSlot >= other.maxSamplerSlot
        && set.minConstantBufferSlot <= other.minConstantBufferSlot && set.maxConstantBufferSlot >= other.maxConstantBufferSlot;
}

#define D3D11_SET_ARRAY(method, min, max, array) \
        if ((max) >= (min)) \
            commandList->m_Context.immediateContext->method(min, ((max) - (min) + 1), &(array)[min])
#define D3D11_SET_ARRAY1(method, min, max, array, offsets, counts) \
        if ((max) >= (min)) \
            commandList->m_Context.immediateContext1->method(min, ((max) - (min) + 1), &(array)[min], &(offsets)[min], &(counts)[min])

void PrepareToBindGraphicsResourceSets(const CommandList* commandList,
    const BindingSetVector& resourceSets, 
    const StaticArray<BindingSetHandle, c_MaxBindingLayouts>* currentResourceSets,
    const GraphicsPipeline* currentPipeline,
    const GraphicsPipeline* newPipeline, 
    bool updateFramebuffer, 
    BindingSetVector& outSetsToBind)
{
    outSetsToBind = resourceSets;

    if (currentResourceSets)
    {
        ASSERT(currentPipeline);

        BindingSetVector setsToUnbind;
        
        for (const BindingSetHandle& bindingSet : *currentResourceSets)
        {
            ArrayPush(setsToUnbind, bindingSet);
        }

        if (currentPipeline->shaderMask == newPipeline->shaderMask)
        {
            for (uint32 i = 0; i < uint32(outSetsToBind.size); i++)
            {
                if (outSetsToBind[i])
                    for (uint32 j = 0; j < uint32(setsToUnbind.size); j++)
                    {
                        if (outSetsToBind[i] == setsToUnbind[j])
                        {
                            outSetsToBind[i] = nullptr;
                            setsToUnbind[j] = nullptr;
                            break;
                        }
                    }
            }

            if (!updateFramebuffer)
            {
                for (uint32 i = 0; i < uint32(outSetsToBind.size); i++)
                {
                    if (outSetsToBind[i])
                        for (uint32 j = 0; j < uint32(setsToUnbind.size); j++)
                        {
                            if (setsToUnbind[j] && IsSupersetOf(*outSetsToBind[i], *setsToUnbind[j]))
                            {
                                setsToUnbind[j] = nullptr;
                            }
                        }
                }
            }
        }

        for (BindingSet* set : setsToUnbind)
        {
            if (!set)
                continue;

            ShaderType stagesToUnbind = set->visibility & currentPipeline->shaderMask;

            if ((stagesToUnbind & ShaderType_Vertex) != 0)
            {
                D3D11_SET_ARRAY(VSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
                D3D11_SET_ARRAY(VSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
                D3D11_SET_ARRAY(VSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);
            }

            if ((stagesToUnbind & ShaderType_Hull) != 0)
            {
                D3D11_SET_ARRAY(HSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
                D3D11_SET_ARRAY(HSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
                D3D11_SET_ARRAY(HSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);
            }

            if ((stagesToUnbind & ShaderType_Domain) != 0)
            {
                D3D11_SET_ARRAY(DSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
                D3D11_SET_ARRAY(DSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
                D3D11_SET_ARRAY(DSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);
            }

            if ((stagesToUnbind & ShaderType_Geometry) != 0)
            {
                D3D11_SET_ARRAY(GSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
                D3D11_SET_ARRAY(GSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
                D3D11_SET_ARRAY(GSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);
            }

            if ((stagesToUnbind & ShaderType_Pixel) != 0)
            {
                D3D11_SET_ARRAY(PSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
                D3D11_SET_ARRAY(PSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
                D3D11_SET_ARRAY(PSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);
            }
        }
    }
}


void BindGraphicsResourceSets(const CommandList* commandList,
    const BindingSetVector& setsToBind,
    const GraphicsPipeline* pipeline)
{
    for (BindingSet* set : setsToBind)
    {
        if (!set)
            continue;

        ShaderType stagesToBind = set->visibility & pipeline->shaderMask;

        if ((stagesToBind & ShaderType_Vertex) != 0)
        {
            if (commandList->m_Context.immediateContext1)
            {
                D3D11_SET_ARRAY1(VSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
            }
            else
            {
                D3D11_SET_ARRAY(VSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
            }
            D3D11_SET_ARRAY(VSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
            D3D11_SET_ARRAY(VSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);
        }

        if ((stagesToBind & ShaderType_Hull) != 0)
        {
            if (commandList->m_Context.immediateContext1)
            {
                D3D11_SET_ARRAY1(HSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
            }
            else
            {
                D3D11_SET_ARRAY(HSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
            }
            D3D11_SET_ARRAY(HSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
            D3D11_SET_ARRAY(HSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);
        }

        if ((stagesToBind & ShaderType_Domain) != 0)
        {
            if (commandList->m_Context.immediateContext1)
            {
                D3D11_SET_ARRAY1(DSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
            }
            else
            {
                D3D11_SET_ARRAY(DSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
            }
            D3D11_SET_ARRAY(DSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
            D3D11_SET_ARRAY(DSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);
        }

        if ((stagesToBind & ShaderType_Geometry) != 0)
        {
            if (commandList->m_Context.immediateContext1)
            {
                D3D11_SET_ARRAY1(GSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
            }
            else
            {
                D3D11_SET_ARRAY(GSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
            }
            D3D11_SET_ARRAY(GSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
            D3D11_SET_ARRAY(GSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);
        }

        if ((stagesToBind & ShaderType_Pixel) != 0)
        {
            if (commandList->m_Context.immediateContext1)
            {
                D3D11_SET_ARRAY1(PSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
            }
            else
            {
                D3D11_SET_ARRAY(PSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
            }
            D3D11_SET_ARRAY(PSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
            D3D11_SET_ARRAY(PSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);
        }
    }
}

void BindComputeResourceSets(const CommandList* commandList,
    const BindingSetVector& resourceSets,
    const StaticArray<BindingSetHandle,c_MaxBindingLayouts>* currentResourceSets)
{
    BindingSetVector setsToBind = resourceSets;

    if (currentResourceSets)
    {
        BindingSetVector setsToUnbind;

        for (const BindingSetHandle& bindingSet : *currentResourceSets)
        {
            ArrayPush(setsToUnbind, bindingSet);
        }

        for (uint32 i = 0; i < uint32(setsToBind.size); i++)
        {
            if (setsToBind[i])
                for (uint32 j = 0; j < uint32(setsToUnbind.size); j++)
                {
                    if (setsToBind[i] == setsToUnbind[j])
                    {
                        setsToBind[i] = nullptr;
                        setsToUnbind[j] = nullptr;
                        break;
                    }
                }
        }
        
        for (uint32 i = 0; i < uint32(setsToBind.size); i++)
        {
            if (setsToBind[i])
                for (uint32 j = 0; j < uint32(setsToUnbind.size); j++)
                {
                    BindingSet* setToBind = setsToBind[i];
                    BindingSet* setToUnbind = setsToUnbind[j];

                    if (setToUnbind && IsSupersetOf(*setToBind, *setToUnbind) && setToUnbind->maxUAVSlot < setToUnbind->minUAVSlot)
                    {
                        setsToUnbind[j] = nullptr;
                    }
                }
        }

        for (BindingSet* set : setsToUnbind)
        {
            if (!set)
                continue;

            if ((set->visibility & ShaderType_Compute) == 0)
                continue;

            D3D11_SET_ARRAY(CSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, NullCBs);
            D3D11_SET_ARRAY(CSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, NullSRVs);
            D3D11_SET_ARRAY(CSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, NullSamplers);

            if (set->maxUAVSlot >= set->minUAVSlot)
            {
                commandList->m_Context.immediateContext->CSSetUnorderedAccessViews(set->minUAVSlot,
                    set->maxUAVSlot - set->minUAVSlot + 1,
                    NullUAVs,
                    NullUAVInitialCounts);
            }
        }
    }

    for (BindingSet* set : resourceSets)
    {
        if ((set->visibility & ShaderType_Compute) == 0)
            continue;

        if (commandList->m_Context.immediateContext1)
        {
            D3D11_SET_ARRAY1(CSSetConstantBuffers1, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers, set->constantBufferOffsets, set->constantBufferCounts);
        }
        else
        {
            D3D11_SET_ARRAY(CSSetConstantBuffers, set->minConstantBufferSlot, set->maxConstantBufferSlot, set->constantBuffers);
        }
        D3D11_SET_ARRAY(CSSetShaderResources, set->minSRVSlot, set->maxSRVSlot, set->SRVs);
        D3D11_SET_ARRAY(CSSetSamplers, set->minSamplerSlot, set->maxSamplerSlot, set->samplers);

        if (set->maxUAVSlot >= set->minUAVSlot)
        {
            commandList->m_Context.immediateContext->CSSetUnorderedAccessViews(set->minUAVSlot,
                set->maxUAVSlot - set->minUAVSlot + 1,
                &set->UAVs[set->minUAVSlot],
                NullUAVInitialCounts);
        }
    }
}

#undef D3D11_SET_ARRAY
#undef D3D11_SET_ARRAY1

    const BindingLayoutDesc* GetDesc(BindingLayout* object) { return &object->desc; }
    const BindlessLayoutDesc* GetBindlessDesc(BindingLayout*) { return nullptr; }
    const BindingSetDesc* GetDesc(BindingSet* object) { return &object->desc; }
    BindingLayout* GetLayout(BindingSet* object) { return object->layout; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
