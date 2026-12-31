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

#pragma once 

#include <nvrhi/common/core.h>

namespace RHI
{
    using ObjectType = uint32;

    // ObjectTypes namespace contains identifiers for various object types. 
    // All constants have to be distinct. Implementations of NVRHI may extend the list.
    //
    // The encoding is chosen to minimize potential conflicts between implementations.
    // 0x00aabbcc, where:
    //   aa is GAPI, 1 for D3D11, 2 for D3D12, 3 for VK
    //   bb is layer, 0 for native GAPI objects, 1 for reference NVRHI backend, 2 for user-defined backends
    //   cc is a sequential number

    namespace ObjectTypes
    {
        constexpr ObjectType c_SharedHandle                           = 0x00000001;

        constexpr ObjectType c_D3D11_Device                           = 0x00010001;
        constexpr ObjectType c_D3D11_DeviceContext                    = 0x00010002;
        constexpr ObjectType c_D3D11_Resource                         = 0x00010003;
        constexpr ObjectType c_D3D11_Buffer                           = 0x00010004;
        constexpr ObjectType c_D3D11_RenderTargetView                 = 0x00010005;
        constexpr ObjectType c_D3D11_DepthStencilView                 = 0x00010006;
        constexpr ObjectType c_D3D11_ShaderResourceView               = 0x00010007;
        constexpr ObjectType c_D3D11_UnorderedAccessView              = 0x00010008;

        constexpr ObjectType c_D3D12_Device                           = 0x00020001;
        constexpr ObjectType c_D3D12_CommandQueue                     = 0x00020002;
        constexpr ObjectType c_D3D12_GraphicsCommandList              = 0x00020003;
        constexpr ObjectType c_D3D12_Resource                         = 0x00020004;
        constexpr ObjectType c_D3D12_RenderTargetViewDescriptor       = 0x00020005;
        constexpr ObjectType c_D3D12_DepthStencilViewDescriptor       = 0x00020006;
        constexpr ObjectType c_D3D12_ShaderResourceViewGpuDescriptor  = 0x00020007;
        constexpr ObjectType c_D3D12_UnorderedAccessViewGpuDescriptor = 0x00020008;
        constexpr ObjectType c_D3D12_RootSignature                    = 0x00020009;
        constexpr ObjectType c_D3D12_PipelineState                    = 0x0002000a;
        constexpr ObjectType c_D3D12_CommandAllocator                 = 0x0002000b;

        constexpr ObjectType c_VK_Device                              = 0x00030001;
        constexpr ObjectType c_VK_PhysicalDevice                      = 0x00030002;
        constexpr ObjectType c_VK_Instance                            = 0x00030003;
        constexpr ObjectType c_VK_Queue                               = 0x00030004;
        constexpr ObjectType c_VK_CommandBuffer                       = 0x00030005;
        constexpr ObjectType c_VK_DeviceMemory                        = 0x00030006;
        constexpr ObjectType c_VK_Buffer                              = 0x00030007;
        constexpr ObjectType c_VK_Image                               = 0x00030008;
        constexpr ObjectType c_VK_ImageView                           = 0x00030009;
        constexpr ObjectType c_VK_AccelerationStructureKHR            = 0x0003000a;
        constexpr ObjectType c_VK_Sampler                             = 0x0003000b;
        constexpr ObjectType c_VK_ShaderModule                        = 0x0003000c;
        [[deprecated]]
        constexpr ObjectType c_VK_RenderPass                          = 0x0003000d;
        [[deprecated]]
        constexpr ObjectType c_VK_Framebuffer                         = 0x0003000e;
        constexpr ObjectType c_VK_DescriptorPool                      = 0x0003000f;
        constexpr ObjectType c_VK_DescriptorSetLayout                 = 0x00030010;
        constexpr ObjectType c_VK_DescriptorSet                       = 0x00030011;
        constexpr ObjectType c_VK_PipelineLayout                      = 0x00030012;
        constexpr ObjectType c_VK_Pipeline                            = 0x00030013;
        constexpr ObjectType c_VK_Micromap                            = 0x00030014;
        constexpr ObjectType c_VK_ImageCreateInfo                     = 0x00030015;
    };

    struct Object
    {
        union {
            uint64 integer;
            void* pointer;
        };

        Object(uint64 i) : integer(i) { }  // NOLINT(cppcoreguidelines-pro-type-member-init)
        Object(void* p) : pointer(p) { }     // NOLINT(cppcoreguidelines-pro-type-member-init)

        template <typename T>
        operator T* () const { return static_cast<T*>(pointer); }
    };

    struct MemoryRequirements;

    //////////////////////////////////////////////////////////////////////////
    // RefCountPtr
    // Mostly a copy of Microsoft::WRL::ComPtr<T>
    //////////////////////////////////////////////////////////////////////////

    template <typename T>
    struct RefCountPtr
    {
        using InterfaceType = T;

        template <bool b, typename U = void>
        struct EnableIf
        {
        };

        template <typename U>
        struct EnableIf<true, U>
        {
            using type = U;
        };

        InterfaceType *ptr_;
        template <typename U>
        friend struct RefCountPtr;

        void InternalAddRef() const noexcept
        {
            if (ptr_ != nullptr)
            {
                AddRef(ptr_);
            }
        }

        uint32 InternalRelease() noexcept
        {
            uint32 ref = 0;
            T* temp = ptr_;

            if (temp != nullptr)
            {
                ptr_ = nullptr;
                ref = Release(temp);
            }

            return ref;
        }


        RefCountPtr() noexcept : ptr_(nullptr)
        {
        }

        RefCountPtr(NullPtr) noexcept : ptr_(nullptr)
        {
        }

        template <typename U>
        RefCountPtr(U *other) noexcept : ptr_(other)
        {
            InternalAddRef();
        }

        RefCountPtr(const RefCountPtr& other) noexcept : ptr_(other.ptr_)
        {
            InternalAddRef();
        }

        // copy ctor that allows to instanatiate class when U* is convertible to T*
        template <typename U>
        RefCountPtr(const RefCountPtr<U> &other) noexcept :
            ptr_(other.ptr_)
        
        {
            InternalAddRef();
        }

        RefCountPtr(RefCountPtr &&other) noexcept : ptr_(nullptr)
        {
            if (this != reinterpret_cast<RefCountPtr*>(&reinterpret_cast<unsigned char&>(other)))
            {
                Swap(other);
            }
        }

        // Move ctor that allows instantiation of a class when U* is convertible to T*
        template <typename U>
        RefCountPtr(RefCountPtr<U>&& other) noexcept :
            ptr_(other.ptr_)
        {
            other.ptr_ = nullptr;
        }

        ~RefCountPtr() noexcept
        {
            InternalRelease();
        }

        RefCountPtr& operator=(NullPtr) noexcept
        {
            InternalRelease();
            return *this;
        }

        RefCountPtr& operator=(T *other) noexcept
        {
            if (ptr_ != other)
            {
                RefCountPtr(other).Swap(*this);
            }
            return *this;
        }

        template <typename U>
        RefCountPtr& operator=(U *other) noexcept
        {
            RefCountPtr(other).Swap(*this);
            return *this;
        }

        RefCountPtr& operator=(const RefCountPtr &other) noexcept  // NOLINT(bugprone-unhandled-self-assignment)
        {
            if (ptr_ != other.ptr_)
            {
                RefCountPtr(other).Swap(*this);
            }
            return *this;
        }

        template <typename U>
        RefCountPtr& operator=(const RefCountPtr<U>& other) noexcept
        {
            RefCountPtr(other).Swap(*this);
            return *this;
        }

        RefCountPtr& operator=(RefCountPtr &&other) noexcept
        {
            RefCountPtr(static_cast<RefCountPtr&&>(other)).Swap(*this);
            return *this;
        }

        template <typename U>
        RefCountPtr& operator=(RefCountPtr<U>&& other) noexcept
        {
            RefCountPtr(static_cast<RefCountPtr<U>&&>(other)).Swap(*this);
            return *this;
        }

        void Swap(RefCountPtr&& r) noexcept
        {
            T* tmp = ptr_;
            ptr_ = r.ptr_;
            r.ptr_ = tmp;
        }

        void Swap(RefCountPtr& r) noexcept
        {
            T* tmp = ptr_;
            ptr_ = r.ptr_;
            r.ptr_ = tmp;
        }

        [[nodiscard]] T* Get() const noexcept
        {
            return ptr_;
        }
        
        operator T*() const
        {
            return ptr_;
        }

        InterfaceType* operator->() const noexcept
        {
            return ptr_;
        }

        T** operator&()   // NOLINT(google-runtime-operator)
        {
            return ReleaseAndGetAddressOf();
        }

        [[nodiscard]] T* const* GetAddressOf() const noexcept
        {
            return &ptr_;
        }

        [[nodiscard]] T** GetAddressOf() noexcept
        {
            return &ptr_;
        }

        [[nodiscard]] T** ReleaseAndGetAddressOf() noexcept
        {
            InternalRelease();
            return &ptr_;
        }

        T* Detach() noexcept
        {
            T* ptr = ptr_;
            ptr_ = nullptr;
            return ptr;
        }

        // Set the pointer while keeping the object's reference count unchanged
        void Attach(InterfaceType* other)
        {
            if (ptr_ != nullptr)
            {
                auto ref = Release(ptr_);
                (void)ref;

                // Attaching to the same object only works if duplicate references are being coalesced. Otherwise
                // re-attaching will cause the pointer to be released and may cause a crash on a subsequent dereference.
                ASSERT(ref != 0 || ptr_ != other);
            }

            ptr_ = other;
        }

        // Create a wrapper around a raw object while keeping the object's reference count unchanged
        static RefCountPtr<T> Create(T* other)
        {
            RefCountPtr<T> Ptr;
            Ptr.Attach(other);
            return Ptr;
        }

        uint32 Reset()
        {
            return InternalRelease();
        }
    };    // RefCountPtr

} // namespace nvrhi