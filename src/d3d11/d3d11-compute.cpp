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

namespace RHI
{

    ComputePipelineHandle CreateComputePipeline(Device* device, const ComputePipelineDesc& desc)
    {
        ComputePipeline *pso = new ComputePipeline();
        pso->desc = desc;

        if (desc.CS) pso->shader = desc.CS->CS;

        return ComputePipelineHandle::Create(pso);
    }

    void SetComputeState(CommandList* commandList, const ComputeState& state)
    {
        ComputePipeline* pso = state.pipeline;

        if (commandList->m_CurrentGraphicsStateValid)
        {
            // If the previous operation has been a Draw call, there is a possibility of RT/UAV/SRV hazards.
            // Unbind everything to be sure, and to avoid checking the binding sets against each other. 
            // This only happens on switches between compute and graphics modes.

            ClearState(commandList);
        }

        bool updatePipeline = !commandList->m_CurrentComputeStateValid || pso != commandList->m_CurrentComputePipeline;
        bool updateBindings = updatePipeline || ArraysAreDifferent(commandList->m_CurrentBindings, state.bindings);

        if (updatePipeline) commandList->m_Context.immediateContext->CSSetShader(pso->shader, nullptr, 0);
        if (updateBindings) BindComputeResourceSets(commandList, state.bindings, commandList->m_CurrentComputeStateValid ? &commandList->m_CurrentBindings : nullptr);

        commandList->m_CurrentIndirectBuffer = state.indirectParams;

        if (updatePipeline || updateBindings)
        {
            commandList->m_CurrentComputePipeline = pso;

            ArrayResize(commandList->m_CurrentBindings, state.bindings.size);
            for (size_t i = 0; i < state.bindings.size; i++)
            {
                commandList->m_CurrentBindings[i] = state.bindings[i];
            }

            commandList->m_CurrentComputeStateValid = true;
        }
    }

    void Dispatch(CommandList* commandList, uint32 groupsX, uint32 groupsY, uint32 groupsZ)
    {
        commandList->m_Context.immediateContext->Dispatch(groupsX, groupsY, groupsZ);
    }

    void DispatchIndirect(CommandList* commandList, uint32 offsetBytes)
    {
        Buffer* indirectParams = commandList->m_CurrentIndirectBuffer.Get();
        
        if (indirectParams) // validation layer will issue an error otherwise
        {
            commandList->m_Context.immediateContext->DispatchIndirect(indirectParams->resource, (UINT)offsetBytes);
        }
    }

    const ComputePipelineDesc& GetDesc(ComputePipeline* object) { return object->desc; }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11