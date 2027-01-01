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
    void GetBytecode(Shader* shader, const void** ppBytecode, size_t* pSize)
    {
        if (ppBytecode) *ppBytecode = shader->bytecode.data;
        if (pSize) *pSize = shader->bytecode.count;
    }
    
    const VertexAttributeDesc* GetAttributeDesc(InputLayout* inputLayout, uint32 index)
    {
        if (index < uint32(inputLayout->attributes.count))
            return &inputLayout->attributes[index];

        return nullptr;
    }

#if NVRHI_D3D11_WITH_NVAPI
    static bool convertCustomSemantics(uint32 numSemantics, const CustomSemantic* semantics, NV_CUSTOM_SEMANTIC* output)
    {
        for (uint32 i = 0; i < numSemantics; i++)
        {
            const CustomSemantic& src = semantics[i];
            NV_CUSTOM_SEMANTIC& dst = output[i];

            dst.version = NV_CUSTOM_SEMANTIC_VERSION;
            dst.RegisterMask = 0;
            dst.RegisterNum = 0;
            dst.RegisterSpecified = FALSE;
            dst.Reserved = 0;

            const char* name = src.name.empty() ? "" : src.name.data;
            strncpy_s(dst.NVCustomSemanticNameString, name, src.name.size);

            switch (src.type)
            {
            case CustomSemantic::XRight: 
                dst.NVCustomSemanticType = NV_X_RIGHT_SEMANTIC;
                break;

            case CustomSemantic::ViewportMask:
                dst.NVCustomSemanticType = NV_VIEWPORT_MASK_SEMANTIC;
                break;

            case CustomSemantic::Undefined:
                Utils::InvalidEnum();
                break;

            default:
                Utils::InvalidEnum();
                return false;
            }
        }

        return true;
    }
#endif

    static void createShaderFailed(const char* function, const HRESULT res, const ShaderDesc& d, const D3D11::Context& context)
    {
        const StringView debugName = Utils::DebugNameToString(d.debugName);
        ContextErrorf(context, "%s call failed for shader %.*s, HRESULT = 0x%08x", function, int(debugName.size), debugName.data, (unsigned)res);
    }

    ShaderHandle CreateShader(Device* device, const ShaderDesc& d, const void* binary, const size_t binarySize)
    {
        // Attach a RefCountPtr right away so that it's destroyed on an error exit
        // vertex bytecode, debugName and entryName follow the struct in the same heap block
        const size_t bytecodeSize = d.shaderType == ShaderType_Vertex ? binarySize : 0;
        const size_t size = sizeof(Shader) + bytecodeSize + d.debugName.size + 1 + d.entryName.size + 1;
        void* memory = operator new(size);
        Shader* shader = new (PlacementTag{}, memory) Shader();
        ShaderHandle handle = ShaderHandle::Create(shader);

        switch (d.shaderType)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case ShaderType_Vertex:
        {
            // Save the bytecode for potential input layout creation later
            shader->bytecode = Slice<char>((char*)(shader + 1), binarySize);
            memcpy(shader->bytecode.data, binary, binarySize);

            if (d.numCustomSemantics == 0)
            {
                const HRESULT res = device->m_Context.device->CreateVertexShader(binary, binarySize, nullptr, &shader->VS);
                if (FAILED(res))
                {
                    createShaderFailed("CreateVertexShader", res, d, device->m_Context);
                    return nullptr;
                }
            }
            else
            {
#if NVRHI_D3D11_WITH_NVAPI
                ArenaScope scratch(ScratchBegin());
                NV_CUSTOM_SEMANTIC* nvapiSemantics = PushArray<NV_CUSTOM_SEMANTIC>(scratch, d.numCustomSemantics);
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_VERTEX_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEVERTEXSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics;
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateVertexShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->VS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType_Hull:
        {
            if (d.numCustomSemantics == 0)
            {
                const HRESULT res = device->m_Context.device->CreateHullShader(binary, binarySize, nullptr, &shader->HS);
                if (FAILED(res))
                {
                    createShaderFailed("CreateHullShader", res, d, device->m_Context);
                    return nullptr;
                }
            }
            else
            {
#if NVRHI_D3D11_WITH_NVAPI
                ArenaScope scratch(ScratchBegin());
                NV_CUSTOM_SEMANTIC* nvapiSemantics = PushArray<NV_CUSTOM_SEMANTIC>(scratch, d.numCustomSemantics);
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_HULL_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEHULLSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics;
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateHullShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->HS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType_Domain:
        {
            if (d.numCustomSemantics == 0)
            {
                const HRESULT res = device->m_Context.device->CreateDomainShader(binary, binarySize, nullptr, &shader->DS);
                if (FAILED(res))
                {
                    createShaderFailed("CreateDomainShader", res, d, device->m_Context);
                    return nullptr;
                }
            }
            else
            {
#if NVRHI_D3D11_WITH_NVAPI
                ArenaScope scratch(ScratchBegin());
                NV_CUSTOM_SEMANTIC* nvapiSemantics = PushArray<NV_CUSTOM_SEMANTIC>(scratch, d.numCustomSemantics);
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_DOMAIN_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEDOMAINSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics;
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateDomainShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->DS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType_Geometry:
        {
            if (d.numCustomSemantics == 0 && uint32(d.fastGSFlags) == 0 && d.pCoordinateSwizzling == nullptr)
            {
                const HRESULT res = device->m_Context.device->CreateGeometryShader(binary, binarySize, nullptr, &shader->GS);
                if (FAILED(res))
                {
                    createShaderFailed("CreateGeometryShader", res, d, device->m_Context);
                    return nullptr;
                }
            }
            else
            {
#if NVRHI_D3D11_WITH_NVAPI           
                ArenaScope scratch(ScratchBegin());
                NV_CUSTOM_SEMANTIC* nvapiSemantics = PushArray<NV_CUSTOM_SEMANTIC>(scratch, d.numCustomSemantics);
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_GEOMETRY_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEGEOMETRYSHADEREX_2_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics;
                Args.UseCoordinateSwizzle = d.pCoordinateSwizzling != nullptr;
                Args.pCoordinateSwizzling = d.pCoordinateSwizzling;
                Args.ForceFastGS = (d.fastGSFlags & FastGeometryShaderFlags::ForceFastGS) != 0;
                Args.UseViewportMask = (d.fastGSFlags & FastGeometryShaderFlags::UseViewportMask) != 0;
                Args.OffsetRtIndexByVpIndex = (d.fastGSFlags & FastGeometryShaderFlags::OffsetTargetIndexByViewportIndex) != 0;
                Args.DontUseViewportOrder = (d.fastGSFlags & FastGeometryShaderFlags::StrictApiOrder) != 0;
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateGeometryShaderEx_2(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->GS) != NVAPI_OK)
                    return nullptr;
#else
                 return nullptr;
#endif
            }
        }
        break;
        case ShaderType_Pixel:
        {
            if (d.hlslExtensionsUAV >= 0)
            {
#if NVRHI_D3D11_WITH_NVAPI
                if (NvAPI_D3D11_SetNvShaderExtnSlot(device->m_Context.device, d.hlslExtensionsUAV) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }

            const HRESULT res = device->m_Context.device->CreatePixelShader(binary, binarySize, nullptr, &shader->PS);
            if (FAILED(res))
            {
                createShaderFailed("CreatePixelShader", res, d, device->m_Context);
                return nullptr;
            }

#if NVRHI_D3D11_WITH_NVAPI
            if (d.hlslExtensionsUAV >= 0)
            {
                NvAPI_D3D11_SetNvShaderExtnSlot(device->m_Context.device, ~0u);
            }
#endif
        }
        break;
        case ShaderType_Compute:
        {
            if (d.hlslExtensionsUAV >= 0)
            {
#if NVRHI_D3D11_WITH_NVAPI
                if (NvAPI_D3D11_SetNvShaderExtnSlot(device->m_Context.device, d.hlslExtensionsUAV) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }

            const HRESULT res = device->m_Context.device->CreateComputeShader(binary, binarySize, nullptr, &shader->CS);
            if (FAILED(res))
            {
                createShaderFailed("CreateComputeShader", res, d, device->m_Context);
                return nullptr;
            }

#if NVRHI_D3D11_WITH_NVAPI
            if (d.hlslExtensionsUAV >= 0)
            {
                NvAPI_D3D11_SetNvShaderExtnSlot(device->m_Context.device, ~0u);
            }
#endif
        }
        break;

        default:
            ContextError(device->m_Context, "Unsupported shaderType provided to createShader");
            return nullptr;
        }

        char* strings = (char*)(shader + 1) + bytecodeSize;
        shader->desc = d;
        shader->desc.debugName = D3D11::CopyString(strings, d.debugName);
        shader->desc.entryName = D3D11::CopyString(strings, d.entryName);
        return handle;
    }
    
    ShaderHandle CreateShaderSpecialization(Device* device, Shader*, const ShaderSpecialization*, uint32)
    {
        Utils::NotSupported();
        return nullptr;
    }

    InputLayoutHandle CreateInputLayout(Device* device, const VertexAttributeDesc* d, uint32 attributeCount, Shader* vertexShader)
    {
        if (vertexShader == nullptr)
        {
            ContextError(device->m_Context, "No vertex shader provided to createInputLayout");
            return nullptr;
        }

        if (vertexShader->desc.shaderType != ShaderType_Vertex)
        {
            ContextError(device->m_Context, "A non-vertex shader provided to createInputLayout");
            return nullptr;
        }

        // the attributes and their names follow the struct in the same heap block
        size_t size = sizeof(InputLayout) + attributeCount * sizeof(VertexAttributeDesc);
        for (uint32 i = 0; i < attributeCount; i++)
            size += d[i].name.size + 1;

        void* memory = operator new(size);
        InputLayout* inputLayout = new (PlacementTag{}, memory) InputLayout();
        VertexAttributeDesc* attributes = (VertexAttributeDesc*)(inputLayout + 1);
        inputLayout->attributes = Slice<VertexAttributeDesc>(attributes, attributeCount);
        char* strings = (char*)(attributes + attributeCount);

        StaticArray<D3D11_INPUT_ELEMENT_DESC, c_MaxVertexAttributes> elementDesc;
        for (uint32 i = 0; i < attributeCount; i++)
        {
            inputLayout->attributes[i] = d[i];
            inputLayout->attributes[i].name = D3D11::CopyString(strings, d[i].name);

            ASSERT(d[i].arraySize > 0);

            const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(d[i].format);
            const FormatInfo& formatInfo = GetFormatInfo(d[i].format);

            for (uint32 semanticIndex = 0; semanticIndex < d[i].arraySize; semanticIndex++)
            {
                D3D11_INPUT_ELEMENT_DESC desc;

                desc.SemanticName = inputLayout->attributes[i].name.data;
                desc.SemanticIndex = semanticIndex;
                desc.Format = formatMapping.srvFormat;
                desc.InputSlot = d[i].bufferIndex;
                desc.AlignedByteOffset = d[i].offset + semanticIndex * formatInfo.bytesPerBlock;
                desc.InputSlotClass = d[i].isInstanced ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA;
                desc.InstanceDataStepRate = d[i].isInstanced ? 1 : 0;

                ArrayPush(elementDesc, desc);
            }
        }

        const HRESULT res = device->m_Context.device->CreateInputLayout(elementDesc.data, uint32(elementDesc.size), vertexShader->bytecode.data, vertexShader->bytecode.count, &inputLayout->layout);
        if (FAILED(res))
        {
            const StringView debugName = Utils::DebugNameToString(vertexShader->desc.debugName);
            ContextErrorf(device->m_Context, "CreateInputLayout call failed for shader %.*s, HRESULT = 0x%08x", int(debugName.size), debugName.data, (unsigned)res);
        }

        for(uint32 i = 0; i < attributeCount; i++)
        {
            const auto index = d[i].bufferIndex;

            ASSERT(index < c_MaxVertexAttributes);
            if (index >= c_MaxVertexAttributes)
                continue;

            uint32& stride = inputLayout->elementStrides[index];
            ASSERT(stride == 0 || stride == d[i].elementStride);
            stride = d[i].elementStride;
        }

        return InputLayoutHandle::Create(inputLayout);
    }

    const ShaderDesc& GetDesc(Shader* object) { return object->desc; }
    const SamplerDesc& GetDesc(Sampler* object) { return object->desc; }
    uint32 GetNumAttributes(InputLayout* inputLayout) { return uint32(inputLayout->attributes.count); }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11