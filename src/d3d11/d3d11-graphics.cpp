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

    FramebufferHandle CreateFramebuffer(Device* device, const FramebufferDesc& desc)
    {
        Framebuffer *ret = new Framebuffer();
        ret->desc = desc;
        ret->framebufferInfo = FramebufferInfoEx(desc);
        
        for(auto colorAttachment : desc.colorAttachments)
        {
            ASSERT(Valid(colorAttachment));
            ArrayPush(ret->RTVs, GetRTVForAttachment(device, colorAttachment));
        }

        if (Valid(desc.depthAttachment))
        {
            ret->DSV = GetDSVForAttachment(device, desc.depthAttachment);
        }

        return FramebufferHandle::Create(ret);
    }

    GraphicsPipelineHandle CreateGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, const FramebufferInfo& fbinfo)
    {
        const RenderState& renderState = desc.renderState;

        if (desc.renderState.singlePassStereo.enabled && !device->m_SinglePassStereoSupported)
        {
            ContextError(device->m_Context, "Single-pass stereo is not supported by this device");
            return nullptr;
        }

        GraphicsPipeline *pso = new GraphicsPipeline();
        pso->desc = desc;
        pso->framebufferInfo = fbinfo;

        pso->primitiveTopology = D3D11::convertPrimType(desc.primType, desc.patchControlPoints);
        pso->inputLayout = desc.inputLayout.Get();

        pso->pRS = GetRasterizerState(device, renderState.rasterState);
        pso->pBlendState = GetBlendState(device, renderState.blendState);
        pso->pDepthStencilState = GetDepthStencilState(device, renderState.depthStencilState);
        pso->requiresBlendFactor = UsesConstantColor(renderState.blendState, uint32(pso->framebufferInfo.colorFormats.size));
        
        pso->shaderMask = ShaderType_None;

        if (desc.VS) { pso->pVS = desc.VS->VS; pso->shaderMask = pso->shaderMask | ShaderType_Vertex; }
        if (desc.HS) { pso->pHS = desc.HS->HS; pso->shaderMask = pso->shaderMask | ShaderType_Hull; }
        if (desc.DS) { pso->pDS = desc.DS->DS; pso->shaderMask = pso->shaderMask | ShaderType_Domain; }
        if (desc.GS) { pso->pGS = desc.GS->GS; pso->shaderMask = pso->shaderMask | ShaderType_Geometry; }
        if (desc.PS) { pso->pPS = desc.PS->PS; pso->shaderMask = pso->shaderMask | ShaderType_Pixel; }

        // Set a flag if the PS has any UAV bindings in the layout
        for (auto& layout : desc.bindingLayouts)
        {
            if ((layout->desc.visibility & ShaderType_Pixel) == 0)
                continue;

            for (const auto& item : layout->desc.bindings)
            {
                if (item.type == ResourceType_TypedBuffer_UAV || item.type == ResourceType_Texture_UAV || item.type == ResourceType_StructuredBuffer_UAV)
                {
                    pso->pixelShaderHasUAVs = true;
                    break;
                }
            }

            if (pso->pixelShaderHasUAVs)
                break;
        }
        
        return GraphicsPipelineHandle::Create(pso);
    }

    GraphicsPipelineHandle createGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, Framebuffer* fb)
    {
        if (!fb)
            return nullptr;
            
        const FramebufferInfoEx& framebufferInfo = GetFramebufferInfo(fb);
        return CreateGraphicsPipeline(device, desc, framebufferInfo);
    }

    void BindGraphicsPipeline(const CommandList* commandList, const GraphicsPipeline* pso)
    {
        commandList->m_Context.immediateContext->IASetPrimitiveTopology(pso->primitiveTopology);
        commandList->m_Context.immediateContext->IASetInputLayout(pso->inputLayout ? pso->inputLayout->layout : nullptr);

        commandList->m_Context.immediateContext->RSSetState(pso->pRS);

        commandList->m_Context.immediateContext->VSSetShader(pso->pVS, nullptr, 0);
        commandList->m_Context.immediateContext->HSSetShader(pso->pHS, nullptr, 0);
        commandList->m_Context.immediateContext->DSSetShader(pso->pDS, nullptr, 0);
        commandList->m_Context.immediateContext->GSSetShader(pso->pGS, nullptr, 0);
        commandList->m_Context.immediateContext->PSSetShader(pso->pPS, nullptr, 0);
    }

    static D3D11::DX11_ViewportState convertViewportState(const ViewportState& vpState)
    {
        D3D11::DX11_ViewportState ret;

        ret.numViewports = UINT(vpState.viewports.size);
        for (size_t rt = 0; rt < vpState.viewports.size; rt++)
        {
            ret.viewports[rt].TopLeftX = vpState.viewports[rt].minX;
            ret.viewports[rt].TopLeftY = vpState.viewports[rt].minY;
            ret.viewports[rt].Width = vpState.viewports[rt].maxX - vpState.viewports[rt].minX;
            ret.viewports[rt].Height = vpState.viewports[rt].maxY - vpState.viewports[rt].minY;
            ret.viewports[rt].MinDepth = vpState.viewports[rt].minZ;
            ret.viewports[rt].MaxDepth = vpState.viewports[rt].maxZ;
        }

        ret.numScissorRects = UINT(vpState.scissorRects.size);
        for(size_t rt = 0; rt < vpState.scissorRects.size; rt++)
        {
            ret.scissorRects[rt].left = (LONG)vpState.scissorRects[rt].minX;
            ret.scissorRects[rt].top = (LONG)vpState.scissorRects[rt].minY;
            ret.scissorRects[rt].right = (LONG)vpState.scissorRects[rt].maxX;
            ret.scissorRects[rt].bottom = (LONG)vpState.scissorRects[rt].maxY;
        }

        return ret;
    }

    void SetGraphicsState(CommandList* commandList, const GraphicsState& state)
    {
        GraphicsPipeline* pipeline = state.pipeline;
        Framebuffer* framebuffer = state.framebuffer;

        if (commandList->m_CurrentComputeStateValid)
        {
            // If the previous operation has been a Dispatch call, there is a possibility of RT/UAV/SRV hazards.
            // Unbind everything to be sure, and to avoid checking the binding sets against each other. 
            // This only happens on switches between compute and graphics modes.

            ClearState(commandList);
        }

        const bool updateFramebuffer = !commandList->m_CurrentGraphicsStateValid || commandList->m_CurrentFramebuffer != state.framebuffer;
        const bool updatePipeline = !commandList->m_CurrentGraphicsStateValid || commandList->m_CurrentGraphicsPipeline != state.pipeline;
        const bool updateBindings = updateFramebuffer || ArraysAreDifferent(commandList->m_CurrentBindings, state.bindings);

        const bool updateViewports = !commandList->m_CurrentGraphicsStateValid ||
            ArraysAreDifferent(commandList->m_CurrentViewports.viewports, state.viewport.viewports) ||
            ArraysAreDifferent(commandList->m_CurrentViewports.scissorRects, state.viewport.scissorRects);

        const bool updateBlendState = !commandList->m_CurrentGraphicsStateValid || 
            (pipeline->requiresBlendFactor && state.blendConstantColor != commandList->m_CurrentBlendConstantColor);
        const bool updateStencilRef = !commandList->m_CurrentGraphicsStateValid ||
            (pipeline->desc.renderState.depthStencilState.dynamicStencilRef && state.dynamicStencilRefValue != commandList->m_CurrentStencilRefValue);
            
        const bool updateIndexBuffer = !commandList->m_CurrentGraphicsStateValid || commandList->m_CurrentIndexBufferBinding != state.indexBuffer;
        const bool updateVertexBuffers = !commandList->m_CurrentGraphicsStateValid || ArraysAreDifferent(commandList->m_CurrentVertexBufferBindings, state.vertexBuffers);

        BindingSetVector setsToBind;
        if (updateBindings)
        {
            PrepareToBindGraphicsResourceSets(commandList, state.bindings, commandList->m_CurrentGraphicsStateValid ? &commandList->m_CurrentBindings : nullptr, commandList->m_CurrentGraphicsPipeline, state.pipeline, updateFramebuffer, setsToBind);
        }

        if (updateFramebuffer || commandList->m_CurrentGraphicsPipeline->pixelShaderHasUAVs != pipeline->pixelShaderHasUAVs)
        {
            StaticArray<ID3D11RenderTargetView*, c_MaxRenderTargets> RTVs;

            // Convert from RefCountPtr<T>[] to T[]
            for (const auto& RTV : framebuffer->RTVs)
                ArrayPush(RTVs, RTV.Get());

            if (pipeline->pixelShaderHasUAVs)
            {
                commandList->m_Context.immediateContext->OMSetRenderTargetsAndUnorderedAccessViews(
                    UINT(RTVs.size), RTVs.data,
                    framebuffer->DSV,
                    D3D11_KEEP_UNORDERED_ACCESS_VIEWS, 0, nullptr, nullptr);
            }
            else
            {
                commandList->m_Context.immediateContext->OMSetRenderTargets(
                    UINT(RTVs.size),RTVs.data,
                    framebuffer->DSV);
            }
        }

        if (updatePipeline)
        {
            BindGraphicsPipeline(commandList, pipeline);
        }

        if (updatePipeline || updateStencilRef)
        {
            commandList->m_CurrentStencilRefValue = pipeline->desc.renderState.depthStencilState.dynamicStencilRef
                ? state.dynamicStencilRefValue
                : pipeline->desc.renderState.depthStencilState.stencilRefValue;
            commandList->m_Context.immediateContext->OMSetDepthStencilState(pipeline->pDepthStencilState, commandList->m_CurrentStencilRefValue);
        }

        if (updatePipeline || updateBlendState)
        {
            float blendFactor[4]{ state.blendConstantColor.r, state.blendConstantColor.g, state.blendConstantColor.b, state.blendConstantColor.a };
            commandList->m_Context.immediateContext->OMSetBlendState(pipeline->pBlendState, blendFactor, D3D11_DEFAULT_SAMPLE_MASK);
        }

        if (updateBindings)
        {
            BindGraphicsResourceSets(commandList, setsToBind, state.pipeline);

            if (pipeline->pixelShaderHasUAVs)
            {
                ID3D11UnorderedAccessView* UAVs[D3D11_1_UAV_SLOT_COUNT] = {};
                static const UINT initialCounts[D3D11_1_UAV_SLOT_COUNT] = {};
                uint32 minUAVSlot = D3D11_1_UAV_SLOT_COUNT;
                uint32 maxUAVSlot = 0;
                for (auto bindingSet : state.bindings)
                {
                    if ((bindingSet->visibility & ShaderType_Pixel) == 0)
                        continue;

                    for (uint32 slot = bindingSet->minUAVSlot; slot <= bindingSet->maxUAVSlot; slot++)
                    {
                        UAVs[slot] = bindingSet->UAVs[slot];
                    }
                    minUAVSlot = min(minUAVSlot, bindingSet->minUAVSlot);
                    maxUAVSlot = max(maxUAVSlot, bindingSet->maxUAVSlot);
                }

                if(minUAVSlot <= maxUAVSlot)
                    commandList->m_Context.immediateContext->OMSetRenderTargetsAndUnorderedAccessViews(D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL, nullptr, nullptr, minUAVSlot, maxUAVSlot - minUAVSlot + 1, UAVs + minUAVSlot, initialCounts);
            }
        }

        if (updateViewports)
        {
            D3D11::DX11_ViewportState vpState = convertViewportState(state.viewport);

            if (vpState.numViewports)
            {
                commandList->m_Context.immediateContext->RSSetViewports(vpState.numViewports, vpState.viewports);
            }

            if (vpState.numScissorRects)
            {
                commandList->m_Context.immediateContext->RSSetScissorRects(vpState.numScissorRects, vpState.scissorRects);
            }
        }

#if NVRHI_D3D11_WITH_NVAPI
        bool updateSPS = commandList->m_CurrentSinglePassStereoState != pipeline->desc.renderState.singlePassStereo;

        if (updateSPS)
        {
            const SinglePassStereoState& spsState = pipeline->desc.renderState.singlePassStereo;

            NvAPI_Status Status = NvAPI_D3D_SetSinglePassStereoMode(commandList->m_Context.immediateContext, spsState.enabled ? 2 : 1, spsState.renderTargetIndexOffset, spsState.independentViewportMask);

            if (Status != NVAPI_OK)
            {
                ContextError(commandList->m_Context, "NvAPI_D3D_SetSinglePassStereoMode call failed");
            }

            commandList->m_CurrentSinglePassStereoState = spsState;
        }
#endif

        if (updateVertexBuffers)
        {
            ID3D11Buffer *pVertexBuffers[c_MaxVertexAttributes] = {};
            UINT pVertexBufferStrides[c_MaxVertexAttributes] = {};
            UINT pVertexBufferOffsets[c_MaxVertexAttributes] = {};
            uint32 maxVbIndex = 0;

            const auto *inputLayout = pipeline->inputLayout;
            for (size_t i = 0; i < state.vertexBuffers.size; i++)
            {
                const VertexBufferBinding& binding = state.vertexBuffers[i];

                // This is tested by the validation layer, skip invalid slots here if VL is not used.
                if (binding.slot >= c_MaxVertexAttributes)
                    continue;
                
                ASSERT(binding.offset <= c_MaxUint32);

                pVertexBuffers[binding.slot] = binding.buffer->resource;
                pVertexBufferStrides[binding.slot] = inputLayout->elementStrides[binding.slot];
                pVertexBufferOffsets[binding.slot] = UINT(binding.offset);
                maxVbIndex = max(maxVbIndex, binding.slot);
            }

            if (commandList->m_CurrentGraphicsStateValid)
            {
                for (const VertexBufferBinding& binding : commandList->m_CurrentVertexBufferBindings)
                {
                    if (binding.slot < c_MaxVertexAttributes)
                        maxVbIndex = max(maxVbIndex, binding.slot);
                }
            }

            commandList->m_Context.immediateContext->IASetVertexBuffers(0, maxVbIndex + 1,
                pVertexBuffers,
                pVertexBufferStrides,
                pVertexBufferOffsets);
        }

        if (updateIndexBuffer)
        {
            if (state.indexBuffer.buffer)
            {
                commandList->m_Context.immediateContext->IASetIndexBuffer(state.indexBuffer.buffer->resource,
                    getDxgiFormatMapping(state.indexBuffer.format).srvFormat,
                    state.indexBuffer.offset);
            }
            else
            {
                commandList->m_Context.immediateContext->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
            }
        }

        commandList->m_CurrentIndirectBuffer = state.indirectParams;

        commandList->m_CurrentGraphicsStateValid = true;
        if (updatePipeline || updateFramebuffer || updateBindings || updateViewports || updateVertexBuffers || updateIndexBuffer || updateBlendState)
        {
            commandList->m_CurrentGraphicsPipeline = state.pipeline;
            commandList->m_CurrentFramebuffer = state.framebuffer;
            commandList->m_CurrentViewports = state.viewport;
            commandList->m_CurrentBlendConstantColor = state.blendConstantColor;

            ArrayResize(commandList->m_CurrentBindings, state.bindings.size);
            for(size_t i = 0; i < state.bindings.size; i++)
            {
                commandList->m_CurrentBindings[i] = state.bindings[i];
            }

            commandList->m_CurrentVertexBufferBindings = state.vertexBuffers;
            commandList->m_CurrentIndexBufferBinding = state.indexBuffer;

            ArrayResize(commandList->m_CurrentVertexBuffers, state.vertexBuffers.size);
            for (size_t i = 0; i < state.vertexBuffers.size; i++)
            {
                commandList->m_CurrentVertexBuffers[i] = state.vertexBuffers[i].buffer;
            }
            commandList->m_CurrentIndexBuffer = state.indexBuffer.buffer;
        }
    }

    void Draw(CommandList* commandList, const DrawArguments& args)
    {
        commandList->m_Context.immediateContext->DrawInstanced(args.vertexCount, args.instanceCount, args.startVertexLocation, args.startInstanceLocation);
    }

    void DrawIndexed(CommandList* commandList, const DrawArguments& args)
    {
        commandList->m_Context.immediateContext->DrawIndexedInstanced(args.vertexCount, args.instanceCount, args.startIndexLocation, args.startVertexLocation, args.startInstanceLocation);
    }

    void DrawIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount)
    {
        Buffer* indirectParams = commandList->m_CurrentIndirectBuffer.Get();
        
        if (indirectParams) // validation layer will issue an error otherwise
        {
            // Simulate multi-command D3D12 ExecuteIndirect or Vulkan vkCmdDrawIndirect with a loop
            for (uint32 drawIndex = 0; drawIndex < drawCount; ++drawIndex)
            {
                commandList->m_Context.immediateContext->DrawInstancedIndirect(indirectParams->resource, offsetBytes);
                offsetBytes += sizeof(DrawIndirectArguments);
            }
        }
    }

    void DrawIndexedIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount)
    {
        Buffer* indirectParams = commandList->m_CurrentIndirectBuffer.Get();

        if (indirectParams)
        {
            // Simulate multi-command D3D12 ExecuteIndirect or Vulkan vkCmdDrawIndirect with a loop
            for (uint32 drawIndex = 0; drawIndex < drawCount; ++drawIndex)
            {
                commandList->m_Context.immediateContext->DrawIndexedInstancedIndirect(indirectParams->resource, offsetBytes);
                offsetBytes += sizeof(DrawIndexedIndirectArguments);
            }
        }
    }

    void DrawIndexedIndirectCount(CommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount)
    {
        (void)countOffsetBytes;
        // D3D11 doesn't support count buffers - fall back to default drawIndexedIndirect behavior
        DrawIndexedIndirect(commandList, paramOffsetBytes, maxDrawCount);
    }

    ID3D11BlendState* GetBlendState(Device* device, const BlendState& blendState)
    {
        size_t hash = 0;
        HashCombine(hash, blendState.alphaToCoverageEnable);

        for (const auto& target : blendState.targets)
        {
            HashCombine(hash, target.blendEnable);
            HashCombine(hash, target.srcBlend);
            HashCombine(hash, target.destBlend);
            HashCombine(hash, target.blendOp);
            HashCombine(hash, target.srcBlendAlpha);
            HashCombine(hash, target.destBlendAlpha);
            HashCombine(hash, target.blendOpAlpha);
            HashCombine(hash, target.colorWriteMask);
        }

        ID3D11BlendState** cached = MapFind(device->m_BlendStates, hash);
        if (cached)
            return *cached;

        ID3D11BlendState* d3dBlendState = nullptr;

        D3D11_BLEND_DESC desc11New;
        desc11New.AlphaToCoverageEnable = blendState.alphaToCoverageEnable ? TRUE : FALSE;
        //we always use device and set the states for each target explicitly
        desc11New.IndependentBlendEnable = TRUE;

        for (uint32 i = 0; i < c_MaxRenderTargets; i++)
        {
            const BlendState::RenderTarget& src = blendState.targets[i];
            D3D11_RENDER_TARGET_BLEND_DESC& dst = desc11New.RenderTarget[i];

            dst.BlendEnable = src.blendEnable ? TRUE : FALSE;
            dst.SrcBlend = D3D11::convertBlendValue(src.srcBlend);
            dst.DestBlend = D3D11::convertBlendValue(src.destBlend);
            dst.BlendOp = D3D11::convertBlendOp(src.blendOp);
            dst.SrcBlendAlpha = D3D11::convertBlendValue(src.srcBlendAlpha);
            dst.DestBlendAlpha = D3D11::convertBlendValue(src.destBlendAlpha);
            dst.BlendOpAlpha = D3D11::convertBlendOp(src.blendOpAlpha);
            dst.RenderTargetWriteMask = (UINT8)src.colorWriteMask;
        }

        const HRESULT res = device->m_Context.device->CreateBlendState(&desc11New, &d3dBlendState);
        if (FAILED(res))
        {
            ContextErrorf(device->m_Context, "CreateBlendState call failed, HRESULT = 0x%08x", (unsigned)res);
            return nullptr;
        }

        MapSet(device->m_CacheArena, device->m_BlendStates, hash, d3dBlendState);
        return d3dBlendState;
    }

    ID3D11DepthStencilState* GetDepthStencilState(Device* device, const DepthStencilState& depthState)
    {
        size_t hash = 0;
        HashCombine(hash, depthState.depthTestEnable);
        HashCombine(hash, depthState.depthWriteEnable);
        HashCombine(hash, depthState.depthFunc);
        HashCombine(hash, depthState.stencilEnable);
        HashCombine(hash, depthState.stencilReadMask);
        HashCombine(hash, depthState.stencilWriteMask);
        HashCombine(hash, depthState.frontFaceStencil.failOp);
        HashCombine(hash, depthState.frontFaceStencil.depthFailOp);
        HashCombine(hash, depthState.frontFaceStencil.passOp);
        HashCombine(hash, depthState.frontFaceStencil.stencilFunc);
        HashCombine(hash, depthState.backFaceStencil.failOp);
        HashCombine(hash, depthState.backFaceStencil.depthFailOp);
        HashCombine(hash, depthState.backFaceStencil.passOp);
        HashCombine(hash, depthState.backFaceStencil.stencilFunc);
        
        ID3D11DepthStencilState** cached = MapFind(device->m_DepthStencilStates, hash);
        if (cached)
            return *cached;

        ID3D11DepthStencilState* d3dDepthStencilState = nullptr;

        D3D11_DEPTH_STENCIL_DESC desc11New;
        desc11New.DepthEnable = depthState.depthTestEnable ? TRUE : FALSE;
        desc11New.DepthWriteMask = depthState.depthWriteEnable ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        desc11New.DepthFunc = D3D11::convertComparisonFunc(depthState.depthFunc);
        desc11New.StencilEnable = depthState.stencilEnable ? TRUE : FALSE;
        desc11New.StencilReadMask = (UINT8)depthState.stencilReadMask;
        desc11New.StencilWriteMask = (UINT8)depthState.stencilWriteMask;
        desc11New.FrontFace.StencilFailOp = D3D11::convertStencilOp(depthState.frontFaceStencil.failOp);
        desc11New.FrontFace.StencilDepthFailOp = D3D11::convertStencilOp(depthState.frontFaceStencil.depthFailOp);
        desc11New.FrontFace.StencilPassOp = D3D11::convertStencilOp(depthState.frontFaceStencil.passOp);
        desc11New.FrontFace.StencilFunc = D3D11::convertComparisonFunc(depthState.frontFaceStencil.stencilFunc);
        desc11New.BackFace.StencilFailOp = D3D11::convertStencilOp(depthState.backFaceStencil.failOp);
        desc11New.BackFace.StencilDepthFailOp = D3D11::convertStencilOp(depthState.backFaceStencil.depthFailOp);
        desc11New.BackFace.StencilPassOp = D3D11::convertStencilOp(depthState.backFaceStencil.passOp);
        desc11New.BackFace.StencilFunc = D3D11::convertComparisonFunc(depthState.backFaceStencil.stencilFunc);

        const HRESULT res = device->m_Context.device->CreateDepthStencilState(&desc11New, &d3dDepthStencilState);
        if (FAILED(res))
        {
            ContextErrorf(device->m_Context, "CreateDepthStencilState call failed, HRESULT = 0x%08x", (unsigned)res);
            return nullptr;
        }

        MapSet(device->m_CacheArena, device->m_DepthStencilStates, hash, d3dDepthStencilState);
        return d3dDepthStencilState;
    }

    ID3D11RasterizerState* GetRasterizerState(Device* device, const RasterState& rasterState)
    {
        size_t hash = 0;
        HashCombine(hash, rasterState.fillMode);
        HashCombine(hash, rasterState.cullMode);
        HashCombine(hash, rasterState.frontCounterClockwise);
        HashCombine(hash, rasterState.depthClipEnable);
        HashCombine(hash, rasterState.scissorEnable);
        HashCombine(hash, rasterState.multisampleEnable);
        HashCombine(hash, rasterState.antialiasedLineEnable);
        HashCombine(hash, rasterState.depthBias);
        HashCombine(hash, rasterState.depthBiasClamp);
        HashCombine(hash, rasterState.slopeScaledDepthBias);
        HashCombine(hash, rasterState.forcedSampleCount);
        HashCombine(hash, rasterState.programmableSamplePositionsEnable);
        HashCombine(hash, rasterState.conservativeRasterEnable);
        HashCombine(hash, rasterState.quadFillEnable);

        if (rasterState.programmableSamplePositionsEnable)
        {
            for (int i = 0; i < 16; i++)
            {
                HashCombine(hash, rasterState.samplePositionsX[i]);
                HashCombine(hash, rasterState.samplePositionsY[i]);
            }
        }

        ID3D11RasterizerState** cached = MapFind(device->m_RasterizerStates, hash);
        if (cached)
            return *cached;

        ID3D11RasterizerState* d3dRasterizerState = nullptr;

        D3D11_RASTERIZER_DESC desc11New;
        switch (rasterState.fillMode)
        {
        case RasterFillMode_Solid:
            desc11New.FillMode = D3D11_FILL_SOLID;
            break;
        case RasterFillMode_Wireframe:
            desc11New.FillMode = D3D11_FILL_WIREFRAME;
            break;
        default:
            Utils::InvalidEnum();
        }

        switch (rasterState.cullMode)
        {
        case RasterCullMode_Back:
            desc11New.CullMode = D3D11_CULL_BACK;
            break;
        case RasterCullMode_Front:
            desc11New.CullMode = D3D11_CULL_FRONT;
            break;
        case RasterCullMode_None:
            desc11New.CullMode = D3D11_CULL_NONE;
            break;
        default:
            Utils::InvalidEnum();
        }

        desc11New.FrontCounterClockwise = rasterState.frontCounterClockwise ? TRUE : FALSE;
        desc11New.DepthBias = rasterState.depthBias;
        desc11New.DepthBiasClamp = rasterState.depthBiasClamp;
        desc11New.SlopeScaledDepthBias = rasterState.slopeScaledDepthBias;
        desc11New.DepthClipEnable = rasterState.depthClipEnable ? TRUE : FALSE;
        desc11New.ScissorEnable = rasterState.scissorEnable ? TRUE : FALSE;
        desc11New.MultisampleEnable = rasterState.multisampleEnable ? TRUE : FALSE;
        desc11New.AntialiasedLineEnable = rasterState.antialiasedLineEnable ? TRUE : FALSE;

        bool extendedState = rasterState.conservativeRasterEnable
                          || rasterState.forcedSampleCount
                          || rasterState.programmableSamplePositionsEnable
                          || rasterState.quadFillEnable;

        if (extendedState)
        {
#if NVRHI_D3D11_WITH_NVAPI
            NvAPI_D3D11_RASTERIZER_DESC_EX descEx;
            memset(&descEx, 0, sizeof(descEx));
            memcpy(&descEx, &desc11New, sizeof(desc11New));

            descEx.ConservativeRasterEnable = rasterState.conservativeRasterEnable;
            descEx.ProgrammableSamplePositionsEnable = rasterState.programmableSamplePositionsEnable;
            descEx.SampleCount = rasterState.forcedSampleCount;
            descEx.ForcedSampleCount = rasterState.forcedSampleCount;
            descEx.QuadFillMode = rasterState.quadFillEnable ? NVAPI_QUAD_FILLMODE_BBOX : NVAPI_QUAD_FILLMODE_DISABLED;
            memcpy(descEx.SamplePositionsX, rasterState.samplePositionsX, sizeof(rasterState.samplePositionsX));
            memcpy(descEx.SamplePositionsY, rasterState.samplePositionsY, sizeof(rasterState.samplePositionsY));

            if (NVAPI_OK != NvAPI_D3D11_CreateRasterizerState(device->m_Context.device, &descEx, &d3dRasterizerState))
            {
                ContextError(device->m_Context, "NvAPI_D3D11_CreateRasterizerState call failed");
                return nullptr;
            }
#else
            ContextError(device->m_Context, "Cannot create an extended rasterizer state without NVAPI support");
            return nullptr;
#endif
        }
        else
        {
            const HRESULT res = device->m_Context.device->CreateRasterizerState(&desc11New, &d3dRasterizerState);

            if (FAILED(res))
            {
                ContextErrorf(device->m_Context, "CreateRasterizerState call failed, HRESULT = 0x%08x", (unsigned)res);
                return nullptr;
            }
        }

        MapSet(device->m_CacheArena, device->m_RasterizerStates, hash, d3dRasterizerState);
        return d3dRasterizerState;
    }

    const FramebufferDesc& GetDesc(Framebuffer* object) { return object->desc; }
    const FramebufferInfoEx& GetFramebufferInfo(Framebuffer* object) { return object->framebufferInfo; }
    const GraphicsPipelineDesc& GetDesc(GraphicsPipeline* object) { return object->desc; }
    const FramebufferInfo& GetFramebufferInfo(GraphicsPipeline* object) { return object->framebufferInfo; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11