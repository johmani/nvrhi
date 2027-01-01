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
#include <nvrhi/common/resource.h>
#include <nvrhi/nvrhiHLSL.h>

#define NVRHI_ENUM_CLASS_FLAG_OPERATORS(T) \
    inline T operator | (T a, T b) { return T(uint32(a) | uint32(b)); } \
    inline T operator & (T a, T b) { return T(uint32(a) & uint32(b)); } /* NOLINT(bugprone-macro-parentheses) */ \
    inline T operator ~ (T a) { return T(~uint32(a)); } /* NOLINT(bugprone-macro-parentheses) */ \
    inline bool operator !(T a) { return uint32(a) == 0; }

#if defined(NVRHI_SHARED_LIBRARY_BUILD)
#   if defined(_MSC_VER)
#       define NVRHI_API __declspec(dllexport)
#   elif defined(__GNUC__)
#       define NVRHI_API __attribute__((visibility("default")))
#   else
#       define NVRHI_API
#       pragma warning "Unknown dynamic link import/export semantics."
#   endif
#elif defined(NVRHI_SHARED_LIBRARY_INCLUDE)
#   if defined(_MSC_VER)
#       define NVRHI_API __declspec(dllimport)
#   else
#       define NVRHI_API
#   endif
#else
#   define NVRHI_API
#endif

namespace RHI
{
    // Version of the public API provided by NVRHI.
    // Increment this when any changes to the API are made.
    static constexpr uint32 c_HeaderVersion = 28;

    // Verifies that the version of the implementation matches the version of the header.
    // Returns true if they match. Use this when initializing apps using NVRHI as a shared library.
    NVRHI_API bool VerifyHeaderVersion(uint32 version = c_HeaderVersion);

    static constexpr uint32 c_MaxRenderTargets = 8;
    static constexpr uint32 c_MaxViewports = 16;
    static constexpr uint32 c_MaxVertexAttributes = 16;
    static constexpr uint32 c_MaxBindingLayouts = 8;
    static constexpr uint32 c_MaxBindlessRegisterSpaces = 16;
    static constexpr uint32 c_MaxVolatileConstantBuffersPerLayout = 6;
    static constexpr uint32 c_MaxVolatileConstantBuffers = 32;
    static constexpr uint32 c_MaxPushConstantSize = 128; // D3D12: root signature is 256 bytes max., Vulkan: 128 bytes of push constants guaranteed
    static constexpr uint32 c_ConstantBufferOffsetSizeAlignment = 256; // Partially bound constant buffers must have offsets aligned to this and sizes multiple of this

    //////////////////////////////////////////////////////////////////////////
    // Basic Types
    //////////////////////////////////////////////////////////////////////////

    struct Color
    {
        float r, g, b, a;

        Color() : r(0.f), g(0.f), b(0.f), a(0.f) { }
        Color(float c) : r(c), g(c), b(c), a(c) { }
        Color(float _r, float _g, float _b, float _a) : r(_r), g(_g), b(_b), a(_a) { }

        bool operator==(const Color& _b) const { return r == _b.r && g == _b.g && b == _b.b && a == _b.a; }
        bool operator!=(const Color& _b) const { return !(*this == _b); }
    };

    struct Viewport
    {
        float minX, maxX;
        float minY, maxY;
        float minZ, maxZ;

        Viewport() : minX(0.f), maxX(0.f), minY(0.f), maxY(0.f), minZ(0.f), maxZ(1.f) { }

        Viewport(float width, float height) : minX(0.f), maxX(width), minY(0.f), maxY(height), minZ(0.f), maxZ(1.f) { }

        Viewport(float _minX, float _maxX, float _minY, float _maxY, float _minZ, float _maxZ)
            : minX(_minX), maxX(_maxX), minY(_minY), maxY(_maxY), minZ(_minZ), maxZ(_maxZ)
        { }

        bool operator==(const Viewport& b) const
        {
            return minX == b.minX
                && minY == b.minY
                && minZ == b.minZ
                && maxX == b.maxX
                && maxY == b.maxY
                && maxZ == b.maxZ;
        }
        bool operator!=(const Viewport& b) const { return !(*this == b); }

        [[nodiscard]] float Width() const { return maxX - minX; }
        [[nodiscard]] float Height() const { return maxY - minY; }
    };

    struct Rect
    {
        int minX, maxX;
        int minY, maxY;

        Rect() : minX(0), maxX(0), minY(0), maxY(0) { }
        Rect(int width, int height) : minX(0), maxX(width), minY(0), maxY(height) { }
        Rect(int _minX, int _maxX, int _minY, int _maxY) : minX(_minX), maxX(_maxX), minY(_minY), maxY(_maxY) { }
        explicit Rect(const Viewport& viewport)
            : minX(FloorToInt(viewport.minX))
            , maxX(CeilToInt(viewport.maxX))
            , minY(FloorToInt(viewport.minY))
            , maxY(CeilToInt(viewport.maxY))
        {
        }

        bool operator==(const Rect& b) const {
            return minX == b.minX && minY == b.minY && maxX == b.maxX && maxY == b.maxY;
        }
        bool operator!=(const Rect& b) const { return !(*this == b); }

        [[nodiscard]] int Width() const { return maxX - minX; }
        [[nodiscard]] int Height() const { return maxY - minY; }
    };

    enum GraphicsAPI : uint8
    {
        GraphicsAPI_D3D11,
        GraphicsAPI_D3D12,
        GraphicsAPI_VULKAN
    };

    enum Format : uint8
    {
        Format_UNKNOWN,

        Format_R8_UINT,
        Format_R8_SINT,
        Format_R8_UNORM,
        Format_R8_SNORM,
        Format_RG8_UINT,
        Format_RG8_SINT,
        Format_RG8_UNORM,
        Format_RG8_SNORM,
        Format_R16_UINT,
        Format_R16_SINT,
        Format_R16_UNORM,
        Format_R16_SNORM,
        Format_R16_FLOAT,
        Format_BGRA4_UNORM,
        Format_B5G6R5_UNORM,
        Format_B5G5R5A1_UNORM,
        Format_RGBA8_UINT,
        Format_RGBA8_SINT,
        Format_RGBA8_UNORM,
        Format_RGBA8_SNORM,
        Format_BGRA8_UNORM,
        Format_BGRX8_UNORM,
        Format_SRGBA8_UNORM,
        Format_SBGRA8_UNORM,
        Format_SBGRX8_UNORM,
        Format_R10G10B10A2_UNORM,
        Format_R11G11B10_FLOAT,
        Format_RG16_UINT,
        Format_RG16_SINT,
        Format_RG16_UNORM,
        Format_RG16_SNORM,
        Format_RG16_FLOAT,
        Format_R32_UINT,
        Format_R32_SINT,
        Format_R32_FLOAT,
        Format_RGBA16_UINT,
        Format_RGBA16_SINT,
        Format_RGBA16_FLOAT,
        Format_RGBA16_UNORM,
        Format_RGBA16_SNORM,
        Format_RG32_UINT,
        Format_RG32_SINT,
        Format_RG32_FLOAT,
        Format_RGB32_UINT,
        Format_RGB32_SINT,
        Format_RGB32_FLOAT,
        Format_RGBA32_UINT,
        Format_RGBA32_SINT,
        Format_RGBA32_FLOAT,
        
        Format_D16,
        Format_D24S8,
        Format_X24G8_UINT,
        Format_D32,
        Format_D32S8,
        Format_X32G8_UINT,

        Format_BC1_UNORM,
        Format_BC1_UNORM_SRGB,
        Format_BC2_UNORM,
        Format_BC2_UNORM_SRGB,
        Format_BC3_UNORM,
        Format_BC3_UNORM_SRGB,
        Format_BC4_UNORM,
        Format_BC4_SNORM,
        Format_BC5_UNORM,
        Format_BC5_SNORM,
        Format_BC6H_UFLOAT,
        Format_BC6H_SFLOAT,
        Format_BC7_UNORM,
        Format_BC7_UNORM_SRGB,

        Format_COUNT,
    };
    
    enum FormatKind : uint8
    {
        FormatKind_Integer,
        FormatKind_Normalized,
        FormatKind_Float,
        FormatKind_DepthStencil
    };

    struct FormatInfo
    {
        Format format;
        const char* name;
        uint8 bytesPerBlock;
        uint8 blockSize;
        FormatKind kind;
        bool hasRed : 1;
        bool hasGreen : 1;
        bool hasBlue : 1;
        bool hasAlpha : 1;
        bool hasDepth : 1;
        bool hasStencil : 1;
        bool isSigned : 1;
        bool isSRGB : 1;
    };

    NVRHI_API const FormatInfo& GetFormatInfo(Format format);

    enum FormatSupport : uint32
    {
        FormatSupport_None            = 0,

        FormatSupport_Buffer          = 0x00000001,
        FormatSupport_IndexBuffer     = 0x00000002,
        FormatSupport_VertexBuffer    = 0x00000004,

        FormatSupport_Texture         = 0x00000008,
        FormatSupport_DepthStencil    = 0x00000010,
        FormatSupport_RenderTarget    = 0x00000020,
        FormatSupport_Blendable       = 0x00000040,

        FormatSupport_ShaderLoad      = 0x00000080,
        FormatSupport_ShaderSample    = 0x00000100,
        FormatSupport_ShaderUavLoad   = 0x00000200,
        FormatSupport_ShaderUavStore  = 0x00000400,
        FormatSupport_ShaderAtomic    = 0x00000800,
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(FormatSupport)

    //////////////////////////////////////////////////////////////////////////
    // Heap
    //////////////////////////////////////////////////////////////////////////

    enum HeapType : uint8
    {
        HeapType_DeviceLocal,
        HeapType_Upload,
        HeapType_Readback
    };

    struct HeapDesc
    {
        uint64 capacity = 0;
        HeapType type;
        StringView debugName;
    };

    struct Heap;
    uint32 AddRef(Heap* resource);
    uint32 Release(Heap* resource);

    const HeapDesc& GetDesc(Heap* heap);

    using HeapHandle = RefCountPtr<Heap>;

    struct MemoryRequirements
    {
        uint64 size = 0;
        uint64 alignment = 0;
    };

    //////////////////////////////////////////////////////////////////////////
    // Texture
    //////////////////////////////////////////////////////////////////////////

    enum TextureDimension : uint8
    {
        TextureDimension_Unknown,
        TextureDimension_Texture1D,
        TextureDimension_Texture1DArray,
        TextureDimension_Texture2D,
        TextureDimension_Texture2DArray,
        TextureDimension_TextureCube,
        TextureDimension_TextureCubeArray,
        TextureDimension_Texture2DMS,
        TextureDimension_Texture2DMSArray,
        TextureDimension_Texture3D
    };

    enum CpuAccessMode : uint8
    {
        CpuAccessMode_None,
        CpuAccessMode_Read,
        CpuAccessMode_Write
    };
    
    enum ResourceStates : uint32
    {
        ResourceStates_Unknown                     = 0,
        ResourceStates_Common                      = 0x00000001,
        ResourceStates_ConstantBuffer              = 0x00000002,
        ResourceStates_VertexBuffer                = 0x00000004,
        ResourceStates_IndexBuffer                 = 0x00000008,
        ResourceStates_IndirectArgument            = 0x00000010,
        ResourceStates_PixelShaderResource         = 0x00000020,
        ResourceStates_NonPixelShaderResource      = 0x00000040,
        ResourceStates_ShaderResource              = ResourceStates_PixelShaderResource | ResourceStates_NonPixelShaderResource,
        ResourceStates_UnorderedAccess             = 0x00000080,
        ResourceStates_RenderTarget                = 0x00000100,
        ResourceStates_DepthWrite                  = 0x00000200,
        ResourceStates_DepthRead                   = 0x00000400,
        ResourceStates_StreamOut                   = 0x00000800,
        ResourceStates_CopyDest                    = 0x00001000,
        ResourceStates_CopySource                  = 0x00002000,
        ResourceStates_ResolveDest                 = 0x00004000,
        ResourceStates_ResolveSource               = 0x00008000,
        ResourceStates_Present                     = 0x00010000,
        ResourceStates_AccelStructRead             = 0x00020000,
        ResourceStates_AccelStructWrite            = 0x00040000,
        ResourceStates_AccelStructBuildInput       = 0x00080000,
        ResourceStates_AccelStructBuildBlas        = 0x00100000,
        ResourceStates_ShadingRateSurface          = 0x00200000,
        ResourceStates_OpacityMicromapWrite        = 0x00400000,
        ResourceStates_OpacityMicromapBuildInput   = 0x00800000,
        ResourceStates_ConvertCoopVecMatrixInput   = 0x01000000,
        ResourceStates_ConvertCoopVecMatrixOutput  = 0x02000000,
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(ResourceStates)

    using MipLevel = uint32;
    using ArraySlice = uint32;

    // Flags for resources that need to be shared with other graphics APIs or other GPU devices.
    enum SharedResourceFlags : uint32
    {
        SharedResourceFlags_None                = 0,

        // D3D11: adds D3D11_RESOURCE_MISC_SHARED
        // D3D12: adds D3D12_HEAP_FLAG_SHARED
        // Vulkan: adds vk::ExternalMemoryImageCreateInfo and vk::ExportMemoryAllocateInfo/vk::ExternalMemoryBufferCreateInfo
        SharedResourceFlags_Shared              = 0x01,

        // D3D11: adds (D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX | D3D11_RESOURCE_MISC_SHARED_NTHANDLE)
        // D3D12, Vulkan: ignored
        SharedResourceFlags_Shared_NTHandle     = 0x02,

        // D3D12: adds D3D12_RESOURCE_FLAG_ALLOW_CROSS_ADAPTER and D3D12_HEAP_FLAG_SHARED_CROSS_ADAPTER
        // D3D11, Vulkan: ignored
        SharedResourceFlags_Shared_CrossAdapter = 0x04,
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(SharedResourceFlags)

    // Per-output-component source selector for an SRV, mirroring
    // D3D12_SHADER_COMPONENT_MAPPING / VkComponentSwizzle. For each shader-visible
    // component (r,g,b,a) it names which source channel it reads (or a constant).
    enum ComponentSwizzle : uint8
    {
        ComponentSwizzle_R = 0,
        ComponentSwizzle_G = 1,
        ComponentSwizzle_B = 2,
        ComponentSwizzle_A = 3,
        ComponentSwizzle_Zero = 4,
        ComponentSwizzle_One = 5,
    };

    // A 4-channel SRV component mapping. The default is identity (r<-R, g<-G, ...),
    // which every backend encodes to its native "default mapping" so behavior is
    // bit-identical to no swizzle. Used to reinterpret a texture's channels at the
    // view level, e.g. to sample a BC5 (2-channel) map as if it were a packed
    // RGBA layout. NOTE: D3D11 SRVs have no component-mapping field, so a
    // non-identity mapping is unsupported there (the backend warns and ignores it).
    struct ComponentMapping
    {
        ComponentSwizzle r = ComponentSwizzle_R;
        ComponentSwizzle g = ComponentSwizzle_G;
        ComponentSwizzle b = ComponentSwizzle_B;
        ComponentSwizzle a = ComponentSwizzle_A;

        constexpr bool IsIdentity() const
        {
            return r == ComponentSwizzle_R && g == ComponentSwizzle_G
                && b == ComponentSwizzle_B && a == ComponentSwizzle_A;
        }
        constexpr bool operator==(const ComponentMapping& o) const
        {
            return r == o.r && g == o.g && b == o.b && a == o.a;
        }
        constexpr bool operator!=(const ComponentMapping& o) const { return !(*this == o); }

        // Pack into 16 bits (3 bits per channel) for compact storage in BindingSetItem.
        constexpr uint16 Pack() const
        {
            return uint16(uint32(r) | (uint32(g) << 3) | (uint32(b) << 6) | (uint32(a) << 9));
        }
        static constexpr ComponentMapping Unpack(uint16 v)
        {
            return ComponentMapping{
                ComponentSwizzle(v & 0x7),
                ComponentSwizzle((v >> 3) & 0x7),
                ComponentSwizzle((v >> 6) & 0x7),
                ComponentSwizzle((v >> 9) & 0x7) };
        }
    };

    // pack() only uses bits 0-11, so bit 15 marks a BindingSetItem's mapping as
    // explicitly set rather than inherited from the texture.
    constexpr uint16 c_ComponentMappingExplicit = 0x8000;

    // A packed override of 0 means "inherit the texture's default".
    constexpr uint16 c_ComponentMappingInherit = 0;

    // Encodes a BindingSetItem override.
    constexpr uint16 PackComponentMapping(const ComponentMapping& mapping)
    {
        return uint16(mapping.Pack() | c_ComponentMappingExplicit);
    }

    // An explicit binding-level mapping replaces the texture's default, which lets a
    // binding request identity even when the texture carries a non-identity default.
    constexpr ComponentMapping ResolveComponentMapping(uint16 overrideMapping, const ComponentMapping& textureDefault)
    {
        return (overrideMapping & c_ComponentMappingExplicit)
            ? ComponentMapping::Unpack(overrideMapping)
            : textureDefault;
    }

    struct TextureDesc
    {
        uint32 width = 1;
        uint32 height = 1;
        uint32 depth = 1;
        uint32 arraySize = 1;
        uint32 mipLevels = 1;
        uint32 sampleCount = 1;
        uint32 sampleQuality = 0;
        Format format = Format_UNKNOWN;
        TextureDimension dimension = TextureDimension_Texture2D;
        StringView debugName;

        // Default SRV component mapping for views of this texture. Identity unless
        // an SRV BindingSetItem overrides it. Lets a texture carry a channel
        // reinterpretation (e.g. BC5 packed as RGBA) without every binding site
        // having to specify it.
        ComponentMapping defaultComponentMapping;

        bool isShaderResource = true; // Note: isShaderResource is initialized to 'true' for backward compatibility
        bool isRenderTarget = false;
        bool isUAV = false;
        bool isTypeless = false;
        bool isShadingRateSurface = false;

        SharedResourceFlags sharedResourceFlags = SharedResourceFlags_None;

        // Indicates that the texture is created with no backing memory,
        // and memory is bound to the texture later using bindTextureMemory.
        // On DX12, the texture resource is created at the time of memory binding.
        bool isVirtual = false;
        bool isTiled = false;

        Color clearValue;
        bool useClearValue = false;

        ResourceStates initialState = ResourceStates_Unknown;

        // If keepInitialState is true, command lists that use the texture will automatically
        // begin tracking the texture from the initial state and transition it to the initial state 
        // on command list close.
        bool keepInitialState = false;
    };

    constexpr void SetClearValue(TextureDesc& desc, const Color& value) { desc.clearValue = value; desc.useClearValue = true; }

    // Sets both initialState and keepInitialState
    constexpr void EnableAutomaticStateTracking(TextureDesc& desc, ResourceStates state) { desc.initialState = state; desc.keepInitialState = true; }

    // Describes a 2D or 3D section of a single mip level, single array slice of a texture.
    struct TextureSlice
    {
        uint32 x = 0;
        uint32 y = 0;
        uint32 z = 0;
        // -1 means the entire dimension is part of the region
        // resolve() below will translate these values into actual dimensions
        uint32 width = uint32(-1);
        uint32 height = uint32(-1);
        uint32 depth = uint32(-1);

        MipLevel mipLevel = 0;
        ArraySlice arraySlice = 0;

        [[nodiscard]] NVRHI_API TextureSlice Resolve(const TextureDesc& desc) const;
    };

    struct TextureSubresourceSet
    {
        static constexpr MipLevel AllMipLevels = MipLevel(-1);
        static constexpr ArraySlice AllArraySlices = ArraySlice(-1);
        
        MipLevel baseMipLevel = 0;
        MipLevel numMipLevels = 1;
        ArraySlice baseArraySlice = 0;
        ArraySlice numArraySlices = 1;

        TextureSubresourceSet() = default;

        constexpr TextureSubresourceSet(MipLevel _baseMipLevel, MipLevel _numMipLevels, ArraySlice _baseArraySlice, ArraySlice _numArraySlices)
            : baseMipLevel(_baseMipLevel)
            , numMipLevels(_numMipLevels)
            , baseArraySlice(_baseArraySlice)
            , numArraySlices(_numArraySlices)
        {
        }

        [[nodiscard]] NVRHI_API TextureSubresourceSet Resolve(const TextureDesc& desc, bool singleMipLevel) const;
        [[nodiscard]] NVRHI_API bool IsEntireTexture(const TextureDesc& desc) const;

        bool operator==(const TextureSubresourceSet& other) const
        {
            return baseMipLevel == other.baseMipLevel &&
                numMipLevels == other.numMipLevels &&
                baseArraySlice == other.baseArraySlice &&
                numArraySlices == other.numArraySlices;
        }
        bool operator!=(const TextureSubresourceSet& other) const { return !(*this == other); }

        // see the bottom of this file for the HashValue overload for TextureSubresourceSet
    };

    static constexpr TextureSubresourceSet AllSubresources = TextureSubresourceSet(0, TextureSubresourceSet::AllMipLevels, 0, TextureSubresourceSet::AllArraySlices);

    struct Texture;
    uint32 AddRef(Texture* resource);
    uint32 Release(Texture* resource);

    [[nodiscard]] const TextureDesc& GetDesc(Texture* texture);
    // Similar to getNativeObject, returns a native view for a specified set of subresources. Returns nullptr if unavailable.
    // TODO: on D3D12, the views might become invalid later if the view heap is grown/reallocated, we should do something about that.
    // 'overrideComponentMapping' is a packed mapping (see packComponentMapping) and applies to SRV object types only; 0 uses the texture's defaultComponentMapping.
    Object GetNativeView(Texture* texture, ObjectType objectType, Format format = Format_UNKNOWN, TextureSubresourceSet subresources = AllSubresources, TextureDimension dimension = TextureDimension_Unknown, bool isReadOnlyDSV = false, uint16 overrideComponentMapping = c_ComponentMappingInherit);
    using TextureHandle = RefCountPtr<Texture>;

    struct StagingTexture;
    uint32 AddRef(StagingTexture* resource);
    uint32 Release(StagingTexture* resource);

    [[nodiscard]] const TextureDesc& GetDesc(StagingTexture* stagingTexture);
    using StagingTextureHandle = RefCountPtr<StagingTexture>;

    struct TiledTextureCoordinate
    {
        uint16 mipLevel = 0;
        uint16 arrayLevel = 0;
        uint32 x = 0;
        uint32 y = 0;
        uint32 z = 0;
    };

    struct TiledTextureRegion
    {
        uint32 tilesNum = 0;
        uint32 width = 0;
        uint32 height = 0;
        uint32 depth = 0;
    };

    struct TextureTilesMapping
    {
        TiledTextureCoordinate* tiledTextureCoordinates = nullptr;
        TiledTextureRegion* tiledTextureRegions = nullptr;
        uint64* byteOffsets = nullptr;
        uint32 numTextureRegions = 0;
        Heap* heap = nullptr;
    };

    struct PackedMipDesc
    {
        uint32 numStandardMips = 0;
        uint32 numPackedMips = 0;
        uint32 numTilesForPackedMips = 0;
        uint32 startTileIndexInOverallResource = 0;
    };
    
    struct TileShape
    {
        uint32 widthInTexels = 0;
        uint32 heightInTexels = 0;
        uint32 depthInTexels = 0;
    };

    struct SubresourceTiling
    {
        uint32 widthInTiles = 0;
        uint32 heightInTiles = 0;
        uint32 depthInTiles = 0;
        uint32 startTileIndexInOverallResource = 0;
    };

    enum SamplerFeedbackFormat : uint8
    {
        MinMipOpaque = 0x0,
        MipRegionUsedOpaque = 0x1,
    };

    struct SamplerFeedbackTextureDesc
    {
        SamplerFeedbackFormat samplerFeedbackFormat = SamplerFeedbackFormat::MinMipOpaque;
        uint32 samplerFeedbackMipRegionX = 0;
        uint32 samplerFeedbackMipRegionY = 0;
        uint32 samplerFeedbackMipRegionZ = 0;
        ResourceStates initialState = ResourceStates_Unknown;
        bool keepInitialState = false;
    };

    struct SamplerFeedbackTexture;
    uint32 AddRef(SamplerFeedbackTexture* resource);
    uint32 Release(SamplerFeedbackTexture* resource);

    [[nodiscard]] const SamplerFeedbackTextureDesc& GetDesc(SamplerFeedbackTexture* samplerFeedbackTexture);
    TextureHandle GetPairedTexture(SamplerFeedbackTexture* samplerFeedbackTexture);
    using SamplerFeedbackTextureHandle = RefCountPtr<SamplerFeedbackTexture>;

    //////////////////////////////////////////////////////////////////////////
    // Input Layout
    //////////////////////////////////////////////////////////////////////////
    
    struct VertexAttributeDesc
    {
        StringView name;
        Format format = Format_UNKNOWN;
        uint32 arraySize = 1;
        uint32 bufferIndex = 0;
        uint32 offset = 0;
        // note: for most APIs, all strides for a given bufferIndex must be identical
        uint32 elementStride = 0;
        bool isInstanced = false;
    };

    struct InputLayout;
    uint32 AddRef(InputLayout* resource);
    uint32 Release(InputLayout* resource);

    [[nodiscard]] uint32 GetNumAttributes(InputLayout* inputLayout);
    [[nodiscard]] const VertexAttributeDesc* GetAttributeDesc(InputLayout* inputLayout, uint32 index);

    using InputLayoutHandle = RefCountPtr<InputLayout>;

    //////////////////////////////////////////////////////////////////////////
    // Buffer
    //////////////////////////////////////////////////////////////////////////

    struct BufferDesc
    {
        uint64 byteSize = 0;
        uint32 structStride = 0; // if non-zero it's structured
        uint32 maxVersions = 0; // only valid and required to be nonzero for volatile buffers on Vulkan
        StringView debugName;
        Format format = Format_UNKNOWN; // for typed buffer views
        bool canHaveUAVs = false;
        bool canHaveTypedViews = false;
        bool canHaveRawViews = false;
        bool isVertexBuffer = false;
        bool isIndexBuffer = false;
        bool isConstantBuffer = false;
        bool isDrawIndirectArgs = false;
        bool isAccelStructBuildInput = false;
        bool isAccelStructStorage = false;
        bool isShaderBindingTable = false;

        // A dynamic/upload buffer whose contents only live in the current command list
        bool isVolatile = false;

        // Indicates that the buffer is created with no backing memory,
        // and memory is bound to the buffer later using bindBufferMemory.
        // On DX12, the buffer resource is created at the time of memory binding.
        bool isVirtual = false;

        ResourceStates initialState = ResourceStates_Common;

        // see TextureDesc::keepInitialState
        bool keepInitialState = false;

        CpuAccessMode cpuAccess = CpuAccessMode_None;

        SharedResourceFlags sharedResourceFlags = SharedResourceFlags_None;
    };

    // Sets both initialState and keepInitialState
    constexpr void EnableAutomaticStateTracking(BufferDesc& desc, ResourceStates state) { desc.initialState = state; desc.keepInitialState = true; }

    struct BufferRange
    {
        uint64 byteOffset = 0;
        uint64 byteSize = 0;
        
        BufferRange() = default;

        constexpr BufferRange(uint64 _byteOffset, uint64 _byteSize)
            : byteOffset(_byteOffset)
            , byteSize(_byteSize)
        { }

        [[nodiscard]] NVRHI_API BufferRange Resolve(const BufferDesc& desc) const;
        [[nodiscard]] constexpr bool IsEntireBuffer(const BufferDesc& desc) const { return (byteOffset == 0) && (byteSize == ~0ull || byteSize == desc.byteSize); }
        constexpr bool operator==(const BufferRange& other) const { return byteOffset == other.byteOffset && byteSize == other.byteSize; }
    };

    static constexpr BufferRange EntireBuffer = BufferRange(0, ~0ull);

    struct Buffer;
    uint32 AddRef(Buffer* resource);
    uint32 Release(Buffer* resource);

    [[nodiscard]] const BufferDesc& GetDesc(Buffer* buffer);
    [[nodiscard]] GpuVirtualAddress GetGpuVirtualAddress(Buffer* buffer);

    using BufferHandle = RefCountPtr<Buffer>;

    //////////////////////////////////////////////////////////////////////////
    // Shader
    //////////////////////////////////////////////////////////////////////////

    // Shader type mask. The values match ones used in Vulkan.
    enum ShaderType : uint16
    {
        ShaderType_None            = 0x0000,

        ShaderType_Compute         = 0x0020,

        ShaderType_Vertex          = 0x0001,
        ShaderType_Hull            = 0x0002,
        ShaderType_Domain          = 0x0004,
        ShaderType_Geometry        = 0x0008,
        ShaderType_Pixel           = 0x0010,
        ShaderType_Amplification   = 0x0040,
        ShaderType_Mesh            = 0x0080,
        ShaderType_AllGraphics     = 0x00DF,

        ShaderType_RayGeneration   = 0x0100,
        ShaderType_AnyHit          = 0x0200,
        ShaderType_ClosestHit      = 0x0400,
        ShaderType_Miss            = 0x0800,
        ShaderType_Intersection    = 0x1000,
        ShaderType_Callable        = 0x2000,
        ShaderType_AllRayTracing   = 0x3F00,

        ShaderType_All             = 0x3FFF,
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(ShaderType)

    enum FastGeometryShaderFlags : uint8
    {
        FastGeometryShaderFlags_ForceFastGS                      = 0x01,
        FastGeometryShaderFlags_UseViewportMask                  = 0x02,
        FastGeometryShaderFlags_OffsetTargetIndexByViewportIndex = 0x04,
        FastGeometryShaderFlags_StrictApiOrder                   = 0x08
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(FastGeometryShaderFlags)

    struct CustomSemantic
    {
        enum Type
        {
            Undefined = 0,
            XRight = 1,
            ViewportMask = 2
        };

        Type type;
        StringView name;
    };

    struct ShaderDesc
    {
        ShaderType shaderType = ShaderType_None;
        StringView debugName;
        StringView entryName = "main";

        int hlslExtensionsUAV = -1;

        bool useSpecificShaderExt = false;
        uint32 numCustomSemantics = 0;
        CustomSemantic* pCustomSemantics = nullptr;

        FastGeometryShaderFlags fastGSFlags = FastGeometryShaderFlags(0);
        uint32* pCoordinateSwizzling = nullptr;
    };

    struct ShaderSpecialization
    {
        uint32 constantID = 0;
        union
        {
            uint32 u = 0;
            int32 i;
            float f;
        } value;

        static ShaderSpecialization UInt32(uint32 constantID, uint32 u)
        {
            ShaderSpecialization s;
            s.constantID = constantID;
            s.value.u = u;
            return s;
        }

        static ShaderSpecialization Int32(uint32 constantID, int32 i)
        {
            ShaderSpecialization s;
            s.constantID = constantID;
            s.value.i = i;
            return s;
        }

        static ShaderSpecialization Float(uint32 constantID, float f)
        {
            ShaderSpecialization s;
            s.constantID = constantID;
            s.value.f = f;
            return s;
        }
    };

    struct Shader;
    uint32 AddRef(Shader* resource);
    uint32 Release(Shader* resource);

    [[nodiscard]] const ShaderDesc& GetDesc(Shader* shader);
    void GetBytecode(Shader* shader, const void** ppBytecode, size_t* pSize);

    using ShaderHandle = RefCountPtr<Shader>;

    //////////////////////////////////////////////////////////////////////////
    // Shader Library
    //////////////////////////////////////////////////////////////////////////

    struct ShaderLibrary;
    uint32 AddRef(ShaderLibrary* resource);
    uint32 Release(ShaderLibrary* resource);

    void GetBytecode(ShaderLibrary* shaderLibrary, const void** ppBytecode, size_t* pSize);
    ShaderHandle GetShader(ShaderLibrary* shaderLibrary, const char* entryName, ShaderType shaderType);

    using ShaderLibraryHandle = RefCountPtr<ShaderLibrary>;

    //////////////////////////////////////////////////////////////////////////
    // Blend State
    //////////////////////////////////////////////////////////////////////////

    enum BlendFactor : uint8
    {
        BlendFactor_Zero = 1,
        BlendFactor_One = 2,
        BlendFactor_SrcColor = 3,
        BlendFactor_InvSrcColor = 4,
        BlendFactor_SrcAlpha = 5,
        BlendFactor_InvSrcAlpha = 6,
        BlendFactor_DstAlpha  = 7,
        BlendFactor_InvDstAlpha = 8,
        BlendFactor_DstColor = 9,
        BlendFactor_InvDstColor = 10,
        BlendFactor_SrcAlphaSaturate = 11,
        BlendFactor_ConstantColor = 14,
        BlendFactor_InvConstantColor = 15,
        BlendFactor_Src1Color = 16,
        BlendFactor_InvSrc1Color = 17,
        BlendFactor_Src1Alpha = 18,
        BlendFactor_InvSrc1Alpha = 19,

        // Vulkan names
        BlendFactor_OneMinusSrcColor = BlendFactor_InvSrcColor,
        BlendFactor_OneMinusSrcAlpha = BlendFactor_InvSrcAlpha,
        BlendFactor_OneMinusDstAlpha = BlendFactor_InvDstAlpha,
        BlendFactor_OneMinusDstColor = BlendFactor_InvDstColor,
        BlendFactor_OneMinusConstantColor = BlendFactor_InvConstantColor,
        BlendFactor_OneMinusSrc1Color = BlendFactor_InvSrc1Color,
        BlendFactor_OneMinusSrc1Alpha = BlendFactor_InvSrc1Alpha,
    };
    
    enum BlendOp : uint8
    {
        BlendOp_Add = 1,
        BlendOp_Subtract = 2,
        BlendOp_ReverseSubtract = 3,
        BlendOp_Min = 4,
        BlendOp_Max = 5
    };

    enum ColorMask : uint8
    {
        // These values are equal to their counterparts in DX11, DX12, and Vulkan.
        ColorMask_Red = 1,
        ColorMask_Green = 2,
        ColorMask_Blue = 4,
        ColorMask_Alpha = 8,
        ColorMask_All = 0xF
    };

    NVRHI_ENUM_CLASS_FLAG_OPERATORS(ColorMask)

    struct BlendState
    {
        struct RenderTarget
        {
            bool        blendEnable = false;
            BlendFactor srcBlend = BlendFactor_One;
            BlendFactor destBlend = BlendFactor_Zero;
            BlendOp     blendOp = BlendOp_Add;
            BlendFactor srcBlendAlpha = BlendFactor_One;
            BlendFactor destBlendAlpha = BlendFactor_Zero;
            BlendOp     blendOpAlpha = BlendOp_Add;
            ColorMask   colorWriteMask = ColorMask_All;

            [[nodiscard]] NVRHI_API bool UsesConstantColor() const;

            constexpr bool operator==(const RenderTarget& other) const
            {
                return blendEnable == other.blendEnable
                    && srcBlend == other.srcBlend
                    && destBlend == other.destBlend
                    && blendOp == other.blendOp
                    && srcBlendAlpha == other.srcBlendAlpha
                    && destBlendAlpha == other.destBlendAlpha
                    && blendOpAlpha == other.blendOpAlpha
                    && colorWriteMask == other.colorWriteMask;
            }

            constexpr bool operator!=(const RenderTarget& other) const
            {
                return !(*this == other);
            }
        };

        RenderTarget targets[c_MaxRenderTargets];
        bool alphaToCoverageEnable = false;

        [[nodiscard]] bool UsesConstantColor(uint32 numTargets) const;

        constexpr bool operator==(const BlendState& other) const
        {
            if (alphaToCoverageEnable != other.alphaToCoverageEnable)
                return false;

            for (uint32 i = 0; i < c_MaxRenderTargets; ++i)
            {
                if (targets[i] != other.targets[i])
                    return false;
            }

            return true;
        }

        constexpr bool operator!=(const BlendState& other) const
        {
            return !(*this == other);
        }
    };

    //////////////////////////////////////////////////////////////////////////
    // Raster State
    //////////////////////////////////////////////////////////////////////////

    enum RasterFillMode : uint8
    {
        RasterFillMode_Solid,
        RasterFillMode_Wireframe,

        // Vulkan names
        RasterFillMode_Fill = RasterFillMode_Solid,
        RasterFillMode_Line = RasterFillMode_Wireframe
    };

    enum RasterCullMode : uint8
    {
        RasterCullMode_Back,
        RasterCullMode_Front,
        RasterCullMode_None
    };

    struct RasterState
    {
        RasterFillMode fillMode = RasterFillMode_Solid;
        RasterCullMode cullMode = RasterCullMode_Back;
        bool frontCounterClockwise = false;
        bool depthClipEnable = false;
        bool scissorEnable = false;
        bool multisampleEnable = false;
        bool antialiasedLineEnable = false;
        int depthBias = 0;
        float depthBiasClamp = 0.f;
        float slopeScaledDepthBias = 0.f;

        // Extended rasterizer state supported by Maxwell
        // In D3D11, use NvAPI_D3D11_CreateRasterizerState to create such rasterizer state.
        uint8 forcedSampleCount = 0;
        bool programmableSamplePositionsEnable = false;
        bool conservativeRasterEnable = false;
        bool quadFillEnable = false;
        char samplePositionsX[16]{};
        char samplePositionsY[16]{};
    };

    constexpr void SetSamplePositions(RasterState& state, const char* x, const char* y, int count) { for (int i = 0; i < count; i++) { state.samplePositionsX[i] = x[i]; state.samplePositionsY[i] = y[i]; } }

    //////////////////////////////////////////////////////////////////////////
    // Depth Stencil State
    //////////////////////////////////////////////////////////////////////////
    
    enum StencilOp : uint8
    {
        StencilOp_Keep = 1,
        StencilOp_Zero = 2,
        StencilOp_Replace = 3,
        StencilOp_IncrementAndClamp = 4,
        StencilOp_DecrementAndClamp = 5,
        StencilOp_Invert = 6,
        StencilOp_IncrementAndWrap = 7,
        StencilOp_DecrementAndWrap = 8
    };

    enum ComparisonFunc : uint8
    {
        ComparisonFunc_Never = 1,
        ComparisonFunc_Less = 2,
        ComparisonFunc_Equal = 3,
        ComparisonFunc_LessOrEqual = 4,
        ComparisonFunc_Greater = 5,
        ComparisonFunc_NotEqual = 6,
        ComparisonFunc_GreaterOrEqual = 7,
        ComparisonFunc_Always = 8
    };

    struct DepthStencilState
    {
        struct StencilOpDesc
        {
            StencilOp failOp = StencilOp_Keep;
            StencilOp depthFailOp = StencilOp_Keep;
            StencilOp passOp = StencilOp_Keep;
            ComparisonFunc stencilFunc = ComparisonFunc_Always;
        };

        bool            depthTestEnable = true;
        bool            depthWriteEnable = true;
        ComparisonFunc  depthFunc = ComparisonFunc_Less;
        bool            stencilEnable = false;
        uint8         stencilReadMask = 0xff;
        uint8         stencilWriteMask = 0xff;
        uint8         stencilRefValue = 0;
        bool            dynamicStencilRef = false;
        StencilOpDesc   frontFaceStencil;
        StencilOpDesc   backFaceStencil;
    };

    //////////////////////////////////////////////////////////////////////////
    // Viewport State
    //////////////////////////////////////////////////////////////////////////
    
    struct ViewportState
    {
        //These are in pixels
        // note: you can only set each of these either in the PSO or per draw call in DrawArguments
        // it is not legal to have the same state set in both the PSO and DrawArguments
        // leaving these vectors empty means no state is set
        StaticArray<Viewport, c_MaxViewports> viewports;
        StaticArray<Rect, c_MaxViewports> scissorRects;

        void AddViewportAndScissorRect(const Viewport& v) { ArrayPush(viewports, v); ArrayPush(scissorRects, Rect(v)); }
    };

    //////////////////////////////////////////////////////////////////////////
    // Sampler
    //////////////////////////////////////////////////////////////////////////

    enum SamplerAddressMode : uint8
    {
        // D3D names
        SamplerAddressMode_Clamp,
        SamplerAddressMode_Wrap,
        SamplerAddressMode_Border,
        SamplerAddressMode_Mirror,
        SamplerAddressMode_MirrorOnce,

        // Vulkan names
        SamplerAddressMode_ClampToEdge = SamplerAddressMode_Clamp,
        SamplerAddressMode_Repeat = SamplerAddressMode_Wrap,
        SamplerAddressMode_ClampToBorder = SamplerAddressMode_Border,
        SamplerAddressMode_MirroredRepeat = SamplerAddressMode_Mirror,
        SamplerAddressMode_MirrorClampToEdge = SamplerAddressMode_MirrorOnce
    };

    enum SamplerReductionType : uint8
    {
        SamplerReductionType_Standard,
        SamplerReductionType_Comparison,
        SamplerReductionType_Minimum,
        SamplerReductionType_Maximum
    };

    struct SamplerDesc
    {
        Color borderColor = 1.f;
        float maxAnisotropy = 1.f;
        float mipBias = 0.f;

        bool minFilter = true;
        bool magFilter = true;
        bool mipFilter = true;
        SamplerAddressMode addressU = SamplerAddressMode_Clamp;
        SamplerAddressMode addressV = SamplerAddressMode_Clamp;
        SamplerAddressMode addressW = SamplerAddressMode_Clamp;
        SamplerReductionType reductionType = SamplerReductionType_Standard;
    };

    struct Sampler;
    uint32 AddRef(Sampler* resource);
    uint32 Release(Sampler* resource);

    [[nodiscard]] const SamplerDesc& GetDesc(Sampler* sampler);

    using SamplerHandle = RefCountPtr<Sampler>;
    
    //////////////////////////////////////////////////////////////////////////
    // Framebuffer
    //////////////////////////////////////////////////////////////////////////

    struct FramebufferAttachment
    {
        Texture* texture = nullptr;
        TextureSubresourceSet subresources = TextureSubresourceSet(0, 1, 0, 1);
        Format format = Format_UNKNOWN;
        bool isReadOnly = false;

        [[nodiscard]] bool Valid() const { return texture != nullptr; }
    };

    constexpr void SetArraySlice(FramebufferAttachment& attachment, ArraySlice index) { attachment.subresources.baseArraySlice = index; attachment.subresources.numArraySlices = 1; }
    constexpr void SetMipLevel(FramebufferAttachment& attachment, MipLevel level) { attachment.subresources.baseMipLevel = level; attachment.subresources.numMipLevels = 1; }

    struct FramebufferDesc
    {
        StaticArray<FramebufferAttachment, c_MaxRenderTargets> colorAttachments;
        FramebufferAttachment depthAttachment;
        FramebufferAttachment shadingRateAttachment;
    };

    // Describes the parameters of a framebuffer that can be used to determine if a given framebuffer
    // is compatible with a certain graphics or meshlet pipeline object. All fields of FramebufferInfo
    // must match between the framebuffer and the pipeline for them to be compatible.
    struct FramebufferInfo
    {
        StaticArray<Format, c_MaxRenderTargets> colorFormats;
        Format depthFormat = Format_UNKNOWN;
        uint32 sampleCount = 1;
        uint32 sampleQuality = 0;

        FramebufferInfo() = default;
        NVRHI_API FramebufferInfo(const FramebufferDesc& desc);
        
        bool operator==(const FramebufferInfo& other) const
        {
            return FormatsEqual(colorFormats, other.colorFormats)
                && depthFormat == other.depthFormat
                && sampleCount == other.sampleCount
                && sampleQuality == other.sampleQuality;
        }
        bool operator!=(const FramebufferInfo& other) const { return !(*this == other); }

        static bool FormatsEqual(const StaticArray<Format, c_MaxRenderTargets>& a, const StaticArray<Format, c_MaxRenderTargets>& b)
        {
            if (a.size != b.size) return false;
            for (size_t i = 0; i < a.size; i++) if (a[i] != b[i]) return false;
            return true;
        }
    };

    // An extended version of FramebufferInfo that also contains the framebuffer dimensions.
    struct FramebufferInfoEx : FramebufferInfo
    {
        uint32 width = 0;
        uint32 height = 0;
        uint32 arraySize = 1;

        FramebufferInfoEx() = default;
        NVRHI_API FramebufferInfoEx(const FramebufferDesc& desc);

        [[nodiscard]] Viewport GetViewport(float minZ = 0.f, float maxZ = 1.f) const
        {
            return Viewport(0.f, float(width), 0.f, float(height), minZ, maxZ);
        }
    };

    struct Framebuffer;
    uint32 AddRef(Framebuffer* resource);
    uint32 Release(Framebuffer* resource);

    [[nodiscard]] const FramebufferDesc& GetDesc(Framebuffer* framebuffer);
    [[nodiscard]] const FramebufferInfoEx& GetFramebufferInfo(Framebuffer* framebuffer);

    using FramebufferHandle = RefCountPtr<Framebuffer>;

    namespace RT
    {
        //////////////////////////////////////////////////////////////////////////
        // rt::OpacityMicromap
        //////////////////////////////////////////////////////////////////////////

        enum OpacityMicromapFormat
        {
            OpacityMicromapFormat_OC1_2_State = 1,
            OpacityMicromapFormat_OC1_4_State = 2,
        };

        enum OpacityMicromapBuildFlags : uint8
        {
            OpacityMicromapBuildFlags_None = 0,
            OpacityMicromapBuildFlags_FastTrace = 1,
            OpacityMicromapBuildFlags_FastBuild = 2,
            OpacityMicromapBuildFlags_AllowCompaction = 4
        };

        NVRHI_ENUM_CLASS_FLAG_OPERATORS(OpacityMicromapBuildFlags)

        struct OpacityMicromapUsageCount
        {
            // Number of OMMs with the specified subdivision level and format.
            uint32 count;
            // Micro triangle count is 4^N, where N is the subdivision level.
            uint32 subdivisionLevel;
            // OMM input sub format.
            OpacityMicromapFormat format;
        };

        struct OpacityMicromapDesc
        {
            StringView debugName;
            bool trackLiveness = true;

            // OMM flags. Applies to all OMMs in array.
            OpacityMicromapBuildFlags flags;
            // OMM counts for each subdivision level and format combination in the inputs.
            Slice<OpacityMicromapUsageCount> counts;

            // Base pointer for raw OMM input data.
            // Individual OMMs must be 1B aligned, though natural alignment is recommended.
            // It's also recommended to try to organize OMMs together that are expected to be used spatially close together.
            Buffer* inputBuffer = nullptr;
            uint64 inputBufferOffset = 0;

            // One NVAPI_D3D12_RAYTRACING_OPACITY_MICROMAP_DESC entry per OMM.
            Buffer* perOmmDescs = nullptr;
            uint64 perOmmDescsOffset = 0;
        };

        struct OpacityMicromap;
        uint32 AddRef(OpacityMicromap* resource);
        uint32 Release(OpacityMicromap* resource);

        [[nodiscard]] const OpacityMicromapDesc& GetDesc(OpacityMicromap* opacityMicromap);
        [[nodiscard]] bool IsCompacted(OpacityMicromap* opacityMicromap);
        [[nodiscard]] uint64 GetDeviceAddress(OpacityMicromap* opacityMicromap);

        using OpacityMicromapHandle = RefCountPtr<OpacityMicromap>;

        //////////////////////////////////////////////////////////////////////////
        // rt::AccelStruct
        //////////////////////////////////////////////////////////////////////////

        struct AccelStruct;

        using AffineTransform = float[12];

        constexpr AffineTransform c_IdentityTransform = {
        //  +----+----+---------  rotation and scaling
        //  v    v    v
            1.f, 0.f, 0.f, 0.f,
            0.f, 1.f, 0.f, 0.f,
            0.f, 0.f, 1.f, 0.f
        //                 ^
        //                 +----  translation
        };

        enum GeometryFlags : uint8
        {
            GeometryFlags_None = 0,
            GeometryFlags_Opaque = 1,
            GeometryFlags_NoDuplicateAnyHitInvocation = 2
        };

        NVRHI_ENUM_CLASS_FLAG_OPERATORS(GeometryFlags)

        enum GeometryType : uint8
        {
            GeometryType_Triangles = 0,
            GeometryType_AABBs = 1,
            GeometryType_Spheres = 2,
            GeometryType_Lss = 3
        };

        struct GeometryAABB
        {
            float minX;
            float minY;
            float minZ;
            float maxX;
            float maxY;
            float maxZ;
        };

        struct GeometryTriangles
        {
            Buffer* indexBuffer = nullptr;   // make sure the first 2 fields in all Geometry 
            Buffer* vertexBuffer = nullptr;  // structs are Buffer* for easier debugging
            Format indexFormat = Format_UNKNOWN;
            Format vertexFormat = Format_UNKNOWN; // See D3D12_RAYTRACING_GEOMETRY_TRIANGLES_DESC for accepted formats and how they are interpreted
            uint64 indexOffset = 0;
            uint64 vertexOffset = 0;
            uint32 indexCount = 0;
            uint32 vertexCount = 0;
            uint32 vertexStride = 0;

            OpacityMicromap* opacityMicromap = nullptr;
            Buffer* ommIndexBuffer = nullptr;
            uint64 ommIndexBufferOffset = 0;
            Format ommIndexFormat = Format_UNKNOWN;
            const OpacityMicromapUsageCount* pOmmUsageCounts = nullptr;
            uint32 numOmmUsageCounts = 0;
        };

        struct GeometryAABBs
        {
            Buffer* buffer = nullptr;
            Buffer* unused = nullptr;
            uint64 offset = 0;
            uint32 count = 0;
            uint32 stride = 0;
        };

        struct GeometrySpheres
        {
            Buffer* indexBuffer = nullptr;
            Buffer* vertexBuffer = nullptr;
            Format indexFormat = Format_UNKNOWN;
            Format vertexPositionFormat = Format_UNKNOWN;
            Format vertexRadiusFormat = Format_UNKNOWN;
            uint64 indexOffset = 0;
            uint64 vertexPositionOffset = 0;
            uint64 vertexRadiusOffset = 0;
            uint32 indexCount = 0;
            uint32 vertexCount = 0;
            uint32 indexStride = 0;
            uint32 vertexPositionStride = 0;
            uint32 vertexRadiusStride = 0;
        };

        enum GeometryLssPrimitiveFormat : uint8
        {
            GeometryLssPrimitiveFormat_List = 0,
            GeometryLssPrimitiveFormat_SuccessiveImplicit = 1
        };

        enum GeometryLssEndcapMode : uint8
        {
            GeometryLssEndcapMode_None = 0,
            GeometryLssEndcapMode_Chained = 1
        };

        struct GeometryLss
        {
            Buffer* indexBuffer = nullptr;
            Buffer* vertexBuffer = nullptr;
            Format indexFormat = Format_UNKNOWN;
            Format vertexPositionFormat = Format_UNKNOWN;
            Format vertexRadiusFormat = Format_UNKNOWN;
            uint64 indexOffset = 0;
            uint64 vertexPositionOffset = 0;
            uint64 vertexRadiusOffset = 0;
            uint32 indexCount = 0;
            uint32 primitiveCount = 0;
            uint32 vertexCount = 0;
            uint32 indexStride = 0;
            uint32 vertexPositionStride = 0;
            uint32 vertexRadiusStride = 0;
            GeometryLssPrimitiveFormat primitiveFormat = GeometryLssPrimitiveFormat_List;
            GeometryLssEndcapMode endcapMode = GeometryLssEndcapMode_None;
        };

        struct GeometryDesc
        {
            union GeomTypeUnion
            {
                GeometryTriangles triangles;
                GeometryAABBs aabbs;
                GeometrySpheres spheres;
                GeometryLss lss;
            } geometryData;

            bool useTransform = false;
            AffineTransform transform{};
            GeometryFlags flags = GeometryFlags_None;
            GeometryType geometryType = GeometryType_Triangles;

            GeometryDesc() : geometryData{} { }

            void SetTransform(const AffineTransform& value) { memcpy(&transform, &value, sizeof(AffineTransform)); useTransform = true; }
            void SetTriangles(const GeometryTriangles& value) { geometryData.triangles = value; geometryType = GeometryType_Triangles; }
            void SetAABBs(const GeometryAABBs& value) { geometryData.aabbs = value; geometryType = GeometryType_AABBs; }
            void SetSpheres(const GeometrySpheres& value) { geometryData.spheres = value; geometryType = GeometryType_Spheres; }
            void SetLss(const GeometryLss& value) { geometryData.lss = value; geometryType = GeometryType_Lss; }
        };
        
        enum InstanceFlags : unsigned
        {
            InstanceFlags_None = 0,
            InstanceFlags_TriangleCullDisable = 1,
            InstanceFlags_TriangleFrontCounterclockwise = 2,
            InstanceFlags_ForceOpaque = 4,
            InstanceFlags_ForceNonOpaque = 8,
            InstanceFlags_ForceOMM2State = 16,
            InstanceFlags_DisableOMMs = 32,
        };

        NVRHI_ENUM_CLASS_FLAG_OPERATORS(InstanceFlags)

        struct InstanceDesc
        {
            AffineTransform transform;
            unsigned instanceID : 24;
            unsigned instanceMask : 8;
            unsigned instanceContributionToHitGroupIndex : 24;
            InstanceFlags flags : 8;
            union
            {
                AccelStruct* bottomLevelAS; // for buildTopLevelAccelStruct
                uint64 blasDeviceAddress;  // for buildTopLevelAccelStructFromBuffer - use AccelStruct::getDeviceAddress()
            };

            InstanceDesc()  // NOLINT(cppcoreguidelines-pro-type-member-init)
                : instanceID(0)
                , instanceMask(0)
                , instanceContributionToHitGroupIndex(0)
                , flags(InstanceFlags_None)
                , bottomLevelAS(nullptr)
            {
                SetTransform(c_IdentityTransform);
            }

            void SetTransform(const AffineTransform& value) { memcpy(&transform, &value, sizeof(AffineTransform)); }
        };

        static_assert(sizeof(InstanceDesc) == 64, "sizeof(InstanceDesc) is supposed to be 64 bytes");
        static_assert(sizeof(IndirectInstanceDesc) == sizeof(InstanceDesc));

        enum AccelStructBuildFlags : uint8
        {
            AccelStructBuildFlags_None = 0,
            AccelStructBuildFlags_AllowUpdate = 1,
            AccelStructBuildFlags_AllowCompaction = 2,
            AccelStructBuildFlags_PreferFastTrace = 4,
            AccelStructBuildFlags_PreferFastBuild = 8,
            AccelStructBuildFlags_MinimizeMemory = 0x10,
            AccelStructBuildFlags_PerformUpdate = 0x20,

            // Removes the errors or warnings that NVRHI validation layer issues when a TLAS
            // includes an instance that points at a NULL BLAS or has a zero instance mask.
            // Only affects the validation layer, doesn't translate to Vk/DX12 AS build flags.
            AccelStructBuildFlags_AllowEmptyInstances = 0x80
        };

        NVRHI_ENUM_CLASS_FLAG_OPERATORS(AccelStructBuildFlags)

        struct AccelStructPrebuildInfo
        {
            uint64 resultBytes = 0;
            uint64 scratchBytes = 0;
            uint64 updateScratchBytes = 0;
        };

        struct AccelStructDesc
        {
            size_t topLevelMaxInstances = 0; // only applies when isTopLevel = true
            Slice<GeometryDesc> bottomLevelGeometries; // only applies when isTopLevel = false
            AccelStructBuildFlags buildFlags = AccelStructBuildFlags_None;
            StringView debugName;
            bool trackLiveness = true;
            bool isTopLevel = false;
            bool isVirtual = false;
        };

        inline void SetTopLevelMaxInstances(AccelStructDesc& desc, size_t value) { desc.topLevelMaxInstances = value; desc.isTopLevel = true; }

        //////////////////////////////////////////////////////////////////////////
        // rt::AccelStruct
        //////////////////////////////////////////////////////////////////////////

        struct AccelStruct;
        uint32 AddRef(AccelStruct* resource);
        uint32 Release(AccelStruct* resource);

        [[nodiscard]] const AccelStructDesc& GetDesc(AccelStruct* accelStruct);
        [[nodiscard]] bool IsCompacted(AccelStruct* accelStruct);
        [[nodiscard]] uint64 GetDeviceAddress(AccelStruct* accelStruct);

        using AccelStructHandle = RefCountPtr<AccelStruct>;

        //////////////////////////////////////////////////////////////////////////
        // Clusters
        //////////////////////////////////////////////////////////////////////////
        namespace Cluster
        {
            enum OperationType : uint8
            {
                OperationType_Move,                      // Moves CLAS, CLAS Templates, or Cluster BLAS
                OperationType_ClasBuild,                 // Builds CLAS from clusters of triangles
                OperationType_ClasBuildTemplates,        // Builds CLAS templates from triangles
                OperationType_ClasInstantiateTemplates,  // Instantiates CLAS templates
                OperationType_BlasBuild                  // Builds Cluster BLAS from CLAS
            };

            enum OperationMoveType : uint8
            {
                OperationMoveType_BottomLevel,   // Moved objects are Clustered BLAS
                OperationMoveType_ClusterLevel,  // Moved objects are CLAS
                OperationMoveType_Template       // Moved objects are Cluster Templates
            };

            enum OperationMode : uint8
            {
                OperationMode_ImplicitDestinations,  // Provide total buffer space, driver places results within, returns VAs and actual sizes
                OperationMode_ExplicitDestinations,  // Provide individual target VAs, driver places them there, returns actual sizes
                OperationMode_GetSizes               // Get minimum size per element
            };

            enum OperationFlags : uint8
            {
                OperationFlags_None = 0x0,
                OperationFlags_FastTrace = 0x1,
                OperationFlags_FastBuild = 0x2,
                OperationFlags_NoOverlap = 0x4,
                OperationFlags_AllowOMM = 0x8
            };
            NVRHI_ENUM_CLASS_FLAG_OPERATORS(OperationFlags);

            enum OperationIndexFormat : uint8
            {
                OperationIndexFormat_IndexFormat8bit = 1,
                OperationIndexFormat_IndexFormat16bit = 2,
                OperationIndexFormat_IndexFormat32bit = 4
            };

            struct OperationSizeInfo
            {
                uint64 resultMaxSizeInBytes = 0;
                uint64 scratchSizeInBytes = 0;
            };

            struct OperationMoveParams
            {
                OperationMoveType type;
                uint32 maxBytes = 0;
            };

            struct OperationClasBuildParams
            {
                // One of RG32_FLOAT, RGB32_FLOAT, RG16_FLOAT, RG16_UNORM, RG16_SNORM, RG8_UNORM, RG8_SNORM
                // or R10G10B10A2_UNORM. Two-component formats take 0 for Z.
                Format vertexFormat = Format_RGB32_FLOAT;

                // Index of the last geometry in a single CLAS
                uint32 maxGeometryIndex = 0;

                // Maximum number of unique geometries in a single CLAS
                uint32 maxUniqueGeometryCount = 1;

                // Maximum number of triangles in a single CLAS
                uint32 maxTriangleCount = 0;

                // Maximum number of vertices in a single CLAS
                uint32 maxVertexCount = 0;

                // Maximum number of triangles summed over all CLAS (in the current cluster operation)
                uint32 maxTotalTriangleCount = 0;

                // Maximum number of vertices summed over all CLAS (in the current cluster operation)
                uint32 maxTotalVertexCount = 0;

                // Minimum number of bits to be truncated in vertex positions across all CLAS (in the current cluster operation)
                uint32 minPositionTruncateBitCount = 0;

                // Maximum number of opacity micromaps referenced by a single CLAS. Must be non-zero
                // when OperationFlags::AllowOMM is set. Only the DXR cluster API reads it.
                uint32 maxOpacityMicromapIndexCount = 0;

                // Index format of every argument's index buffer. Only the DXR cluster API reads it: NVAPI and
                // Vulkan take indexFormat from each argument, so a DXR cluster operation cannot mix
                // index formats across arguments.
                OperationIndexFormat indexFormat = OperationIndexFormat_IndexFormat32bit;
            };

            struct OperationBlasBuildParams
            {
                // Maximum number of CLAS references in a single BLAS
                uint32 maxClasPerBlasCount = 0;

                // Maximum number of CLAS references summed over all BLAS (in the current cluster operation)
                uint32 maxTotalClasCount = 0;
            };

            // Params that can be used to getClusterOperationSizeInfo on this shared struct before passing to executeMultiIndirectClusterOperation
            struct OperationParams
            {
                // Maximum number of acceleration structures (or templates) to build/instantiate/move
                uint32 maxArgCount = 0;

                OperationType type;
                OperationMode mode;
                OperationFlags flags;

                OperationMoveParams move;
                OperationClasBuildParams clas;
                OperationBlasBuildParams blas;
            };

            struct OperationDesc
            {
                OperationParams params;

                uint64 scratchSizeInBytes = 0;                        // Size of scratch resource returned by getClusterOperationSizeInfo() scratchSizeInBytes 

                // Input Resources
                Buffer* inIndirectArgCountBuffer = nullptr;            // Buffer containing the number of AS to build, instantiate, or move
                uint64 inIndirectArgCountOffsetInBytes = 0;           // Offset (in bytes) to where the count is in the inIndirectArgCountBuffer 
                Buffer* inIndirectArgsBuffer = nullptr;                // Buffer of descriptor array of format IndirectTriangleClasArgs, IndirectTriangleTemplateArgs, IndirectInstantiateTemplateArgs (nv:: or dxr:: layout, see ClusterApi)
                uint64 inIndirectArgsOffsetInBytes = 0;               // Offset (in bytes) to where the descriptor array starts inIndirectArgsBuffer

                // In/Out Resources
                Buffer* inOutAddressesBuffer = nullptr;                // Array of addresses of CLAS, CLAS Templates, or BLAS
                uint64 inOutAddressesOffsetInBytes = 0;               // Offset (in bytes) to where the addresses array starts in inOutAddressesBuffer

                // Output Resources
                Buffer* outSizesBuffer = nullptr;                      // Sizes (in bytes) of CLAS, CLAS Templates, or BLAS
                uint64 outSizesOffsetInBytes = 0;                     // Offset (in bytes) to where the output sizes array starts in outSizesBuffer
                Buffer* outAccelerationStructuresBuffer = nullptr;     // Destination buffer for CLAS, CLAS Template, or BLAS data. Size must be calculated with getOperationSizeInfo or with the outSizesBuffer result of OperationMode::GetSizes
                uint64 outAccelerationStructuresOffsetInBytes = 0;    // Offset (in bytes) to where the output acceleration structures starts in outAccelerationStructuresBuffer
            };
        } // namespace cluster
    }

    //////////////////////////////////////////////////////////////////////////
    // Binding Layouts
    //////////////////////////////////////////////////////////////////////////

    // identifies the underlying resource type in a binding
    enum ResourceType : uint8
    {
        ResourceType_None,
        ResourceType_Texture_SRV,
        ResourceType_Texture_UAV,
        ResourceType_TypedBuffer_SRV,
        ResourceType_TypedBuffer_UAV,
        ResourceType_StructuredBuffer_SRV,
        ResourceType_StructuredBuffer_UAV,
        ResourceType_RawBuffer_SRV,
        ResourceType_RawBuffer_UAV,
        ResourceType_ConstantBuffer,
        ResourceType_VolatileConstantBuffer,
        ResourceType_Sampler,
        ResourceType_RayTracingAccelStruct,
        ResourceType_PushConstants,
        ResourceType_SamplerFeedbackTexture_UAV,

        ResourceType_Count
    };

    struct BindingLayoutItem
    {
        uint32 slot;

        ResourceType type : 8;
        uint8 unused : 8;
        // Push constant byte size when (type == PushConstants)
        // Descriptor array size (1 or more) for all other resource types
        // Must be 1 for VolatileConstantBuffer
        uint16 size : 16;

        bool operator==(const BindingLayoutItem& b) const
        {
            return slot == b.slot
                && type == b.type
                && size == b.size;
        }
        bool operator!=(const BindingLayoutItem& b) const { return !(*this == b); }

        uint32 GetArraySize() const { return (type == ResourceType_PushConstants) ? 1 : size; }

        // Helper functions for strongly typed initialization
#define NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(TYPE) /* NOLINT(cppcoreguidelines-macro-usage) */ \
        static BindingLayoutItem TYPE(const uint32 slot) { \
            BindingLayoutItem result{}; \
            result.slot = slot; \
            result.type = ResourceType_##TYPE; \
            result.size = 1; \
            return result; }

        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(Texture_SRV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(Texture_UAV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(TypedBuffer_SRV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(TypedBuffer_UAV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(StructuredBuffer_SRV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(StructuredBuffer_UAV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(RawBuffer_SRV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(RawBuffer_UAV)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(ConstantBuffer)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(VolatileConstantBuffer)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(Sampler)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(RayTracingAccelStruct)
        NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER(SamplerFeedbackTexture_UAV)

        static BindingLayoutItem PushConstants(const uint32 slot, const size_t size)
        {
            BindingLayoutItem result{};
            result.slot = slot;
            result.type = ResourceType_PushConstants;
            result.size = uint16(size);
            return result;
        }
#undef NVRHI_BINDING_LAYOUT_ITEM_INITIALIZER
    };

    // verify the packing of BindingLayoutItem for good alignment
    static_assert(sizeof(BindingLayoutItem) == 8, "sizeof(BindingLayoutItem) is supposed to be 8 bytes");

    // Describes compile-time settings for HLSL -> SPIR-V register allocation.
    struct VulkanBindingOffsets
    {
        uint32 shaderResource = 0;
        uint32 sampler = 128;
        uint32 constantBuffer = 256;
        uint32 unorderedAccess = 384;
    };

    struct BindingLayoutDesc
    {
        ShaderType visibility = ShaderType_None;

        // On DX11, the registerSpace is ignored, and all bindings are placed in the same space.
        // On DX12, it controls the register space of the bindings.
        // On Vulkan, DXC maps register spaces to descriptor sets by default, so this can be used to
        // determine the descriptor set index for the binding layout.
        // In order to use this behavior, you must set `registerSpaceIsDescriptorSet` to true. See below.
        uint32 registerSpace = 0;

        // This flag controls the behavior for pipelines that use multiple binding layouts.
        // It must be set to the same value for _all_ of the binding layouts in a pipeline.
        // - When it's set to `false`, the `registerSpace` parameter only affects the DX12 implementation,
        //   and the validation layer will report an error when non-zero `registerSpace` is used with other APIs.
        // - When it's set to `true` the parameter also affects the Vulkan implementation, allowing any
        //   layout to occupy any register space or descriptor set, regardless of their order in the pipeline.
        //   However, a consequence of DXC mapping the descriptor set index to register space is that you may
        //   not have more than one `BindingLayout` using the same `registerSpace` value in the same pipeline.
        // - When it's set to different values for the layouts in a pipeline, the validation layer will report
        //   an error.
        bool registerSpaceIsDescriptorSet = false;

        Slice<BindingLayoutItem> bindings;
        VulkanBindingOffsets bindingOffsets;
    };

    // Sets both registerSpace and registerSpaceIsDescriptorSet
    inline void SetRegisterSpaceAndDescriptorSet(BindingLayoutDesc& desc, uint32 value) { desc.registerSpace = value; desc.registerSpaceIsDescriptorSet = true; }

    // Bindless layouts allow applications to attach a descriptor table to an unbounded
    // resource array in the shader. The size of the array is not known ahead of time.
    // The same table can be bound to multiple register spaces on DX12, in order to 
    // access different types of resources stored in the table through different arrays.
    // The `registerSpaces` vector specifies which spaces will the table be bound to,
    // with the table type (SRV or UAV) derived from the resource type assigned to each space.
    struct BindlessLayoutDesc
    {
        // BindlessDescriptorType bridges the DX12 and Vulkan in supporting HLSL ResourceDescriptorHeap and SamplerDescriptorHeap
        // For DX12: 
        // - MutableSrvUavCbv, MutableCounters will enable D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED for the Root Signature
        // - MutableSampler will enable D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED for the Root Signature
        // - The BindingLayout will be ignored in terms of setting a descriptor set. DescriptorIndexing should use GetDescriptorIndexInHeap()
        // For Vulkan:
        // - The type corresponds to the SPIR-V bindings which map to ResourceDescriptorHeap and SamplerDescriptorHeap
        // - The shader needs to be compiled with the same descriptor set index as is passed into setState
        // https://github.com/microsoft/DirectXShaderCompiler/blob/main/docs/SPIR-V.rst#resourcedescriptorheaps-samplerdescriptorheaps
        enum LayoutType
        {
            LayoutType_Immutable = 0,     // Must use registerSpaces to define a fixed descriptor type

            LayoutType_MutableSrvUavCbv,  // Corresponds to SPIR-V binding -fvk-bind-resource-heap (Counter resources ResourceDescriptorHeap)
                                          // Valid descriptor types: Texture_SRV, Texture_UAV, TypedBuffer_SRV, TypedBuffer_UAV,
                                          // StructuredBuffer_SRV, StructuredBuffer_UAV, RawBuffer_SRV, RawBuffer_UAV, ConstantBuffer

            LayoutType_MutableCounters,   // Corresponds to SPIR-V binding -fvk-bind-counter-heap (Counter resources accessed via ResourceDescriptorHeap)
                                          // Valid descriptor types: StructuredBuffer_UAV

            LayoutType_MutableSampler,    // Corresponds to SPIR-V binding -fvk-bind-sampler-heap (SamplerDescriptorHeap)
                                          // Valid descriptor types: Sampler
        };

        ShaderType visibility = ShaderType_None;
        uint32 firstSlot = 0;
        uint32 maxCapacity = 0;
        StaticArray<BindingLayoutItem, c_MaxBindlessRegisterSpaces> registerSpaces;

        LayoutType layoutType = LayoutType_Immutable;
    };

    struct BindingLayout;
    uint32 AddRef(BindingLayout* resource);
    uint32 Release(BindingLayout* resource);

    [[nodiscard]] const BindingLayoutDesc* GetDesc(BindingLayout* bindingLayout);           // returns nullptr for bindless layouts
    [[nodiscard]] const BindlessLayoutDesc* GetBindlessDesc(BindingLayout* bindingLayout);  // returns nullptr for regular layouts

    using BindingLayoutHandle = RefCountPtr<BindingLayout>;

    //////////////////////////////////////////////////////////////////////////
    // Binding Sets
    //////////////////////////////////////////////////////////////////////////

    struct BindingSetItem
    {
        void* resourceHandle; // the type is given by 'type'

        uint32 slot;

        // Specifies the index in a binding array.
        // Must be less than the 'size' property of the matching BindingLayoutItem.
        // - DX11/12: Effective binding slot index is calculated as (slot + arrayElement), i.e. arrays are flattened
        // - Vulkan: Descriptor arrays are used.
        // This behavior matches the behavior of HLSL resource array declarations when compiled with DXC.
        uint32 arrayElement;

        ResourceType type          : 8;
        TextureDimension dimension : 8; // valid for Texture_SRV, Texture_UAV
        Format format              : 8; // valid for Texture_SRV, Texture_UAV, Buffer_SRV, Buffer_UAV
        uint8 unused             : 8;

        // Packed ComponentMapping for Texture_SRV; 0 inherits the texture's
        // defaultComponentMapping. See resolveComponentMapping().
        uint16 overrideComponentMapping;
        uint16 unused2; // padding

        union
        {
            TextureSubresourceSet subresources; // valid for Texture_SRV, Texture_UAV
            BufferRange range; // valid for Buffer_SRV, Buffer_UAV, ConstantBuffer
            uint64 rawData[2];
        };

        // verify that the `subresources` and `range` have the same size and are covered by `rawData`
        static_assert(sizeof(TextureSubresourceSet) == 16, "sizeof(TextureSubresourceSet) is supposed to be 16 bytes");
        static_assert(sizeof(BufferRange) == 16, "sizeof(BufferRange) is supposed to be 16 bytes");

        bool operator==(const BindingSetItem& b) const
        {
            return resourceHandle == b.resourceHandle
                && slot == b.slot
                && type == b.type
                && dimension == b.dimension
                && format == b.format
                && overrideComponentMapping == b.overrideComponentMapping
                && rawData[0] == b.rawData[0]
                && rawData[1] == b.rawData[1];
        }

        bool operator!=(const BindingSetItem& b) const
        {
            return !(*this == b);
        }

        // Default constructor that doesn't initialize anything for performance:
        // BindingSetItem's are stored in large statically sized arrays.
        BindingSetItem() { }  // NOLINT(cppcoreguidelines-pro-type-member-init, modernize-use-equals-default)

        // Helper functions for strongly typed initialization

        static BindingSetItem None(uint32 slot = 0)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_None;
            result.resourceHandle = nullptr;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.rawData[0] = 0;
            result.rawData[1] = 0;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem Texture_SRV(uint32 slot, Texture* texture, Format format = Format_UNKNOWN,
            TextureSubresourceSet subresources = AllSubresources, TextureDimension dimension = TextureDimension_Unknown,
            uint16 overrideComponentMapping = c_ComponentMappingInherit)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_Texture_SRV;
            result.resourceHandle = texture;
            result.format = format;
            result.dimension = dimension;
            result.subresources = subresources;
            result.unused = 0;
            result.overrideComponentMapping = overrideComponentMapping;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem Texture_UAV(uint32 slot, Texture* texture, Format format = Format_UNKNOWN,
            TextureSubresourceSet subresources = TextureSubresourceSet(0, 1, 0, TextureSubresourceSet::AllArraySlices),
            TextureDimension dimension = TextureDimension_Unknown)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_Texture_UAV;
            result.resourceHandle = texture;
            result.format = format;
            result.dimension = dimension;
            result.subresources = subresources;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem TypedBuffer_SRV(uint32 slot, Buffer* buffer, Format format = Format_UNKNOWN, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_TypedBuffer_SRV;
            result.resourceHandle = buffer;
            result.format = format;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem TypedBuffer_UAV(uint32 slot, Buffer* buffer, Format format = Format_UNKNOWN, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_TypedBuffer_UAV;
            result.resourceHandle = buffer;
            result.format = format;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem ConstantBuffer(uint32 slot, Buffer* buffer, BufferRange range = EntireBuffer)
        {
            bool isVolatile = buffer && GetDesc(buffer).isVolatile;

            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = isVolatile ? ResourceType_VolatileConstantBuffer : ResourceType_ConstantBuffer;
            result.resourceHandle = buffer;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem Sampler(uint32 slot, RHI::Sampler* sampler)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_Sampler;
            result.resourceHandle = sampler;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.rawData[0] = 0;
            result.rawData[1] = 0;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem RayTracingAccelStruct(uint32 slot, RT::AccelStruct* as)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_RayTracingAccelStruct;
            result.resourceHandle = as;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.rawData[0] = 0;
            result.rawData[1] = 0;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem StructuredBuffer_SRV(uint32 slot, Buffer* buffer, Format format = Format_UNKNOWN, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_StructuredBuffer_SRV;
            result.resourceHandle = buffer;
            result.format = format;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem StructuredBuffer_UAV(uint32 slot, Buffer* buffer, Format format = Format_UNKNOWN, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_StructuredBuffer_UAV;
            result.resourceHandle = buffer;
            result.format = format;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem RawBuffer_SRV(uint32 slot, Buffer* buffer, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_RawBuffer_SRV;
            result.resourceHandle = buffer;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem RawBuffer_UAV(uint32 slot, Buffer* buffer, BufferRange range = EntireBuffer)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_RawBuffer_UAV;
            result.resourceHandle = buffer;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.range = range;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem PushConstants(uint32 slot, uint32 byteSize)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_PushConstants;
            result.resourceHandle = nullptr;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.range.byteOffset = 0;
            result.range.byteSize = byteSize;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        static BindingSetItem SamplerFeedbackTexture_UAV(uint32 slot, SamplerFeedbackTexture* texture)
        {
            BindingSetItem result;
            result.slot = slot;
            result.arrayElement = 0;
            result.type = ResourceType_SamplerFeedbackTexture_UAV;
            result.resourceHandle = texture;
            result.format = Format_UNKNOWN;
            result.dimension = TextureDimension_Unknown;
            result.subresources = AllSubresources;
            result.unused = 0;
            result.overrideComponentMapping = 0;
            result.unused2 = 0;
            return result;
        }

        // Overrides the texture's defaultComponentMapping for this binding, including
        // when 'value' is identity -- pass ComponentMapping() to force identity and
        // c_ComponentMappingInherit to inherit. Only valid on Texture_SRV.
        void SetOverrideComponentMapping(const ComponentMapping& value)
        {
            overrideComponentMapping = PackComponentMapping(value);
        }
    };

    // verify the packing of BindingSetItem for good alignment
    static_assert(sizeof(BindingSetItem) == 40, "sizeof(BindingSetItem) is supposed to be 40 bytes");

    // Describes a set of bindings corresponding to one binding layout
    struct BindingSetDesc
    {
        Slice<BindingSetItem> bindings;
       
        // Enables automatic liveness tracking of this binding set by nvrhi command lists.
        // By setting trackLiveness to false, you take the responsibility of not releasing it 
        // until all rendering commands using the binding set are finished.
        bool trackLiveness = true;

        bool operator==(const BindingSetDesc& b) const { return bindings == b.bindings; }

        bool operator!=(const BindingSetDesc& b) const
        {
            return !(*this == b);
        }
    };

    struct BindingSet;
    uint32 AddRef(BindingSet* resource);
    uint32 Release(BindingSet* resource);

    [[nodiscard]] const BindingSetDesc* GetDesc(BindingSet* bindingSet);  // returns nullptr for descriptor tables
    [[nodiscard]] BindingLayout* GetLayout(BindingSet* bindingSet);

    using BindingSetHandle = RefCountPtr<BindingSet>;

    // Descriptor tables are bare, without extra mappings, state, or liveness tracking.
    // Unlike binding sets, descriptor tables are mutable - moreover, modification is the only way to populate them.
    // They can be grown or shrunk, and they are not tied to any binding layout.
    // All tracking is off, so applications should use descriptor tables with great care.
    // A descriptor table is a kind of binding set, so both can be mixed in the binding arrays.
    using DescriptorTable = BindingSet;

    [[nodiscard]] uint32 GetCapacity(DescriptorTable* descriptorTable);
    [[nodiscard]] uint32 GetFirstDescriptorIndexInHeap(DescriptorTable* descriptorTable);

    using DescriptorTableHandle = RefCountPtr<DescriptorTable>;

    //////////////////////////////////////////////////////////////////////////
    // Draw State
    //////////////////////////////////////////////////////////////////////////

    enum PrimitiveType : uint8
    {
        PrimitiveType_PointList,
        PrimitiveType_LineList,
        PrimitiveType_LineStrip,
        PrimitiveType_TriangleList,
        PrimitiveType_TriangleStrip,
        PrimitiveType_TriangleFan,
        PrimitiveType_TriangleListWithAdjacency,
        PrimitiveType_TriangleStripWithAdjacency,
        PrimitiveType_PatchList
    };

    struct SinglePassStereoState
    {
        bool enabled = false;
        bool independentViewportMask = false;
        uint16 renderTargetIndexOffset = 0;

        bool operator==(const SinglePassStereoState& b) const
        {
            return enabled == b.enabled
                && independentViewportMask == b.independentViewportMask
                && renderTargetIndexOffset == b.renderTargetIndexOffset;
        }

        bool operator!=(const SinglePassStereoState& b) const { return !(*this == b); }
    };

    struct RenderState
    {
        BlendState blendState;
        DepthStencilState depthStencilState;
        RasterState rasterState;
        SinglePassStereoState singlePassStereo;
    };

    enum VariableShadingRate : uint8
    {
        VariableShadingRate_e1x1,
        VariableShadingRate_e1x2,
        VariableShadingRate_e2x1,
        VariableShadingRate_e2x2,
        VariableShadingRate_e2x4,
        VariableShadingRate_e4x2,
        VariableShadingRate_e4x4
    };

    enum ShadingRateCombiner : uint8
    {
        ShadingRateCombiner_Passthrough,
        ShadingRateCombiner_Override,
        ShadingRateCombiner_Min,
        ShadingRateCombiner_Max,
        ShadingRateCombiner_ApplyRelative
    };

    struct VariableRateShadingState
    {
        bool enabled = false;
        VariableShadingRate shadingRate = VariableShadingRate_e1x1;
        ShadingRateCombiner pipelinePrimitiveCombiner = ShadingRateCombiner_Passthrough;
        ShadingRateCombiner imageCombiner = ShadingRateCombiner_Passthrough;

        bool operator==(const VariableRateShadingState& b) const
        {
            return enabled == b.enabled
                && shadingRate == b.shadingRate
                && pipelinePrimitiveCombiner == b.pipelinePrimitiveCombiner
                && imageCombiner == b.imageCombiner;
        }

        bool operator!=(const VariableRateShadingState& b) const { return !(*this == b); }
    };

    using BindingLayoutVector = StaticArray<BindingLayoutHandle, c_MaxBindingLayouts>;
    
    struct GraphicsPipelineDesc
    {
        PrimitiveType primType = PrimitiveType_TriangleList;
        uint32 patchControlPoints = 0;
        InputLayoutHandle inputLayout;

        ShaderHandle VS;
        ShaderHandle HS;
        ShaderHandle DS;
        ShaderHandle GS;
        ShaderHandle PS;

        RenderState renderState;
        VariableRateShadingState shadingRateState;

        BindingLayoutVector bindingLayouts;
    };

    struct GraphicsPipeline;
    uint32 AddRef(GraphicsPipeline* resource);
    uint32 Release(GraphicsPipeline* resource);

    [[nodiscard]] const GraphicsPipelineDesc& GetDesc(GraphicsPipeline* graphicsPipeline);
    [[nodiscard]] const FramebufferInfo& GetFramebufferInfo(GraphicsPipeline* graphicsPipeline);

    using GraphicsPipelineHandle = RefCountPtr<GraphicsPipeline>;

    struct ComputePipelineDesc
    {
        ShaderHandle CS;

        BindingLayoutVector bindingLayouts;
    };

    struct ComputePipeline;
    uint32 AddRef(ComputePipeline* resource);
    uint32 Release(ComputePipeline* resource);

    [[nodiscard]] const ComputePipelineDesc& GetDesc(ComputePipeline* computePipeline);

    using ComputePipelineHandle = RefCountPtr<ComputePipeline>;

    struct MeshletPipelineDesc
    {
        PrimitiveType primType = PrimitiveType_TriangleList;
        
        ShaderHandle AS;
        ShaderHandle MS;
        ShaderHandle PS;

        RenderState renderState;

        BindingLayoutVector bindingLayouts;
    };

    struct MeshletPipeline;
    uint32 AddRef(MeshletPipeline* resource);
    uint32 Release(MeshletPipeline* resource);

    [[nodiscard]] const MeshletPipelineDesc& GetDesc(MeshletPipeline* pipeline);
    [[nodiscard]] const FramebufferInfo& GetFramebufferInfo(MeshletPipeline* pipeline);

    using MeshletPipelineHandle = RefCountPtr<MeshletPipeline>;

    //////////////////////////////////////////////////////////////////////////
    // Draw and Dispatch
    //////////////////////////////////////////////////////////////////////////

    struct EventQuery;
    uint32 AddRef(EventQuery* resource);
    uint32 Release(EventQuery* resource);
    using EventQueryHandle = RefCountPtr<EventQuery>;

    struct TimerQuery;
    uint32 AddRef(TimerQuery* resource);
    uint32 Release(TimerQuery* resource);
    using TimerQueryHandle = RefCountPtr<TimerQuery>;

    struct VertexBufferBinding
    {
        Buffer* buffer = nullptr;
        uint32 slot;
        uint64 offset;

        bool operator==(const VertexBufferBinding& b) const
        {
            return buffer == b.buffer
                && slot == b.slot
                && offset == b.offset;
        }
        bool operator!=(const VertexBufferBinding& b) const { return !(*this == b); }
    };

    struct IndexBufferBinding
    {
        Buffer* buffer = nullptr;
        Format format;
        uint32 offset;

        bool operator==(const IndexBufferBinding& b) const
        {
            return buffer == b.buffer
                && format == b.format
                && offset == b.offset;
        }
        bool operator!=(const IndexBufferBinding& b) const { return !(*this == b); }
    };

    using BindingSetVector = StaticArray<BindingSet*, c_MaxBindingLayouts>;

    struct GraphicsState
    {
        GraphicsPipeline* pipeline = nullptr;
        Framebuffer* framebuffer = nullptr;
        ViewportState viewport;
        VariableRateShadingState shadingRateState;
        Color blendConstantColor{};
        uint8 dynamicStencilRefValue = 0;

        BindingSetVector bindings;

        StaticArray<VertexBufferBinding, c_MaxVertexAttributes> vertexBuffers;
        IndexBufferBinding indexBuffer;

        Buffer* indirectParams = nullptr;
        Buffer* indirectCountBuffer = nullptr;
    };

    struct DrawArguments
    {
        uint32 vertexCount = 0;
        uint32 instanceCount = 1;
        uint32 startIndexLocation = 0;
        uint32 startVertexLocation = 0;
        uint32 startInstanceLocation = 0;
    };

    struct DrawIndirectArguments
    {
        uint32 vertexCount = 0;
        uint32 instanceCount = 1;
        uint32 startVertexLocation = 0;
        uint32 startInstanceLocation = 0;
    };

    struct DrawIndexedIndirectArguments
    {
        uint32 indexCount = 0;
        uint32 instanceCount = 1;
        uint32 startIndexLocation = 0;
        int32  baseVertexLocation = 0;
        uint32 startInstanceLocation = 0;
    };

    struct ComputeState
    {
        ComputePipeline* pipeline = nullptr;

        BindingSetVector bindings;

        Buffer* indirectParams = nullptr;
    };
    
    struct DispatchIndirectArguments
    {
        uint32 groupsX = 1;
        uint32 groupsY = 1;
        uint32 groupsZ = 1;
    };

    struct MeshletState
    {
        MeshletPipeline* pipeline = nullptr;
        Framebuffer* framebuffer = nullptr;
        ViewportState viewport;
        Color blendConstantColor{};
        uint8 dynamicStencilRefValue = 0;

        BindingSetVector bindings;

        Buffer* indirectParams = nullptr;
        Buffer* indirectCountBuffer = nullptr;
    };

    //////////////////////////////////////////////////////////////////////////
    // Ray Tracing
    //////////////////////////////////////////////////////////////////////////

    namespace RT
    {
        struct PipelineShaderDesc
        {
            StringView exportName;
            ShaderHandle shader;
            BindingLayoutHandle bindingLayout;
        };

        struct PipelineHitGroupDesc
        {
            StringView exportName;
            ShaderHandle closestHitShader;
            ShaderHandle anyHitShader;
            ShaderHandle intersectionShader;
            BindingLayoutHandle bindingLayout;
            bool isProceduralPrimitive = false;
        };

        struct PipelineDesc
        {
            Slice<PipelineShaderDesc> shaders;
            Slice<PipelineHitGroupDesc> hitGroups;
            BindingLayoutVector globalBindingLayouts;
            uint32 maxPayloadSize = 0;
            uint32 maxAttributeSize = sizeof(float) * 2; // typical case: float2 uv;
            uint32 maxRecursionDepth = 1;
            int32 hlslExtensionsUAV = -1;
            bool allowOpacityMicromaps = false;
            // Required to trace against cluster BLAS. Leave off otherwise: it can slow down traversal.
            bool allowClusters = false;
        };

        struct Pipeline;

        struct ShaderTableDesc
        {
            // Controls the memory usage and building behavior of the shader table.
            //
            // - When a shader table is cached, it creates an additional buffer that holds the built shader table.
            //   This buffer is updated in CommandList::setRayTracingState after the shader table is modified.
            // - When a shader table is uncached, this buffer is suballocated from the upload manager when the shader
            //   table is first used in CommandList::setRayTracingState after opening a command list, and reallocated
            //   and rebuilt on subsequent calls to setRayTracingState if the shader table is modified.
            //
            // The legacy and default behavior is uncached.
            // It is recommended to enable caching for large and infrequently updated shader tables.
            bool isCached = false;

            // Maximum number of entries in a cached shader table.
            // Must be nonzero when isCached == true.
            // Ignored when isCached == false.
            uint32 maxEntries = 0;

            StringView debugName;
        };

        inline void EnableCaching(ShaderTableDesc& desc, uint32 entries) { desc.isCached = true; desc.maxEntries = entries; }

        struct ShaderTable;
        uint32 AddRef(ShaderTable* resource);
        uint32 Release(ShaderTable* resource);

        const ShaderTableDesc& GetDesc(ShaderTable* shaderTable);
        uint32 GetNumEntries(ShaderTable* shaderTable);
        Pipeline* GetPipeline(ShaderTable* shaderTable);
        void SetRayGenerationShader(ShaderTable* shaderTable, const char* exportName, BindingSet* bindings = nullptr);
        int AddMissShader(ShaderTable* shaderTable, const char* exportName, BindingSet* bindings = nullptr);
        int AddHitGroup(ShaderTable* shaderTable, const char* exportName, BindingSet* bindings = nullptr);
        int AddCallableShader(ShaderTable* shaderTable, const char* exportName, BindingSet* bindings = nullptr);
        void ClearMissShaders(ShaderTable* shaderTable);
        void ClearHitShaders(ShaderTable* shaderTable);
        void ClearCallableShaders(ShaderTable* shaderTable);

        using ShaderTableHandle = RefCountPtr<ShaderTable>;

        struct Pipeline;
        uint32 AddRef(Pipeline* resource);
        uint32 Release(Pipeline* resource);

        [[nodiscard]] const RT::PipelineDesc& GetDesc(Pipeline* pipeline);
        ShaderTableHandle CreateShaderTable(Pipeline* pipeline, const ShaderTableDesc& desc = ShaderTableDesc());

        using PipelineHandle = RefCountPtr<Pipeline>;

        struct State
        {
            ShaderTable* shaderTable = nullptr;

            BindingSetVector bindings;
        };

        struct DispatchRaysArguments
        {
            uint32 width = 1;
            uint32 height = 1;
            uint32 depth = 1;
        };
    }

    //////////////////////////////////////////////////////////////////////////
    // Linear Algebra / Cooperative Vectors
    //////////////////////////////////////////////////////////////////////////

    namespace CoopVec
    {
        enum DataType
        {
            DataType_UInt8,
            DataType_SInt8,
            DataType_UInt8Packed,
            DataType_SInt8Packed,
            DataType_UInt16,
            DataType_SInt16,
            DataType_UInt32,
            DataType_SInt32,
            DataType_UInt64,
            DataType_SInt64,
            DataType_FloatE4M3,
            DataType_FloatE5M2,
            DataType_Float16,
            DataType_BFloat16,
            DataType_Float32,
            DataType_Float64
        };

        enum MatrixLayout
        {
            MatrixLayout_RowMajor,
            MatrixLayout_ColumnMajor,
            MatrixLayout_InferencingOptimal,
            MatrixLayout_TrainingOptimal
        };

        // Describes a combination of input and output data types for CoopVec matrix multiplication.
        struct MatMulFormatCombo
        {
            // Raw storage element type. May differ from inputInterpretation for packed or interpreted formats.
            DataType inputType;
            DataType inputInterpretation;
            DataType matrixInterpretation;
            DataType biasInterpretation;
            DataType outputType;
            bool transposeSupported;
        };

        // Result of queryCoopVecMatMulFormatSupport.
        struct MatMulFormatSupport
        {
            bool supported = false;
            bool transposeSupported = false;
            bool emulatedInputs = false;
        };

        // Result of queryCoopVecTrainingFormatSupport.
        struct TrainingFormatSupport
        {
            // True if the backend supports a complete buffer training path for the queried accumulation type.
            bool bufferTrainingSupported = false;

            bool threadOuterProductSupported = false;
            bool bufferAccumulateStoreSupported = false;
            bool groupSharedAccumulateStoreSupported = false;
        };

        // Deprecated aggregate CoopVec support information.
        // New code should use queryCoopVecMatMulFormatSupport(...) and
        // queryCoopVecTrainingFormatSupport(...) instead.
        struct DeviceFeatures
        {
            // Format combinations supported by the device for CoopVec matrix multiplication.
            Slice<MatMulFormatCombo> matMulFormats;

            // True if the backend supports a complete buffer training path for Float16 accumulation.
            bool trainingFloat16 = false;

            // True if the backend supports a complete buffer training path for Float32 accumulation.
            bool trainingFloat32 = false;
        };

        struct MatrixLayoutDesc
        {
            // Buffer where the matrix is stored.
            RHI::Buffer* buffer = nullptr;

            // Offset in bytes from the start of the buffer where the matrix starts.
            uint64 offset = 0;

            // Data type of the matrix elements.
            DataType type = DataType_UInt8;

            // Layout of the matrix in memory.
            MatrixLayout layout = MatrixLayout_RowMajor;

            // Size in bytes of the matrix.
            size_t size = 0;

            // Stride in bytes between rows or columns, depending on the layout.
            // For RowMajor and ColumnMajor layouts, stride may be zero, in which case it is computed automatically.
            // For InferencingOptimal and TrainingOptimal layouts, stride does not matter and should be zero.
            size_t stride = 0;
        };

        // Describes a single matrix layout conversion operation.
        // Used by CommandList::convertCoopVecMatrices(...)
        struct ConvertMatrixLayoutDesc
        {
            MatrixLayoutDesc src;
            MatrixLayoutDesc dst;

            uint32 numRows = 0;
            uint32 numColumns = 0;
        };

        // Returns the size in bytes of a given data type.
        NVRHI_API size_t GetDataTypeSize(DataType type);

        // Returns the stride for a given matrix if it's stored in a RowMajor or ColumnMajor layout.
        // For other layouts, returns 0.
        NVRHI_API size_t GetOptimalMatrixStride(DataType type, MatrixLayout layout, uint32 rows, uint32 columns);
    }

    //////////////////////////////////////////////////////////////////////////
    // Misc
    //////////////////////////////////////////////////////////////////////////

    enum Feature : uint8
    {
        Feature_ComputeQueue,
        Feature_ConservativeRasterization,
        Feature_ConstantBufferRanges,
        Feature_CopyQueue,
        Feature_DeferredCommandLists,
        Feature_FastGeometryShader,
        Feature_HeapDirectlyIndexed,
        Feature_HlslExtensionUAV,
        Feature_LinearSweptSpheres,
        Feature_Meshlets,
        Feature_RayQuery,
        Feature_RayTracingAccelStruct,
        Feature_RayTracingClusters,
        Feature_RayTracingOpacityMicromap,
        Feature_RayTracingPipeline,
        Feature_RayTracingPositionFetch,
        Feature_SamplerFeedback,
        Feature_ShaderExecutionReordering,
        Feature_ShaderSpecializations,
        Feature_SinglePassStereo,
        Feature_Spheres,
        Feature_VariableRateShading,
        Feature_VirtualResources,
        Feature_WaveLaneCountMinMax,
        Feature_CooperativeVectorInferencing,
        Feature_CooperativeVectorTraining,
        Feature_EnhancedBarriers, // DX12 only feature
    };

    enum MessageSeverity : uint8
    {
        MessageSeverity_Info,
        MessageSeverity_Warning,
        MessageSeverity_Error,
        MessageSeverity_Fatal
    };

    enum CommandQueue : uint8
    {
        CommandQueue_Graphics = 0,
        CommandQueue_Compute,
        CommandQueue_Copy,

        CommandQueue_Count
    };

    struct VariableRateShadingFeatureInfo
    {
        uint32 shadingRateImageTileSize;
    };

    struct WaveLaneCountMinMaxFeatureInfo
    {
        uint32 minWaveLaneCount;
        uint32 maxWaveLaneCount;
    };

    // The API that runs a device's cluster operations, named after the argument layouts it
    // reads: Nv for NVAPI and VK_NV_cluster_acceleration_structure (rt::cluster::nv), Dxr
    // for DXR clusters (rt::cluster::dxr).
    enum ClusterApi : uint8
    {
        ClusterApi_None,
        ClusterApi_Nv,
        ClusterApi_Dxr
    };

    struct RayTracingClustersFeatureInfo
    {
        ClusterApi api;
    };

    // Implemented by the application. NVRHI calls it whenever it needs to signal something.
    // The application is free to ignore the messages, show message boxes, or terminate.
    using MessageFunction = void (*)(MessageSeverity severity, const char* messageText, void* userData);

    struct MessageCallback
    {
        MessageFunction function = nullptr;
        void* userData = nullptr;
    };

    inline void ReportMessage(const MessageCallback& callback, MessageSeverity severity, const char* messageText)
    {
        if (callback.function)
            callback.function(severity, messageText, callback.userData);
    }
    
    struct Device;
    struct CommandListLifetimeTracker;

    struct CommandListParameters
    {
        // A command list with enableImmediateExecution = true maps to the immediate context on DX11.
        // Two immediate command lists cannot be open at the same time, which is checked by the validation layer.
        bool enableImmediateExecution = true;

        // Minimum size of memory chunks created to upload data to the device on DX12.
        size_t uploadChunkSize = 64 * 1024;

        // Minimum size of memory chunks created for AS build scratch buffers.
        size_t scratchChunkSize = 64 * 1024;

        // Maximum total memory size used for all AS build scratch buffers owned by this command list.
        size_t scratchMaxMemory = 1024 * 1024 * 1024;

        // Type of the queue that this command list is to be executed on.
        // COPY and COMPUTE queues have limited subsets of methods available.
        CommandQueue queueType = CommandQueue_Graphics;

        // Optional external lifetime tracker to use for this command list.
        // If left nullptr, lifetime will be tracked by the device.
        CommandListLifetimeTracker* lifetimeTracker = nullptr;
    };

    //////////////////////////////////////////////////////////////////////////
    // CommandListLifetimeTracker
    //////////////////////////////////////////////////////////////////////////

    // Manages the lifetime of command list objects in a way that is scalable for multithreading.
    // Each thread that submits work to the GPU (calls Device::executeCommandList[s]) should own its own command list tracker
    // for each queue it submits work to.
    // - DX11: Multithreaded work submission is not supported.
    // - DX12, Vulkan: A lifetime tracker can be optionally specified when creating a command list. After submitting a command list,
    //   internal command lists and their referenced resources will be held by the lifetime tracker until work has finished
    //   execution on the GPU. Execute runGarbageCollection frequently to poll the GPU and release resources when possible.
    //   If no lifetime tracker is specified, the Device will add the command list to its own internal lifetime trackers.
    struct CommandListLifetimeTracker;
    uint32 AddRef(CommandListLifetimeTracker* resource);
    uint32 Release(CommandListLifetimeTracker* resource);

    // Releases any command lists that have finished executing on the GPU.
    // This should be called frequently, e.g. once per frame, once per simulation step, etc.
    void RunGarbageCollection(CommandListLifetimeTracker* tracker);

    using CommandListLifetimeTrackerHandle = RefCountPtr<CommandListLifetimeTracker>;

    // Memory held by a command list's internal chunk pools, see CommandList::getInternalMemoryUsage.
    struct CommandListMemoryUsage
    {
        // AS build scratch chunks, in device-local memory.
        uint64 scratchBytes = 0;

        // Upload chunks, in CPU-visible memory.
        uint64 uploadBytes = 0;
    };

    //////////////////////////////////////////////////////////////////////////
    // CommandList
    //////////////////////////////////////////////////////////////////////////

    // Represents a sequence of GPU operations.
    // - DX11: All command list objects map to the single immediate context. Only one command list may be in the open
    //   state at any given time, and all command lists must have CommandListParameters::enableImmediateExecution = true.
    // - DX12: One command list object may contain multiple instances of ID3D12GraphicsCommandList* and
    //   ID3D12CommandAllocator objects, reusing older ones as they finish executing on the GPU. A command list object
    //   also contains the upload manager (for suballocating memory from the upload heap on operations such as
    //   writeBuffer) and the DXR scratch manager (for suballocating memory for acceleration structure builds).
    //   The upload and scratch managers' memory is reused when possible, but it is only freed when the command list
    //   object is destroyed. Thus, it might be a good idea to use a dedicated NVRHI command list for uploading large
    //   amounts of data and to destroy it when uploading is finished.
    // - Vulkan: The command list objects don't own the VkCommandBuffer-s but request available ones from the queue
    //   instead. The upload and scratch buffers behave the same way they do on DX12.
    struct CommandList;
    uint32 AddRef(CommandList* resource);
    uint32 Release(CommandList* resource);

    // Prepares the command list for recording a new sequence of commands.
    // All other methods of CommandList must only be used when the command list is open.
    // - DX11: The immediate command list may always stay in the open state, although that prohibits other
    //   command lists from opening.
    // - DX12, Vulkan: Creates or reuses the command list or buffer object and the command allocator (DX12),
    //   starts tracking the resources being referenced in the command list.
    void Open(CommandList* commandList);

    // Finalizes the command list and prepares it for execution.
    // Use Device::executeCommandLists(...) to execute it.
    // Re-opening the command list without execution is allowed but not well-tested.
    void Close(CommandList* commandList);

    // Resets the NVRHI state cache associated with the command list, clears some of the underlying API state.
    // This method is mostly useful when switching from recording commands to the open command list using
    // non-NVRHI code - see getNativeObject(...) - to recording further commands using NVRHI.
    void ClearState(CommandList* commandList);

    // Clears some or all subresources of the given color texture using the provided color.
    // - DX11/12: The clear operation uses either an RTV or a UAV, depending on the texture usage flags
    //   (isRenderTarget and isUAV).
    // - Vulkan: vkCmdClearColorImage is always used with the Float32 color fields set.
    // At least one of the 'isRenderTarget' and 'isUAV' flags must be set, and the format of the texture
    // must be of a color type.
    void ClearTextureFloat(CommandList* commandList, Texture* t, TextureSubresourceSet subresources, const Color& clearColor);

    // Clears some or all subresources of the given depth-stencil texture using the provided depth and/or stencil
    // values. The texture must have the isRenderTarget flag set, and its format must be of a depth-stencil type.
    void ClearDepthStencilTexture(CommandList* commandList, Texture* t, TextureSubresourceSet subresources, bool clearDepth, float depth, bool clearStencil, uint8 stencil);

    // Clears some or all subresources of the given color texture using the provided integer value.
    // - DX11/12: If the texture has the isUAV flag set, the clear is performed using ClearUnorderedAccessViewUint.
    //   Otherwise, the clear value is converted to a float, and the texture is cleared as an RTV with all 4
    //   color components using the same value.
    // - Vulkan: vkCmdClearColorImage is always used with the UInt32 and Int32 color fields set.
    void ClearTextureUInt(CommandList* commandList, Texture* t, TextureSubresourceSet subresources, uint32 clearColor);

    // Copies a single 2D or 3D region of texture data from texture 'src' into texture 'dst'.
    // The region's dimensions must be compatible between the two textures, meaning that for simple color textures
    // they must be equal, and for reinterpret copies between compressed and uncompressed textures, they must differ
    // by a factor equal to the block size. The function does not resize textures, only 1:1 pixel copies are
    // supported.
    void CopyTexture(CommandList* commandList, Texture* dest, const TextureSlice& destSlice, Texture* src, const TextureSlice& srcSlice);

    // Copies a single 2D or 3D region of texture data from regular texture 'src' into staging texture 'dst'.
    void CopyTexture(CommandList* commandList, StagingTexture* dest, const TextureSlice& destSlice, Texture* src, const TextureSlice& srcSlice);

    // Copies a single 2D or 3D region of texture data from staging texture 'src' into regular texture 'dst'.
    void CopyTexture(CommandList* commandList, Texture* dest, const TextureSlice& destSlice, StagingTexture* src, const TextureSlice& srcSlice);

    // Uploads the contents of an entire 2D or 3D mip level of a single array slice of the texture from CPU memory.
    // The data in CPU memory must be in the same pixel format as the texture. Pixels in every row must be tightly
    // packed, rows are packed with a stride of 'rowPitch' which must not be 0 unless the texture has a height of 1,
    // and depth slices are packed with a stride of 'depthPitch' which also must not be 0 if the texture is 3D.
    // - DX11: Maps directly to UpdateSubresource.
    // - DX12, Vulkan: A region of the automatic upload buffer is suballocated, data is copied there, and then
    //   copied on the GPU into the destination texture using CopyTextureRegion (DX12) or vkCmdCopyBufferToImage (VK).
    //   The upload buffer region can only be reused when this command list instance finishes executing on the GPU.
    // For more advanced uploading operations, such as updating only a region in the texture, use staging texture
    // objects and copyTexture(...).
    void WriteTexture(CommandList* commandList, Texture* dest, uint32 arraySlice, uint32 mipLevel, const void* data, size_t rowPitch, size_t depthPitch = 0);

    // Performs a resolve operation to combine samples from some or all subresources of a multisample texture 'src'
    // into matching subresources of a non-multisample texture 'dest'. Both textures' formats must be of color type.
    // - DX11/12: Maps to a sequence of ResolveSubresource calls, one per subresource.
    // - Vulkan: Maps to a single vkCmdResolveImage call.
    void ResolveTexture(CommandList* commandList, Texture* dest, const TextureSubresourceSet& dstSubresources, Texture* src, const TextureSubresourceSet& srcSubresources);

    // Uploads 'dataSize' bytes of data from CPU memory into the GPU buffer 'b' at offset 'destOffsetBytes'.
    // - DX11: If the buffer's 'cpuAccess' mode is set to Write, maps the buffer and uploads the data that way.
    //   Otherwise, uses UpdateSubresource.
    // - DX12: If the buffer's 'isVolatile' flag is set, a region of the automatic upload buffer is suballocated,
    //   and the data is copied there. Subsequent uses of the buffer will directly refer to that location in the
    //   upload buffer, until the next call to writeBuffer(...) or until the command list is closed. A volatile
    //   buffer can not be used until writeBuffer(...) is called on it every time after the command list is opened.
    //   If the 'isVolatile' flag is not set, a region of the automatic upload buffer is suballocated, the data
    //   is copied there, and then copied into the real GPU buffer object using CopyBufferRegion.
    // - Vulkan: Similar behavior to DX12, except that each volatile buffer actually has its own Vulkan resource.
    //   The size of such resource is determined by the 'maxVersions' field of the BufferDesc. When writeBuffer(...)
    //   is called on a volatile buffer, a region of that buffer object (a single version) is suballocated, data
    //   is copied there, and subsequent uses of the buffer in the same command list will refer to that version.
    //   For non-volatile buffers, writes of 64 kB or smaller use vkCmdUpdateBuffer. Larger writes suballocate
    //   a portion of the automatic upload buffer and copy the data to the real GPU buffer through that and
    //   vkCmdCopyBuffer.
    void WriteBuffer(CommandList* commandList, Buffer* b, const void* data, size_t dataSize, uint64 destOffsetBytes = 0);

    // Fills the entire buffer using the provided uint32 value.
    // - DX11/12: Maps to ClearUnorderedAccessViewUint.
    // - Vulkan: Maps to vkCmdFillBuffer.
    void ClearBufferUInt(CommandList* commandList, Buffer* b, uint32 clearValue);

    // Copies 'dataSizeBytes' of data from buffer 'src' at offset 'srcOffsetBytes' into buffer 'dest' at offset
    // 'destOffsetBytes'. The source and destination regions must be within the sizes of the respective buffers.
    // - DX11: Maps to CopySubresourceRegion.
    // - DX12: Maps to CopyBufferRegion.
    // - Vulkan: Maps to vkCmdCopyBuffer.
    void CopyBuffer(CommandList* commandList, Buffer* dest, uint64 destOffsetBytes, Buffer* src, uint64 srcOffsetBytes, uint64 dataSizeBytes);

    // Clears the entire sampler feedback texture.
    // - DX12: Maps to ClearUnorderedAccessViewUint.
    // - DX11, Vulkan: Unsupported.
    void ClearSamplerFeedbackTexture(CommandList* commandList, SamplerFeedbackTexture* texture);

    // Decodes the sampler feedback texture into an application-usable format, storing data into the provided buffer.
    // The 'format' parameter should be Format::R8_UINT.
    // - DX12: Maps to ResolveSubresourceRegion.
    //   See https://microsoft.github.io/DirectX-Specs/d3d/SamplerFeedback.html
    // - DX11, Vulkan: Unsupported.
    void DecodeSamplerFeedbackTexture(CommandList* commandList, Buffer* buffer, SamplerFeedbackTexture* texture, RHI::Format format);

    // Transitions the sampler feedback texture into the requested state, placing a barrier if necessary.
    // The barrier is appended into the pending barrier list and not issued immediately,
    // instead waiting for any rendering, compute or transfer operation.
    // Use commitBarriers() to issue the barriers explicitly.
    // Like the other sampler feedback functions, only supported on DX12.
    void SetSamplerFeedbackTextureState(CommandList* commandList, SamplerFeedbackTexture* texture, ResourceStates stateBits);

    // Writes the provided data into the push constants block for the currently set pipeline.
    // A graphics, compute, ray tracing or meshlet state must be set using the corresponding call
    // (setGraphicsState etc.) before using setPushConstants. Changing the state invalidates push constants.
    // - DX11: Push constants for all pipelines and command lists use a single buffer associated with the
    //   NVRHI context. This function maps to UpdateSubresource on that buffer.
    // - DX12: Push constants map to root constants in the PSO/root signature. This function maps to
    //   SetGraphicsRoot32BitConstants for graphics or meshlet pipelines, and SetComputeRoot32BitConstants for
    //   compute or ray tracing pipelines.
    // - Vulkan: Push constants are just Vulkan push constants. This function maps to vkCmdPushConstants.
    // Note that NVRHI only supports one push constants binding in all layouts used in a pipeline.
    void SetPushConstants(CommandList* commandList, const void* data, size_t byteSize);

    // Sets the specified graphics state on the command list.
    // The state includes the pipeline (or individual shaders on DX11) and all resources bound to it,
    // from input buffers to render targets. See the members of GraphicsState for more information.
    // State is cached by NVRHI, so if some parts of it are not modified by the setGraphicsState(...) call,
    // the corresponding changes won't be made on the underlying graphics API. When combining command list
    // operations made through NVRHI and through direct access to the command list, state caching may lead to
    // incomplete or incorrect state being set on the underlying API because of cache mismatch with the actual
    // state. To avoid these issues, call clearState() when switching from direct command list access to NVRHI.
    void SetGraphicsState(CommandList* commandList, const GraphicsState& state);

    // Draws non-indexed primitives using the current graphics state.
    // setGraphicsState(...) must be called between opening the command list or using other types of pipelines
    // and calling draw(...) or any of its siblings. If the pipeline uses push constants, those must be set
    // using setPushConstants(...) between setGraphicsState(...) and draw(...). If the pipeline uses volatile
    // constant buffers, their contents must be written using writeBuffer(...) between open(...) and draw(...),
    // which may be before or after setGraphicsState(...).
    // - DX11/12: Maps to DrawInstanced.
    // - Vulkan: Maps to vkCmdDraw.
    void Draw(CommandList* commandList, const DrawArguments& args);

    // Draws indexed primitives using the current graphics state.
    // See the comment to draw(...) for state information.
    // - DX11/12: Maps to DrawIndexedInstanced.
    // - Vulkan: Maps to vkCmdDrawIndexed.
    void DrawIndexed(CommandList* commandList, const DrawArguments& args);

    // Draws one or multiple sets of non-indexed primitives using the parameters provided in the indirect buffer
    // specified in the prior call to setGraphicsState(...). The memory layout in the buffer is the same for all
    // graphics APIs and is described by the DrawIndirectArguments structure. If drawCount is more than 1,
    // multiple sets of primitives are drawn, and the parameter structures for them are tightly packed in the
    // indirect parameter buffer one after another.
    // See the comment to draw(...) for state information.
    // - DX11: Maps to multiple calls to DrawInstancedIndirect.
    // - DX12: Maps to ExecuteIndirect with a predefined signature.
    // - Vulkan: Maps to vkCmdDrawIndirect.
    void DrawIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount = 1);

    // Draws one or multiple sets of indexed primitives using the parameters provided in the indirect buffer
    // specified in the prior call to setGraphicsState(...). The memory layout in the buffer is the same for all
    // graphics APIs and is described by the DrawIndexedIndirectArguments structure. If drawCount is more than 1,
    // multiple sets of primitives are drawn, and the parameter structures for them are tightly packed in the
    // indirect parameter buffer one after another.
    // See the comment to draw(...) for state information.
    // - DX11: Maps to multiple calls to DrawIndexedInstancedIndirect.
    // - DX12: Maps to ExecuteIndirect with a predefined signature.
    // - Vulkan: Maps to vkCmdDrawIndexedIndirect.
    void DrawIndexedIndirect(CommandList* commandList, uint32 offsetBytes, uint32 drawCount = 1);

    // Draws primitives with indexed vertices using the parameters provided in the indirect arguments buffer
    //   at offset 'paramOffsetBytes'.
    // The draw count is read from the indirectCountBuffer specified in setGraphicsState(...)
    //   at offset 'countOffsetBytes'.
    // - DX11: Falls back to drawIndexedIndirect(paramOffsetBytes, maxDrawCount)
    // - DX12: Maps to ExecuteIndirect with pCountBuffer parameter.
    // - Vulkan: Maps to vkCmdDrawIndexedIndirectCount.
    void DrawIndexedIndirectCount(CommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount);

    // Sets the specified compute state on the command list.
    // The state includes the pipeline (or individual shaders on DX11) and all resources bound to it.
    // See the members of ComputeState for more information.
    // See the comment to setGraphicsState(...) for information on state caching.
    void SetComputeState(CommandList* commandList, const ComputeState& state);

    // Launches a compute kernel using the current compute state.
    // See the comment to draw(...) for information on state setting, push constants, and volatile constant buffers,
    // replacing graphics with compute.
    // - DX11/12: Maps to Dispatch.
    // - Vulkan: Maps to vkCmdDispatch.
    void Dispatch(CommandList* commandList, uint32 groupsX, uint32 groupsY = 1, uint32 groupsZ = 1);

    // Launches a compute kernel using the parameters provided in the indirect buffer specified in the prior
    // call to setComputeState(...). The memory layout in the buffer is the same for all graphics APIs and is
    // described by the DispatchIndirectArguments structure.
    // See the comment to dispatch(...) for state information.
    // - DX11: Maps to DispatchIndirect.
    // - DX12: Maps to ExecuteIndirect with a predefined signature.
    // - Vulkan: Maps to vkCmdDispatchIndirect.
    void DispatchIndirect(CommandList* commandList, uint32 offsetBytes);

    // Sets the specified meshlet rendering state on the command list.
    // The state includes the pipeline and all resources bound to it.
    // Not supported on DX11.
    // Meshlet support on DX12 and Vulkan can be queried using Device::queryFeatureSupport(Feature::Meshlets).
    // See the members of MeshletState for more information.
    // See the comment to setGraphicsState(...) for information on state caching.
    void SetMeshletState(CommandList* commandList, const MeshletState& state);

    // Draws meshlet primitives using the current meshlet state.
    // See the comment to draw(...) for information on state setting, push constants, and volatile constant buffers,
    // replacing graphics with meshlets.
    // - DX11: Not supported.
    // - DX12: Maps to DispatchMesh.
    // - Vulkan: Maps to vkCmdDispatchMesh.
    void DispatchMesh(CommandList* commandList, uint32 groupsX, uint32 groupsY = 1, uint32 groupsZ = 1);

    // Draws meshlet primitives using the parameters provided in the indirect buffer specified in the prior
    // call to setMeshletState(...). The memory layout in the buffer is the same for all graphics APIs and is
    // described by the DispatchIndirectArguments structure.
    // See the comment to dispatchMesh(...) for state information.
    // - DX11: Not supported.
    // - DX12: Maps to ExecuteIndirect with a predefined signature.
    // - Vulkan: Maps to vkCmdDrawMeshTasksIndirectEXT.
    void DispatchMeshIndirect(CommandList* commandList, uint32 offsetBytes, uint32 maxDrawCount);

    // Draws meshlet primitives using the parameters provided in the indirect buffer specified in the prior
    // call to setMeshletState(...).
    // The draw count is read from the indirectCountBuffer specified in setMeshletState(...)
    //   at offset 'countOffsetBytes'.
    // - DX11: Not supported.
    // - DX12: Not supported.
    // - Vulkan: Maps to vkCmdDrawMeshTasksIndirectCountEXT.
    void DispatchMeshIndirectCount(CommandList* commandList, uint32 paramOffsetBytes, uint32 countOffsetBytes, uint32 maxDrawCount);

    // Sets the specified ray tracing state on the command list.
    // The state includes the shader table, which references the pipeline, and all bound resources.
    // Not supported on DX11.
    // See the members of rt::State for more information.
    // See the comment to setGraphicsState(...) for information on state caching.
    void SetRayTracingState(CommandList* commandList, const RT::State& state);

    // Launches a grid of ray generation shader threads using the current ray tracing state.
    // The ray generation shader to use is specified by the shader table, which currently supports only one
    // ray generation shader. There may be multiple shaders of all other ray tracing types in the shader table.
    // See the comment to draw(...) for information on state setting, push constants, and volatile constant buffers,
    // replacing graphics with ray tracing.
    // - DX11: Not supported.
    // - DX12: Maps to DispatchRays.
    // - Vulkan: Maps to vkCmdTraceRaysKHR.
    void DispatchRays(CommandList* commandList, const RT::DispatchRaysArguments& args);

    // Launches an opacity micromap (OMM) build kernel.
    // A temporary memory region for the build is suballocated using the scratch buffer manager attached to the
    // command list. The size of this memory region is determined automatically inside this function.
    // - DX11: Not supported.
    // - DX12: Maps to NvAPI_D3D12_BuildRaytracingOpacityMicromapArray and requires NVAPI.
    // - Vulkan: Maps to vkCmdBuildMicromapsEXT.
    void BuildOpacityMicromap(CommandList* commandList, RT::OpacityMicromap* omm, const RT::OpacityMicromapDesc& desc);

    // Builds or updates a bottom-level ray tracing acceleration structure (BLAS).
    // A temporary memory region for the build is suballocated using the scratch buffer manager attached to the
    // command list. The size of this memory region is determined automatically inside this function.
    // The type of operation to perform is specified by the buildFlags parameter.
    // When building a new BLAS, the amount of memory allocated for it must be sufficient to build the BLAS
    // for the provided geometry. Usually this is achieved by passing the same geometry descriptors to this function
    // and to Device::createAccelStruct(...).
    // When updating a BLAS, the geometries and primitive counts must match the BLAS that was previously built,
    // and the BLAS must have been built with the AllowUpdate flag.
    // If compaction is enabled when building the BLAS, the BLAS cannot be rebuilt or updated later, it can only
    // be compacted.
    // - DX11: Not supported.
    // - DX12: Maps to BuildRaytracingAccelerationStructure, or NvAPI_D3D12_BuildRaytracingAccelerationStructureEx
    //   if Opacity Micromaps or Line-Swept Sphere geometries are supported by the device.
    // - Vulkan: Maps to vkCmdBuildAccelerationStructuresKHR.
    // If NVRHI is built with RTXMU enabled, all BLAS builds, updates and compactions are handled by RTXMU.
    // Note that RTXMU currently doesn't support OMM or LSS.
    void BuildBottomLevelAccelStruct(CommandList* commandList, RT::AccelStruct* as, const RT::GeometryDesc* pGeometries, size_t numGeometries, RT::AccelStructBuildFlags buildFlags = RT::AccelStructBuildFlags_None);

    // Compacts all bottom-level ray tracing acceleration structures (BLASes) that are currently available
    // for compaction. This process is handled by the RTXMU library. If NVRHI is built without RTXMU,
    // this function has no effect.
    void CompactBottomLevelAccelStructs(CommandList* commandList);

    // Copies a ray tracing acceleration structure to another memory location.
    // This function clones the acceleration structure, creating a copy that can be used independently.
    // - DX11: Not supported.
    // - DX12: Maps to ID3D12GraphicsCommandList4::CopyRaytracingAccelerationStructure with
    //   D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_CLONE.
    // - Vulkan: Maps to vkCmdCopyAccelerationStructureKHR or vkCmdCopyAccelerationStructureToMemoryKHR.
    void CopyRaytracingAccelerationStructure(CommandList* commandList, RT::AccelStruct* destination, RT::AccelStruct* source);

    // Builds or updates a top-level ray tracing acceleration structure (TLAS).
    // A temporary memory region for the build is suballocated using the scratch buffer manager attached to the
    // command list. The size of this memory region is determined automatically inside this function.
    // The type of operation to perform is specified by the buildFlags parameter.
    // When building a new TLAS, the amount of memory allocated for it must be sufficient to build the TLAS
    // for the provided geometry. Usually this is achieved by making sure that the instance count does not exceed
    // that provided to Device::createAccelStruct(...).
    // When updating a TLAS, the instance counts and types must match the TLAS that was previously built,
    // and the TLAS must have been built with the AllowUpdate flag.
    // - DX11: Not supported.
    // - DX12: Maps to BuildRaytracingAccelerationStructure.
    // - Vulkan: Maps to vkCmdBuildAccelerationStructuresKHR.
    void BuildTopLevelAccelStruct(CommandList* commandList, RT::AccelStruct* as, const RT::InstanceDesc* pInstances, size_t numInstances, RT::AccelStructBuildFlags buildFlags = RT::AccelStructBuildFlags_None);

    // Performs one of the supported operations on clustered ray tracing acceleration structures (CLAS).
    // See the comments to rt::cluster::OperationDesc for more information.
    // - DX11: Not supported.
    // - DX12: Maps to NvAPI_D3D12_RaytracingExecuteMultiIndirectClusterOperation and requires NVAPI.
    // - Vulkan: Not supported.
    void ExecuteMultiIndirectClusterOperation(CommandList* commandList, const RT::Cluster::OperationDesc& desc);

    // Builds or updates a top-level ray tracing acceleration structure (TLAS) using instance data provided
    // through a buffer on the GPU. The buffer must be pre-filled with rt::InstanceDesc structures using a
    // copy operation or a shader. No validation on the buffer contents is performed by NVRHI, and no state
    // or liveness tracking is done for the referenced BLAS'es.
    // See the comment to buildTopLevelAccelStruct(...) for more information.
    // - DX11: Not supported.
    // - DX12: Maps to BuildRaytracingAccelerationStructure.
    // - Vulkan: Maps to vkCmdBuildAccelerationStructuresKHR.
    void BuildTopLevelAccelStructFromBuffer(CommandList* commandList, RT::AccelStruct* as, RHI::Buffer* instanceBuffer, uint64 instanceBufferOffset, size_t numInstances, RT::AccelStructBuildFlags buildFlags = RT::AccelStructBuildFlags_None);

    // Converts one or several CoopVec compatible matrices between layouts in GPU memory.
    // Source and destination buffers must be different.
    // - DX11: Not supported.
    // - DX12: Maps to ConvertLinearAlgebraMatrix.
    // - Vulkan: Maps to vkCmdConvertCooperativeVectorMatrixNV.
    void ConvertCoopVecMatrices(CommandList* commandList, const CoopVec::ConvertMatrixLayoutDesc* convertDescs, size_t numDescs);

    // Starts measuring GPU execution time using the provided timer query at this point in the command list.
    // Use endTimerQuery(...) to stop measuring time, and Device::getTimerQueryTime(...) to get the results later.
    // The same timer query cannot be used multiple times within the same command list, or in different
    // command lists until it is resolved.
    // - DX11: Maps to Begin and End calls on two ID3D11Query objects.
    // - DX12: Maps to EndQuery.
    // - Vulkan: Maps to vkCmdResetQueryPool and vkCmdWriteTimestamp.
    void BeginTimerQuery(CommandList* commandList, TimerQuery* query);

    // Stops measuring GPU execution time using the provided timer query at this point in the command list.
    // beginTimerQuery(...) must have been used on the same timer query in this command list previously.
    // - DX11: Maps to End calls on two ID3D11Query objects.
    // - DX12: Maps to EndQuery and ResolveQueryData.
    // - Vulkan: Maps to vkCmdWriteTimestamp.
    void EndTimerQuery(CommandList* commandList, TimerQuery* query);

    // Places a debug marker denoting the beginning of a range of commands in the command list.
    // Use endMarker() to denote the end of the range. Ranges may be nested, i.e. calling beginMarker(...)
    // multiple times, followed by multiple endMarker(), is allowed.
    // - DX11: Maps to ID3DUserDefinedAnnotation::BeginEvent.
    // - DX12: Maps to PIXBeginEvent.
    // - Vulkan: Maps to cmdBeginDebugUtilsLabelEXT or cmdDebugMarkerBeginEXT.
    void BeginMarker(CommandList* commandList, const char* name);

    // Places a debug marker denoting the end of a range of commands in the command list.
    // - DX11: Maps to ID3DUserDefinedAnnotation::EndEvent.
    // - DX12: Maps to PIXEndEvent.
    // - Vulkan: Maps to cmdEndDebugUtilsLabelEXT or cmdDebugMarkerEndEXT.
    void EndMarker(CommandList* commandList);

    // Enables or disables the automatic barrier placement on set[...]State, copy, write, and clear operations.
    // By default, automatic barriers are enabled, but can be optionally disabled to improve CPU performance
    // and/or specific barrier placement. When automatic barriers are disabled, it is application's responsibility
    // to set correct states for all used resources.
    void SetEnableAutomaticBarriers(CommandList* commandList, bool enable);

    // Sets the necessary resource states for all non-permanent resources used in the binding set.
    void SetResourceStatesForBindingSet(CommandList* commandList, BindingSet* bindingSet);

    // Sets the necessary resource states for all targets of the framebuffer.
    NVRHI_API void SetResourceStatesForFramebuffer(CommandList* commandList, Framebuffer* framebuffer);

    // Enables or disables the placement of UAV barriers for the given texture (DX12/VK) or all resources (DX11)
    // between draw or dispatch calls. Disabling UAV barriers may improve performance in cases when the same
    // resource is used by multiple draws or dispatches, but they don't depend on each other's results.
    // Note that this only affects barriers between multiple uses of the same texture as a UAV, and the
    // transition barrier when the texture is first used as a UAV will still be placed.
    // - DX11: Maps to NvAPI_D3D11_BeginUAVOverlap (once - see source code) and requires NVAPI.
    // - DX12, Vulkan: Does not map to any specific API calls, affects NVRHI automatic barriers.
    void SetEnableUavBarriersForTexture(CommandList* commandList, Texture* texture, bool enableBarriers);

    // Enables or disables the placement of UAV barriers for the given buffer (DX12/VK) or all resources (DX11)
    // between draw or dispatch calls.
    // See the comment to setEnableUavBarriersForTexture(...) for more information.
    void SetEnableUavBarriersForBuffer(CommandList* commandList, Buffer* buffer, bool enableBarriers);

    // Informs the command list state tracker of the current state of a texture or some of its subresources.
    // This function must be called after opening the command list and before the first use of any textures
    // that do not have the keepInitialState flag set, and that were not transitioned to a permanent state
    // previously using setPermanentTextureState(...).
    void BeginTrackingTextureState(CommandList* commandList, Texture* texture, TextureSubresourceSet subresources, ResourceStates stateBits);

    // Informs the command list state tracker of the current state of a buffer.
    // See the comment to beginTrackingTextureState(...) for more information.
    void BeginTrackingBufferState(CommandList* commandList, Buffer* buffer, ResourceStates stateBits);

    // Places the necessary barriers to make sure that the texture or some of its subresources are in the given
    // state. If the texture or subresources are already in that state, no action is performed.
    // If the texture was previously transitioned to a permanent state, the new state must be compatible
    // with that permanent state, and no action is performed.
    // The barriers are not immediately submitted to the underlying graphics API, but are placed to the pending
    // list instead. Call commitBarriers() to submit them to the graphics API explicitly or set graphics
    // or other type of state.
    // Has no effect on DX11.
    void SetTextureState(CommandList* commandList, Texture* texture, TextureSubresourceSet subresources, ResourceStates stateBits);

    // Places the necessary barriers to make sure that the buffer is in the given state.
    // See the comment to setTextureState(...) for more information.
    // Has no effect on DX11.
    void SetBufferState(CommandList* commandList, Buffer* buffer, ResourceStates stateBits);

    // Places the necessary barriers to make sure that the underlying buffer for the acceleration structure is
    // in the given state. See the comment to setTextureState(...) for more information.
    // Has no effect on DX11.
    void SetAccelStructState(CommandList* commandList, RT::AccelStruct* as, ResourceStates stateBits);

    // Places the necessary barriers to make sure that the entire texture is in the given state, and marks that
    // state as the texture's permanent state. Once a texture is transitioned into a permanent state, its state
    // can not be modified. This can improve performance by excluding the texture from automatic state tracking
    // in the future.
    // The barriers are not immediately submitted to the underlying graphics API, but are placed to the pending
    // list instead. Call commitBarriers() to submit them to the graphics API explicitly or set graphics
    // or other type of state.
    // Note that the permanent state transitions affect all command lists, and are only applied when the command
    // list that sets them is executed. If the command list is closed but not executed, the permanent states
    // will be abandoned.
    // Has no effect on DX11.
    void SetPermanentTextureState(CommandList* commandList, Texture* texture, ResourceStates stateBits);

    // Places the necessary barriers to make sure that the buffer is in the given state, and marks that state
    // as the buffer's permanent state. See the comment to setPermanentTextureState(...) for more information.
    // Has no effect on DX11.
    void SetPermanentBufferState(CommandList* commandList, Buffer* buffer, ResourceStates stateBits);

    // Flushes the barriers from the pending list into the graphics API command list.
    // Has no effect on DX11.
    void CommitBarriers(CommandList* commandList);

    // Returns the current tracked state of a texture subresource.
    // If the state is not known to the command list, returns ResourceStates::Unknown. Using the texture in this
    // state is not allowed.
    // On DX11, always returns ResourceStates::Common.
    ResourceStates GetTextureSubresourceState(CommandList* commandList, Texture* texture, ArraySlice arraySlice, MipLevel mipLevel);

    // Returns the current tracked state of a buffer.
    // See the comment to getTextureSubresourceState(...) for more information.
    ResourceStates GetBufferState(CommandList* commandList, Buffer* buffer);

    // Returns the owning device, does NOT call AddRef on it.
    Device* GetDevice(CommandList* commandList);

    // Returns the CommandListParameters structure that was used to create the command list.
    const CommandListParameters& GetDesc(CommandList* commandList);

    // Returns the total size of the chunks created by the upload and scratch managers. The chunks are only
    // freed when the command list is destroyed, so this never decreases. Not safe to call while another thread
    // is recording into this command list.
    // - DX11: Always returns zeros.
    [[nodiscard]] CommandListMemoryUsage GetInternalMemoryUsage(CommandList* commandList);

    using CommandListHandle = RefCountPtr<CommandList>;

    //////////////////////////////////////////////////////////////////////////
    // Device
    //////////////////////////////////////////////////////////////////////////

    struct Device;
    uint32 AddRef(Device* resource);
    uint32 Release(Device* resource);

    HeapHandle CreateHeap(Device* device, const HeapDesc& d);

    // Optional TLAS prebuild query. See doc/memory-queries.md for the contract
    // and backend limitations.
    bool QueryTopLevelAccelStructPrebuildInfo(Device* device, const RT::AccelStructDesc& desc, uint32 instanceCount, RT::AccelStructPrebuildInfo& outInfo);

    TextureHandle CreateTexture(Device* device, const TextureDesc& d);
    MemoryRequirements GetTextureMemoryRequirements(Device* device, Texture* texture);
    bool BindTextureMemory(Device* device, Texture* texture, Heap* heap, uint64 offset);

    TextureHandle CreateHandleForNativeTexture(Device* device, ObjectType objectType, Object texture, const TextureDesc& desc);

    StagingTextureHandle CreateStagingTexture(Device* device, const TextureDesc& d, CpuAccessMode cpuAccess);
    void* MapStagingTexture(Device* device, StagingTexture* tex, const TextureSlice& slice, CpuAccessMode cpuAccess, size_t* outRowPitch);
    void UnmapStagingTexture(Device* device, StagingTexture* tex);

    void GetTextureTiling(Device* device, Texture* texture, uint32* numTiles, PackedMipDesc* desc, TileShape* tileShape, uint32* subresourceTilingsNum, SubresourceTiling* subresourceTilings);
    void UpdateTextureTileMappings(Device* device, Texture* texture, const TextureTilesMapping* tileMappings, uint32 numTileMappings, CommandQueue executionQueue = CommandQueue_Graphics);

    SamplerFeedbackTextureHandle CreateSamplerFeedbackTexture(Device* device, Texture* pairedTexture, const SamplerFeedbackTextureDesc& desc);
    SamplerFeedbackTextureHandle CreateSamplerFeedbackForNativeTexture(Device* device, ObjectType objectType, Object texture, Texture* pairedTexture);

    BufferHandle CreateBuffer(Device* device, const BufferDesc& d);
    void* MapBuffer(Device* device, Buffer* buffer, CpuAccessMode cpuAccess);
    void UnmapBuffer(Device* device, Buffer* buffer);
    MemoryRequirements GetBufferMemoryRequirements(Device* device, Buffer* buffer);
    bool BindBufferMemory(Device* device, Buffer* buffer, Heap* heap, uint64 offset);

    BufferHandle CreateHandleForNativeBuffer(Device* device, ObjectType objectType, Object buffer, const BufferDesc& desc);

    ShaderHandle CreateShader(Device* device, const ShaderDesc& d, const void* binary, size_t binarySize);
    ShaderHandle CreateShaderSpecialization(Device* device, Shader* baseShader, const ShaderSpecialization* constants, uint32 numConstants);
    ShaderLibraryHandle CreateShaderLibrary(Device* device, const void* binary, size_t binarySize);

    SamplerHandle CreateSampler(Device* device, const SamplerDesc& d);

    // Note: vertexShader is only necessary on D3D11, otherwise it may be null
    InputLayoutHandle CreateInputLayout(Device* device, const VertexAttributeDesc* d, uint32 attributeCount, Shader* vertexShader);

    // Event queries
    EventQueryHandle CreateEventQuery(Device* device);
    void SetEventQuery(Device* device, EventQuery* query, CommandQueue queue);
    bool PollEventQuery(Device* device, EventQuery* query);
    void WaitEventQuery(Device* device, EventQuery* query);
    void ResetEventQuery(Device* device, EventQuery* query);

    // Timer queries - see also begin/endTimerQuery in CommandList
    TimerQueryHandle CreateTimerQuery(Device* device);
    bool PollTimerQuery(Device* device, TimerQuery* query);
    // returns time in seconds
    float GetTimerQueryTime(Device* device, TimerQuery* query);
    void ResetTimerQuery(Device* device, TimerQuery* query);

    // Returns the API kind that the RHI backend is running on top of.
    GraphicsAPI GetGraphicsAPI(Device* device);

    FramebufferHandle CreateFramebuffer(Device* device, const FramebufferDesc& desc);

    GraphicsPipelineHandle CreateGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, const FramebufferInfo& fbinfo);

    [[deprecated("Use createGraphicsPipeline with FramebufferInfo instead")]]
    GraphicsPipelineHandle CreateGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc, Framebuffer* fb);

    ComputePipelineHandle CreateComputePipeline(Device* device, const ComputePipelineDesc& desc);

    MeshletPipelineHandle CreateMeshletPipeline(Device* device, const MeshletPipelineDesc& desc, const FramebufferInfo& fbinfo);

    [[deprecated("Use createMeshletPipeline with FramebufferInfo instead")]]
    MeshletPipelineHandle CreateMeshletPipeline(Device* device, const MeshletPipelineDesc& desc, Framebuffer* fb);

    RT::PipelineHandle CreateRayTracingPipeline(Device* device, const RT::PipelineDesc& desc);

    BindingLayoutHandle CreateBindingLayout(Device* device, const BindingLayoutDesc& desc);
    BindingLayoutHandle CreateBindlessLayout(Device* device, const BindlessLayoutDesc& desc);

    BindingSetHandle CreateBindingSet(Device* device, const BindingSetDesc& desc, BindingLayout* layout);
    DescriptorTableHandle CreateDescriptorTable(Device* device, BindingLayout* layout);

    void ResizeDescriptorTable(Device* device, DescriptorTable* descriptorTable, uint32 newSize, bool keepContents = true);
    bool WriteDescriptorTable(Device* device, DescriptorTable* descriptorTable, const BindingSetItem& item);

    RT::OpacityMicromapHandle CreateOpacityMicromap(Device* device, const RT::OpacityMicromapDesc& desc);
    RT::AccelStructHandle CreateAccelStruct(Device* device, const RT::AccelStructDesc& desc);
    MemoryRequirements GetAccelStructMemoryRequirements(Device* device, RT::AccelStruct* as);
    RT::Cluster::OperationSizeInfo GetClusterOperationSizeInfo(Device* device, const RT::Cluster::OperationParams& params);
    bool BindAccelStructMemory(Device* device, RT::AccelStruct* as, Heap* heap, uint64 offset);

    CommandListHandle CreateCommandList(Device* device, const CommandListParameters& params = CommandListParameters());
    uint64 ExecuteCommandLists(Device* device, CommandList* const* pCommandLists, size_t numCommandLists, CommandQueue executionQueue = CommandQueue_Graphics);
    void QueueWaitForCommandList(Device* device, CommandQueue waitQueue, CommandQueue executionQueue, uint64 instance);
    // returns true if the wait completes successfully, false if detecting a problem (e.g. device removal)
    bool WaitForIdle(Device* device);

    CommandListLifetimeTrackerHandle CreateCommandListLifetimeTracker(Device* device, CommandQueue executionQueue);

    // Releases the resources that were referenced in the command lists that have finished executing.
    // IMPORTANT: Call this method at least once per frame.
    void RunGarbageCollection(Device* device);

    bool QueryFeatureSupport(Device* device, Feature feature, void* pInfo = nullptr, size_t infoSize = 0);

    FormatSupport QueryFormatSupport(Device* device, Format format);

    // Returns aggregate CoopVec support information.
    // Deprecated for new code: use queryCoopVecMatMulFormatSupport(...) and
    // queryCoopVecTrainingFormatSupport(...) instead.
    // Some backends may not populate matMulFormats; use queryCoopVecMatMulFormatSupport(...)
    // to query specific matrix multiplication combinations.
    CoopVec::DeviceFeatures QueryCoopVecFeatures(Arena* arena, Device* device);

    // Queries support for CoopVec matrix multiplication with the given type combination.
    // combination.transposeSupported is ignored; transpose capability is reported in MatMulFormatSupport.
    CoopVec::MatMulFormatSupport QueryCoopVecMatMulFormatSupport(Device* device, const CoopVec::MatMulFormatCombo& combination);

    // Queries training support for the given accumulation component type (typically Float16 or Float32).
    // See TrainingFormatSupport for details on what each flag means.
    CoopVec::TrainingFormatSupport QueryCoopVecTrainingFormatSupport(Device* device, CoopVec::DataType componentType);

    // Calculates and returns the on-device size for a CoopVec matrix of the given dimensions, type and layout.
    size_t GetCoopVecMatrixSize(Device* device, CoopVec::DataType type, CoopVec::MatrixLayout layout, int rows, int columns);

    Object GetNativeQueue(Device* device, ObjectType objectType, CommandQueue queue);

    MessageCallback GetMessageCallback(Device* device);

    // Front-end for executeCommandLists(..., 1) for compatibility and convenience
    inline uint64 ExecuteCommandList(Device* device, CommandList* commandList, CommandQueue executionQueue = CommandQueue_Graphics)
    { return ExecuteCommandLists(device, &commandList, 1, executionQueue); }

    // Returns a native object or interface, for example ID3D11Device*, or nullptr if unavailable. Does *not* AddRef it.
    Object GetNativeObject(Texture* texture, ObjectType objectType);
    Object GetNativeObject(Buffer* buffer, ObjectType objectType);
    Object GetNativeObject(CommandList* commandList, ObjectType objectType);
    Object GetNativeObject(Device* device, ObjectType objectType);

    // Returns false without changing the output when unavailable
    bool QueryMemoryRequirements(Texture* texture, MemoryRequirements& outRequirements);
    bool QueryMemoryRequirements(Buffer* buffer, MemoryRequirements& outRequirements);

    // Number of resources that are still alive, for leak checks. Always 0 when NDEBUG is defined.
    uint32 GetLiveResourceCount();

    using DeviceHandle = RefCountPtr<Device>;
}

#undef NVRHI_ENUM_CLASS_FLAG_OPERATORS

namespace RHI
{
    using ::HashValue;

    template <typename T>
    inline size_t HashValue(const RefCountPtr<T>& s)
    {
        return HashValue(s.Get());
    }

    inline size_t HashValue(const TextureSubresourceSet& s)
    {
        size_t hash = 0;
        HashCombine(hash, s.baseMipLevel);
        HashCombine(hash, s.numMipLevels);
        HashCombine(hash, s.baseArraySlice);
        HashCombine(hash, s.numArraySlices);
        return hash;
    }

    inline size_t HashValue(const BufferRange& s)
    {
        size_t hash = 0;
        HashCombine(hash, s.byteOffset);
        HashCombine(hash, s.byteSize);
        return hash;
    }

    inline size_t HashValue(const BindingSetItem& s)
    {
        size_t value = 0;
        HashCombine(value, s.resourceHandle);
        HashCombine(value, s.slot);
        HashCombine(value, s.type);
        HashCombine(value, s.dimension);
        HashCombine(value, s.format);
        HashCombine(value, s.overrideComponentMapping);
        HashCombine(value, s.rawData[0]);
        HashCombine(value, s.rawData[1]);
        return value;
    }

    inline size_t HashValue(const BindingSetDesc& s)
    {
        return HashValue(s.bindings);
    }

    inline size_t HashValue(const FramebufferInfo& s)
    {
        size_t hash = 0;
        for (auto format : s.colorFormats)
            HashCombine(hash, format);
        HashCombine(hash, s.depthFormat);
        HashCombine(hash, s.sampleCount);
        HashCombine(hash, s.sampleQuality);
        return hash;
    }

    inline size_t HashValue(const BlendState::RenderTarget& s)
    {
        size_t hash = 0;
        HashCombine(hash, s.blendEnable);
        HashCombine(hash, s.srcBlend);
        HashCombine(hash, s.destBlend);
        HashCombine(hash, s.blendOp);
        HashCombine(hash, s.srcBlendAlpha);
        HashCombine(hash, s.destBlendAlpha);
        HashCombine(hash, s.blendOpAlpha);
        HashCombine(hash, s.colorWriteMask);
        return hash;
    }

    inline size_t HashValue(const BlendState& s)
    {
        size_t hash = 0;
        HashCombine(hash, s.alphaToCoverageEnable);
        for (const auto& target : s.targets)
            HashCombine(hash, target);
        return hash;
    }

    inline size_t HashValue(const VariableRateShadingState& s)
    {
        size_t hash = 0;
        HashCombine(hash, s.enabled);
        HashCombine(hash, s.shadingRate);
        HashCombine(hash, s.pipelinePrimitiveCombiner);
        HashCombine(hash, s.imageCombiner);
        return hash;
    }
}
