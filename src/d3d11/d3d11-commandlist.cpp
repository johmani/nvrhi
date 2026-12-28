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

namespace nvrhi
{
    CommandList::CommandList(const d3d11::Context& context, Device* device, const CommandListParameters& params)
        : m_Context(context)
        , m_Device(device)
        , m_Desc(params)
    {
        m_Context.immediateContext->QueryInterface(IID_PPV_ARGS(&m_UserDefinedAnnotation));
    }

    CommandList::~CommandList()
    {
    }

    Object getNativeObject(CommandList* object, ObjectType objectType)
    {
        switch (objectType)
        {
        case ObjectTypes::D3D11_DeviceContext:
            return Object(object->m_Context.immediateContext);
        default:
            return nullptr;
        }
    }

    void open(CommandList* commandList)
    {
        clearState(commandList);
    }

    void close(CommandList* commandList)
    {
        while (commandList->m_NumUAVOverlapCommands > 0)
            commandList->leaveUAVOverlapSection();

        clearState(commandList);
    }

    void clearState(CommandList* commandList)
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
        commandList->m_CurrentBindings.resize(0);
        commandList->m_CurrentVertexBuffers.resize(0);
        commandList->m_CurrentIndexBuffer = nullptr;
        commandList->m_CurrentComputePipeline = nullptr;
        commandList->m_CurrentIndirectBuffer = nullptr;
        commandList->m_CurrentBlendConstantColor = Color{};
    }

    void setEnableUavBarriersForTexture(CommandList* commandList, Texture* texture, bool enableBarriers)
    {
        (void)texture;

        if (enableBarriers)
            commandList->leaveUAVOverlapSection();
        else
            commandList->enterUAVOverlapSection();
    }

    void setEnableUavBarriersForBuffer(CommandList* commandList, Buffer* buffer, bool enableBarriers)
    {
        (void)buffer;

        if (enableBarriers)
            commandList->leaveUAVOverlapSection();
        else
            commandList->enterUAVOverlapSection();
    }

    void CommandList::enterUAVOverlapSection()
    {
#if NVRHI_D3D11_WITH_NVAPI
        if (m_NumUAVOverlapCommands == 0)
            NvAPI_D3D11_BeginUAVOverlap(m_Context.immediateContext);
#endif

        m_NumUAVOverlapCommands += 1;
    }

    void CommandList::leaveUAVOverlapSection()
    {
#if NVRHI_D3D11_WITH_NVAPI
        if (m_NumUAVOverlapCommands == 1)
            NvAPI_D3D11_EndUAVOverlap(m_Context.immediateContext);
#endif

        m_NumUAVOverlapCommands = max(0, m_NumUAVOverlapCommands - 1);
    }

    void beginMarker(CommandList* commandList, const char* name)
    {
        if (commandList->m_UserDefinedAnnotation)
        {
            wchar_t bufW[1024];
            MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, name, -1, bufW, ARRAYSIZE(bufW));

            commandList->m_UserDefinedAnnotation->BeginEvent(bufW);
        }
    }

    void endMarker(CommandList* commandList)
    {
        if (commandList->m_UserDefinedAnnotation)
        {
            commandList->m_UserDefinedAnnotation->EndEvent();
        }
    }
    
    static char g_PushConstantPaddingBuffer[c_MaxPushConstantSize] = {};

    void setPushConstants(CommandList* commandList, const void* data, size_t byteSize)
    {
        if (byteSize > c_MaxPushConstantSize)
            return;

        memcpy(g_PushConstantPaddingBuffer, data, byteSize);

        commandList->m_Context.immediateContext->UpdateSubresource(
            commandList->m_Context.pushConstantBuffer, 0, nullptr, 
            g_PushConstantPaddingBuffer, 0, 0);
    }

    void setMeshletState(CommandList* commandList, const MeshletState&)
    {
        utils::NotSupported();
    }

    void dispatchMesh(CommandList* commandList, uint32, uint32, uint32)
    {
        utils::NotSupported();
    }

    void dispatchMeshIndirect(CommandList* commandList, uint32, uint32)
    {
        utils::NotSupported();
    }

    void dispatchMeshIndirectCount(CommandList* commandList, uint32, uint32, uint32)
    {
        utils::NotSupported();
    }

    void setRayTracingState(CommandList* commandList, const rt::State&)
    {
        utils::NotSupported();
    }

    void dispatchRays(CommandList* commandList, const rt::DispatchRaysArguments&)
    {
        utils::NotSupported();
    }

    void buildOpacityMicromap(CommandList* commandList, rt::OpacityMicromap* , const rt::OpacityMicromapDesc& )
    {
        utils::NotSupported();
    }

    void buildBottomLevelAccelStruct(CommandList* commandList, rt::AccelStruct*, const rt::GeometryDesc*, size_t, rt::AccelStructBuildFlags)
    {
        utils::NotSupported();
    }

    void compactBottomLevelAccelStructs(CommandList* commandList)
    {
        utils::NotSupported();
    }

    void copyRaytracingAccelerationStructure(CommandList* commandList, rt::AccelStruct*, rt::AccelStruct*)
    {
        utils::NotSupported();
    }

    void buildTopLevelAccelStruct(CommandList* commandList, rt::AccelStruct*, const rt::InstanceDesc*, size_t, rt::AccelStructBuildFlags)
    {
        utils::NotSupported();
    }

    void buildTopLevelAccelStructFromBuffer(CommandList* commandList, rt::AccelStruct*, Buffer*, uint64, size_t, rt::AccelStructBuildFlags)
    {
        utils::NotSupported();
    }

    void executeMultiIndirectClusterOperation(CommandList* commandList, const rt::cluster::OperationDesc&)
    {
        utils::NotSupported();
    }

    void convertCoopVecMatrices(CommandList* commandList, coopvec::ConvertMatrixLayoutDesc const*, size_t)
    {
        utils::NotSupported();
    }

    void setEnableAutomaticBarriers(CommandList*, bool) { }
    void setResourceStatesForBindingSet(CommandList*, BindingSet*) { }
    void beginTrackingTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    void beginTrackingBufferState(CommandList*, Buffer*, ResourceStates) { }
    void setTextureState(CommandList*, Texture*, TextureSubresourceSet, ResourceStates) { }
    void setBufferState(CommandList*, Buffer*, ResourceStates) { }
    void setAccelStructState(CommandList*, rt::AccelStruct*, ResourceStates) { }
    void setPermanentTextureState(CommandList*, Texture*, ResourceStates) { }
    void setPermanentBufferState(CommandList*, Buffer*, ResourceStates) { }
    void commitBarriers(CommandList*) { }
    ResourceStates getTextureSubresourceState(CommandList*, Texture*, ArraySlice, MipLevel) { return ResourceStates::Common; }
    ResourceStates getBufferState(CommandList*, Buffer*) { return ResourceStates::Common; }
    Device* getDevice(CommandList* commandList) { return commandList->m_Device; }
    const CommandListParameters& getDesc(CommandList* commandList) { return commandList->m_Desc; }
    CommandListMemoryUsage getInternalMemoryUsage(CommandList*) { return CommandListMemoryUsage(); }
} // namespace nvrhi

#endif // NVRHI_BACKEND_D3D11
