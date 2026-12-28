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
    void getBytecode(Shader* shader, const void** ppBytecode, size_t* pSize)
    {
        if (ppBytecode) *ppBytecode = shader->bytecode.data();
        if (pSize) *pSize = shader->bytecode.size();
    }
    
    const VertexAttributeDesc* getAttributeDesc(InputLayout* inputLayout, uint32 index)
    {
        if (index < uint32(inputLayout->attributes.size()))
            return &inputLayout->attributes[index];

        return nullptr;
    }

#if NVRHI_D3D11_WITH_NVAPI
    static bool convertCustomSemantics(uint32 numSemantics, const CustomSemantic* semantics, Array<NV_CUSTOM_SEMANTIC>& output)
    {
        output.resize(numSemantics);
        for (uint32 i = 0; i < numSemantics; i++)
        {
            const CustomSemantic& src = semantics[i];
            NV_CUSTOM_SEMANTIC& dst = output[i];

            dst.version = NV_CUSTOM_SEMANTIC_VERSION;
            dst.RegisterMask = 0;
            dst.RegisterNum = 0;
            dst.RegisterSpecified = FALSE;
            dst.Reserved = 0;

            strncpy_s(dst.NVCustomSemanticNameString, src.name.c_str(), src.name.size());

            switch (src.type)
            {
            case CustomSemantic::XRight: 
                dst.NVCustomSemanticType = NV_X_RIGHT_SEMANTIC;
                break;

            case CustomSemantic::ViewportMask:
                dst.NVCustomSemanticType = NV_VIEWPORT_MASK_SEMANTIC;
                break;

            case CustomSemantic::Undefined:
                utils::InvalidEnum();
                break;

            default:
                utils::InvalidEnum();
                return false;
            }
        }

        return true;
    }
#endif

    static void createShaderFailed(const char* function, const HRESULT res, const ShaderDesc& d, const d3d11::Context& context)
    {
        context.error(formatString("%s call failed for shader %s, HRESULT = 0x%08x", function, utils::DebugNameToString(d.debugName), (unsigned)res));
    }

    ShaderHandle createShader(Device* device, const ShaderDesc& d, const void* binary, const size_t binarySize)
    {
        // Attach a RefCountPtr right away so that it's destroyed on an error exit
        ShaderHandle handle = ShaderHandle::Create(new Shader());
        Shader* shader = handle.Get();

        switch (d.shaderType)  // NOLINT(clang-diagnostic-switch-enum)
        {
        case ShaderType::Vertex:
        {
            // Save the bytecode for potential input layout creation later
            shader->bytecode.resize(binarySize);
            memcpy(shader->bytecode.data(), binary, binarySize);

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
                Array<NV_CUSTOM_SEMANTIC> nvapiSemantics;
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_VERTEX_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEVERTEXSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics.data();
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateVertexShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->VS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType::Hull:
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
                Array<NV_CUSTOM_SEMANTIC> nvapiSemantics;
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_HULL_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEHULLSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics.data();
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateHullShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->HS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType::Domain:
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
                Array<NV_CUSTOM_SEMANTIC> nvapiSemantics;
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_DOMAIN_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEDOMAINSHADEREX_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics.data();
                Args.UseSpecificShaderExt = d.useSpecificShaderExt;

                if (NvAPI_D3D11_CreateDomainShaderEx(device->m_Context.device, binary, binarySize, nullptr, &Args, &shader->DS) != NVAPI_OK)
                    return nullptr;
#else
                return nullptr;
#endif
            }
        }
        break;
        case ShaderType::Geometry:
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
                Array<NV_CUSTOM_SEMANTIC> nvapiSemantics;
                convertCustomSemantics(d.numCustomSemantics, d.pCustomSemantics, nvapiSemantics);

                NvAPI_D3D11_CREATE_GEOMETRY_SHADER_EX Args = {};
                Args.version = NVAPI_D3D11_CREATEGEOMETRYSHADEREX_2_VERSION;
                Args.NumCustomSemantics = d.numCustomSemantics;
                Args.pCustomSemantics = nvapiSemantics.data();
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
        case ShaderType::Pixel:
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
        case ShaderType::Compute:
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
            device->m_Context.error("Unsupported shaderType provided to createShader");
            return nullptr;
        }

        shader->desc = d;
        return handle;
    }
    
    ShaderHandle createShaderSpecialization(Device* device, Shader*, const ShaderSpecialization*, uint32)
    {
        utils::NotSupported();
        return nullptr;
    }

    InputLayoutHandle createInputLayout(Device* device, const VertexAttributeDesc* d, uint32 attributeCount, Shader* vertexShader)
    {
        if (vertexShader == nullptr)
        {
            device->m_Context.error("No vertex shader provided to createInputLayout");
            return nullptr;
        }

        if (vertexShader->desc.shaderType != ShaderType::Vertex)
        {
            device->m_Context.error("A non-vertex shader provided to createInputLayout");
            return nullptr;
        }

        InputLayout *inputLayout = new InputLayout();

        inputLayout->attributes.resize(attributeCount);

        StaticArray<D3D11_INPUT_ELEMENT_DESC, c_MaxVertexAttributes> elementDesc;
        for (uint32 i = 0; i < attributeCount; i++)
        {
            inputLayout->attributes[i] = d[i];

            ASSERT(d[i].arraySize > 0);

            const DxgiFormatMapping& formatMapping = getDxgiFormatMapping(d[i].format);
            const FormatInfo& formatInfo = getFormatInfo(d[i].format);

            for (uint32 semanticIndex = 0; semanticIndex < d[i].arraySize; semanticIndex++)
            {
                D3D11_INPUT_ELEMENT_DESC desc;

                desc.SemanticName = d[i].name.c_str();
                desc.SemanticIndex = semanticIndex;
                desc.Format = formatMapping.srvFormat;
                desc.InputSlot = d[i].bufferIndex;
                desc.AlignedByteOffset = d[i].offset + semanticIndex * formatInfo.bytesPerBlock;
                desc.InputSlotClass = d[i].isInstanced ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA;
                desc.InstanceDataStepRate = d[i].isInstanced ? 1 : 0;

                elementDesc.push_back(desc);
            }
        }

        const HRESULT res = device->m_Context.device->CreateInputLayout(elementDesc.data(), uint32(elementDesc.size()), vertexShader->bytecode.data(), vertexShader->bytecode.size(), &inputLayout->layout);
        if (FAILED(res))
        {
            device->m_Context.error(formatString("CreateInputLayout call failed for shader %s, HRESULT = 0x%08x", utils::DebugNameToString(vertexShader->desc.debugName), (unsigned)res));
        }

        for(uint32 i = 0; i < attributeCount; i++)
        {
            const auto index = d[i].bufferIndex;

            if (inputLayout->elementStrides.find(index) == inputLayout->elementStrides.end())
            {
                inputLayout->elementStrides[index] = d[i].elementStride;
            } else {
                ASSERT(inputLayout->elementStrides[index] == d[i].elementStride);
            }
        }

        return InputLayoutHandle::Create(inputLayout);
    }

    const ShaderDesc& getDesc(Shader* object) { return object->desc; }
    const SamplerDesc& getDesc(Sampler* object) { return object->desc; }
    uint32 getNumAttributes(InputLayout* inputLayout) { return uint32(inputLayout->attributes.size()); }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11