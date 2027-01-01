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

namespace RHI
{
    CommandList::CommandList(const D3D11::Context& context, Device* device, const CommandListParameters& params)
        : m_Context(context)
        , m_Device(device)
        , m_Desc(params)
    {
        m_Context.immediateContext->QueryInterface(IID_PPV_ARGS(&m_UserDefinedAnnotation));
    }

    CommandList::~CommandList()
    {
    }

    Object GetNativeObject(CommandList* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::c_D3D11_DeviceContext:
            return Object(object->m_Context.immediateContext);
        default:
            return nullptr;
        }
    }

    void Open(CommandList* commandList)
    {
        ClearState(commandList);
    }

    void Close(CommandList* commandList)
    {
        while (commandList->m_NumUAVOverlapCommands > 0)
            LeaveUAVOverlapSection(commandList);

        ClearState(commandList);
    }

    void ClearState(CommandList* commandList)
    {
        commandList->m_Context.immediateContext->ClearState();

#if NVRHI_D3D11_WITH_NVAPI
        if (commandList->m_CurrentGraphicsStateValid && commandList->m_CurrentSinglePassStereoState.enabled)
        {
            NvAPI_D3D_SetSinglePassStereoMode(commandList->m_Context.immediateContext, 1, 0, 0);
        }
#endif

        commandList->m_CurrentGraphicsStateValid = false;
        commandList->m_CurrentComputeStateValid = false;

        // Release the strong references to pipeline objects
        commandList->m_CurrentGraphicsPipeline = nullptr;
        commandList->m_CurrentFramebuffer = nullptr;
        ArrayResize(commandList->m_CurrentBindings, 0);
        ArrayResize(commandList->m_CurrentVertexBuffers, 0);
        commandList->m_CurrentIndexBuffer = nullptr;
        commandList->m_CurrentComputePipeline = nullptr;
        commandList->m_CurrentIndirectBuffer = nullptr;
        commandList->m_CurrentBlendConstantColor = Color{};
    }

    void SetEnableUavBarriersForTexture(CommandList* commandList, Texture* texture, bool enableBarriers)
    {
        (void)texture;

        if (enableBarriers)
            LeaveUAVOverlapSection(commandList);
        else
            EnterUAVOverlapSection(commandList);
    }

    void SetEnableUavBarriersForBuffer(CommandList* commandList, Buffer* buffer, bool enableBarriers)
    {
        (void)buffer;

        if (enableBarriers)
            LeaveUAVOverlapSection(commandList);
        else
            EnterUAVOverlapSection(commandList);
    }

    void EnterUAVOverlapSection(CommandList* commandList)
    {
#if NVRHI_D3D11_WITH_NVAPI
        if (commandList->m_NumUAVOverlapCommands == 0)
            NvAPI_D3D11_BeginUAVOverlap(commandList->m_Context.immediateContext);
#endif

        commandList->m_NumUAVOverlapCommands += 1;
    }

    void LeaveUAVOverlapSection(CommandList* commandList)
    {
#if NVRHI_D3D11_WITH_NVAPI
        if (commandList->m_NumUAVOverlapCommands == 1)
            NvAPI_D3D11_EndUAVOverlap(commandList->m_Context.immediateContext);
#endif

        commandList->m_NumUAVOverlapCommands = max(0, commandList->m_NumUAVOverlapCommands - 1);
    }

    void BeginMarker(CommandList* commandList, const char* name)
    {
        if (commandList->m_UserDefinedAnnotation)
        {
            wchar_t bufW[1024] = {};
            MultiByteToWideChar(CP_UTF8, 0, name, -1, bufW, ARRAYSIZE(bufW) - 1);

            commandList->m_UserDefinedAnnotation->BeginEvent(bufW);
        }
    }

    void EndMarker(CommandList* commandList)
    {
        if (commandList->m_UserDefinedAnnotation)
        {
            commandList->m_UserDefinedAnnotation->EndEvent();
        }
    }
    
    static char g_PushConstantPaddingBuffer[c_MaxPushConstantSize] = {};

    void SetPushConstants(CommandList* commandList, const void* data, size_t byteSize)
    {
        if (byteSize > c_MaxPushConstantSize)
            return;

        memcpy(g_PushConstantPaddingBuffer, data, byteSize);

        commandList->m_Context.immediateContext->UpdateSubresource(
            commandList->m_Context.pushConstantBuffer, 0, nullptr, 
            g_PushConstantPaddingBuffer, 0, 0);
    }

    void SetMeshletState(CommandList* commandList, const MeshletState&)
    {
        Utils::NotSupported();
    }

    void DispatchMesh(CommandList* commandList, uint32, uint32, uint32)
    {
        Utils::NotSupported();
    }

    void DispatchMeshIndirect(CommandList* commandList, uint32, uint32)
    {
        Utils::NotSupported();
    }

    void DispatchMeshIndirectCount(CommandList* commandList, uint32, uint32, uint32)
    {
        Utils::NotSupported();
    }

    void SetRayTracingState(CommandList* commandList, const RT::State&)
    {
        Utils::NotSupported();
    }

    void DispatchRays(CommandList* commandList, const RT::DispatchRaysArguments&)
    {
        Utils::NotSupported();
    }

    void BuildOpacityMicromap(CommandList* commandList, RT::OpacityMicromap* , const RT::OpacityMicromapDesc& )
    {
        Utils::NotSupported();
    }

    void BuildBottomLevelAccelStruct(CommandList* commandList, RT::AccelStruct*, const RT::GeometryDesc*, size_t, RT::AccelStructBuildFlags)
    {
        Utils::NotSupported();
    }

    void CompactBottomLevelAccelStructs(CommandList* commandList)
    {
        Utils::NotSupported();
    }

    void CopyRaytracingAccelerationStructure(CommandList* commandList, RT::AccelStruct*, RT::AccelStruct*)
    {
        Utils::NotSupported();
    }

    void BuildTopLevelAccelStruct(CommandList* commandList, RT::AccelStruct*, const RT::InstanceDesc*, size_t, RT::AccelStructBuildFlags)
    {
        Utils::NotSupported();
    }

    void BuildTopLevelAccelStructFromBuffer(CommandList* commandList, RT::AccelStruct*, Buffer*, uint64, size_t, RT::AccelStructBuildFlags)
    {
        Utils::NotSupported();
    }

    void ExecuteMultiIndirectClusterOperation(CommandList* commandList, const RT::Cluster::OperationDesc&)
    {
        Utils::NotSupported();
    }

    void ConvertCoopVecMatrices(CommandList* commandList, const CoopVec::ConvertMatrixLayoutDesc*, size_t)
    {
        Utils::NotSupported();
    }

    void SetEnableAutomaticBarriers(CommandList*, bool) { }
    void SetResourceStatesForBindingSet(CommandList*, BindingSet*) { }
    void BeginTrackingTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    void BeginTrackingBufferState(CommandList*, Buffer*, ResourceStates) { }
    void SetTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    void SetBufferState(CommandList*, Buffer*, ResourceStates) { }
    void SetAccelStructState(CommandList*, RT::AccelStruct*, ResourceStates) { }
    void SetPermanentTextureState(CommandList*, Texture*, ResourceStates) { }
    void SetPermanentBufferState(CommandList*, Buffer*, ResourceStates) { }
    void CommitBarriers(CommandList*) { }
    ResourceStates GetTextureSubresourceState(CommandList*, Texture*, ArraySlice, MipLevel) { return ResourceStates_Common; }
    ResourceStates GetBufferState(CommandList*, Buffer*) { return ResourceStates_Common; }
    Device* GetDevice(CommandList* commandList) { return commandList->m_Device; }
    const CommandListParameters& GetDesc(CommandList* commandList) { return commandList->m_Desc; }
    CommandListMemoryUsage GetInternalMemoryUsage(CommandList*) { return CommandListMemoryUsage(); }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
