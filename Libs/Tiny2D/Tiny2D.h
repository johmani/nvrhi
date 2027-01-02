#pragma once

#include "engine.h"

#if defined(TINY2D_AS_SHAREDLIB) 
#   if defined(TINY2D_BUILD) 
#       if defined(_MSC_VER)
#           define TINY2D_API __declspec(dllexport)
#       elif defined(__GNUC__)
#           define TINY2D_API __attribute__((visibility("default")))
#       else
#           define TINY2D_API
#       endif
#   else 
#       if defined(_MSC_VER)
#           define TINY2D_API __declspec(dllimport)
#       else
#           define TINY2D_API
#       endif
#   endif
#else
#  define TINY2D_API
#endif

struct ViewData;

namespace Tiny2D {

	typedef ViewData* ViewHandle;

	struct Stats
	{
		uint32 LineCount = 0;
		uint32 quadCount = 0;
		uint32 boxCount = 0;
	};

	struct LineDesc
	{
		Math::float3 from = { 0.0f,0.0f ,0.0f };
		Math::float3 to = { 0.0f,0.0f ,0.0f };
		Math::float4 fromColor = { 1.0f, 1.0f, 1.0f, 1.0f };
		Math::float4 toColor = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 1.0f;
	};

#ifdef ENABLE_TINY2D_SPRITE
	struct QuadDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		Math::float3 scale    = { 1.0f, 1.0f, 1.0f };
		Math::float2 minUV = { 0.0f,0.0f };
		Math::float2 maxUV = { 1.0f,1.0f };
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		RHI::Texture* texture = nullptr;
		uint32 id = (uint32)-1;
	};
#endif
		
	struct CircleDesc
	{
		Math::float3 position = { 0.0f, 0.0f, 0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		float radius = 0.5f;
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 0.02f;
		float smoothness = 0.005f;
	};

	struct WireBoxDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		Math::float3 scale = { 1.0f, 1.0f, 1.0f };
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 1.0f;
	};

	struct WireSphereDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		float radius = 0.5f;
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 0.01f;
	};

	struct WireCylinderDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		float radius = 0.5f;
		float height = 1.0f;
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 1.0f;
	};
	
	struct WireCapsuleDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		float radius = 0.5f;
		float height = 1.0f;
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 1.0f;
	};

	struct AABBDesc
	{
		Math::float3 min = { -1.0f, -1.0f, -1.0f };
		Math::float3 max = { 1.0f, 1.0f, 1.0f };
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float thickness = 1.0f;
	};

	struct BoxDesc
	{
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		Math::float3 scale = { 1.0f, 1.0f, 1.0f };
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
	};

#ifdef ENABLE_TINY2D_TEXT
	struct TextDesc
	{
		std::string_view text;
		Math::float3 position = { 0.0f,0.0f ,0.0f };
		Math::quat rotation = { 0.0f, 0.0f,0.0f ,1.0f };
		Math::float3 scale = { 1.0f, 1.0f, 1.0f };
		Math::float4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		float kerningOffset = 0.0f;
	};
#endif

	struct ViewDesc
	{
		Math::float4x4 viewProj;
		Math::int2 viewSize = { 1920, 1080 };
		RHI::Format renderTargetColorFormat = RHI::Format_RGBA8_UNORM;
		uint8 sampleCount = 4;
	};

	TINY2D_API void Init(RHI::Device* device);
	TINY2D_API void Shutdown();

	TINY2D_API void BeginScene(ViewHandle& viewHandle, RHI::CommandList* commandList, const ViewDesc& desc);
	TINY2D_API void EndScene();
	TINY2D_API void DestroyView(ViewHandle& viewHandle);
	TINY2D_API RHI::Texture* GetColorTarget(ViewHandle viewHandle);
	TINY2D_API RHI::Texture* GetDepthTarget(ViewHandle viewHandle);
	TINY2D_API RHI::Texture* GetEntitiesIDTarget(ViewHandle viewHandle);
	TINY2D_API const Stats& GetStats(ViewHandle viewHandle);

	TINY2D_API void DrawLine(const LineDesc& desc);
	TINY2D_API void DrawLineList(const Math::float3* points, uint32 size, const Math::float4& color = { 1.0f, 1.0f, 1.0f , 1.0f }, float thickness = 1.0f);
	TINY2D_API void DrawLineStrip(const Math::float3* points, uint32 size, const Math::float4& color = { 1.0f, 1.0f, 1.0f  , 1.0f }, float thickness = 1.0f);
	TINY2D_API void DrawCircle(const CircleDesc& desc);
#ifdef ENABLE_TINY2D_SPRITE
	TINY2D_API void DrawQuad(const QuadDesc& desc);
#endif
#ifdef ENABLE_TINY2D_TEXT
	TINY2D_API void DrawText(const TextDesc& desc);
#endif
	
	TINY2D_API void DrawWireBox(const WireBoxDesc& desc);
	TINY2D_API void DrawWireSphere(const WireSphereDesc& desc);
	TINY2D_API void DrawWireCylinder(const WireCylinderDesc& desc);
	TINY2D_API void DrawWireCapsule(const WireCapsuleDesc& desc);
	TINY2D_API void DrawMeshWireframe(Math::float4x4 wt, const Math::float3* vertices, size_t vertexCount, const uint32* indices = nullptr, size_t indexCount = 0, const Math::float4& color = Math::float4(1));

	TINY2D_API void DrawAABB(const AABBDesc& desc);
	TINY2D_API void DrawBox(const BoxDesc& desc);
};

#ifdef TINY2D_IMPLEMENTATION

#if NVRHI_HAS_D3D11
#include "Embeded/dxbc/line_main_vs.bin.h"
#include "Embeded/dxbc/line_main_ps.bin.h"
#include "Embeded/dxbc/line_main_gs.bin.h"
#include "Embeded/dxbc/circle_main_vs.bin.h"
#include "Embeded/dxbc/circle_main_ps.bin.h"
#include "Embeded/dxbc/box_main_vs.bin.h"
#include "Embeded/dxbc/box_main_ps.bin.h"
#ifdef ENABLE_TINY2D_SPRITE
#include "Embeded/dxbc/sprite_main_vs.bin.h"
#include "Embeded/dxbc/sprite_main_ps.bin.h"
#endif
#ifdef ENABLE_TINY2D_TEXT
#include "Embeded/dxbc/text_main_vs.bin.h"
#include "Embeded/dxbc/text_main_ps.bin.h"
#endif
#endif

#if NVRHI_HAS_D3D12
#include "Embeded/dxil/line_main_vs.bin.h"
#include "Embeded/dxil/line_main_ps.bin.h"
#include "Embeded/dxil/line_main_gs.bin.h"
#include "Embeded/dxil/circle_main_vs.bin.h"
#include "Embeded/dxil/circle_main_ps.bin.h"
#include "Embeded/dxil/box_main_vs.bin.h"
#include "Embeded/dxil/box_main_ps.bin.h"
#ifdef ENABLE_TINY2D_SPRITE
#include "Embeded/dxil/sprite_main_vs.bin.h"
#include "Embeded/dxil/sprite_main_ps.bin.h"
#endif
#ifdef ENABLE_TINY2D_TEXT
#include "Embeded/dxil/text_main_vs.bin.h"
#include "Embeded/dxil/text_main_ps.bin.h"
#endif
#endif

#if NVRHI_HAS_VULKAN
#include "Embeded/spirv/line_main_vs.bin.h"
#include "Embeded/spirv/line_main_ps.bin.h"
#include "Embeded/spirv/line_main_gs.bin.h"
#include "Embeded/spirv/circle_main_vs.bin.h"
#include "Embeded/spirv/circle_main_ps.bin.h"
#include "Embeded/spirv/box_main_vs.bin.h"
#include "Embeded/spirv/box_main_ps.bin.h"
#ifdef ENABLE_TINY2D_SPRITE
#include "Embeded/spirv/sprite_main_vs.bin.h"
#include "Embeded/spirv/sprite_main_ps.bin.h"
#endif
#ifdef ENABLE_TINY2D_TEXT
#include "Embeded/spirv/text_main_vs.bin.h"
#include "Embeded/spirv/text_main_ps.bin.h"
#endif
#endif

// The sprite and text code is kept from the original Tiny2D and is not ported yet:
// it uses std and the old NVRHI API, sprites need bindless textures (not in D3D11)
// and text needs msdf-atlas-gen
#if defined(ENABLE_TINY2D_SPRITE) || defined(ENABLE_TINY2D_TEXT)
#error "Tiny2D sprite and text drawing are not ported yet"
#endif

#define RENDERING_COLOR 0x0000ffff

using namespace Core;

//////////////////////////////////////////////////////////////////////////
// Descriptor Table Manager
//////////////////////////////////////////////////////////////////////////

#if defined(ENABLE_TINY2D_SPRITE) || defined(ENABLE_TINY2D_TEXT)
typedef int DescriptorIndex;

struct DescriptorTableManager
{
	RHI::DescriptorTableHandle descriptorTable;

	void Init(RHI::IDevice* device, RHI::IBindingLayout* layout)
	{
		m_Device = device;

		descriptorTable = m_Device->createDescriptorTable(layout);

		size_t capacity = descriptorTable->getCapacity();
		m_AllocatedDescriptors.Resize(capacity);
		m_Descriptors.Resize(capacity);
		std::memset(m_Descriptors.data(), 0, sizeof(RHI::BindingSetItem) * capacity);
	}

	~DescriptorTableManager()
	{
		for (auto& descriptor : m_Descriptors)
		{
			if (descriptor.resourceHandle)
			{
				descriptor.resourceHandle->Release();
				descriptor.resourceHandle = nullptr;
			}
		}
	}

	DescriptorIndex CreateDescriptor(RHI::BindingSetItem item)
	{
		const auto& found = m_DescriptorIndexMap.Find(item);
		if (found != m_DescriptorIndexMap.end())
			return found->second;

		uint32_t capacity = descriptorTable->getCapacity();
		bool foundFreeSlot = false;
		uint32_t index = 0;
		for (index = m_SearchStart; index < capacity; index++)
		{
			if (!m_AllocatedDescriptors[index])
			{
				foundFreeSlot = true;
				break;
			}
		}

		if (!foundFreeSlot)
		{
			uint32_t newCapacity = Math::max(64u, capacity * 2); // handle the initial case when capacity == 0
			m_Device->resizeDescriptorTable(descriptorTable, newCapacity);
			m_AllocatedDescriptors.Resize(newCapacity);
			m_Descriptors.Resize(newCapacity);

			// zero-fill the new descriptors
			std::memset(&m_Descriptors[capacity], 0, sizeof(RHI::BindingSetItem) * (newCapacity - capacity));

			index = capacity;
			capacity = newCapacity;
		}

		item.slot = index;
		m_SearchStart = index + 1;
		m_AllocatedDescriptors[index] = true;
		m_Descriptors[index] = item;
		m_DescriptorIndexMap[item] = index;
		m_Device->writeDescriptorTable(descriptorTable, item);

		if (item.resourceHandle)
			item.resourceHandle->AddRef();

		return index;
	}

	void ReleaseDescriptor(DescriptorIndex index)
	{
		RHI::BindingSetItem& descriptor = m_Descriptors[index];

		if (descriptor.resourceHandle)
			descriptor.resourceHandle->Release();

		// Erase the existing descriptor from the index map to prevent its "reuse" later
		const auto indexMapEntry = m_DescriptorIndexMap.Find(m_Descriptors[index]);
		if (indexMapEntry != m_DescriptorIndexMap.end())
			m_DescriptorIndexMap.erase(indexMapEntry);

		descriptor = RHI::BindingSetItemNone(index);

		m_Device->writeDescriptorTable(descriptorTable, descriptor);

		m_AllocatedDescriptors[index] = false;
		m_SearchStart = Math::min(m_SearchStart, index);
	}

private:
	struct BindingSetItemHasher
	{
		size_t operator()(const RHI::BindingSetItem& item) const
		{
			size_t hash = 0;
			RHI::hash_combine(hash, item.resourceHandle);
			RHI::hash_combine(hash, item.type);
			RHI::hash_combine(hash, item.format);
			RHI::hash_combine(hash, item.dimension);
			RHI::hash_combine(hash, item.rawData[0]);
			RHI::hash_combine(hash, item.rawData[1]);
			return hash;
		}
	};

	struct BindingSetItemsEqual
	{
		bool operator()(const RHI::BindingSetItem& a, const RHI::BindingSetItem& b) const
		{
			return a.resourceHandle == b.resourceHandle
				&& a.type == b.type
				&& a.format == b.format
				&& a.dimension == b.dimension
				&& a.subresources == b.subresources;
		}
	};

private:
	RHI::IDevice* m_Device;
	std::vector<RHI::BindingSetItem> m_Descriptors;
	std::unordered_map<RHI::BindingSetItem, DescriptorIndex, BindingSetItemHasher, BindingSetItemsEqual> m_DescriptorIndexMap;
	std::vector<bool> m_AllocatedDescriptors;
	int m_SearchStart = 0;

};
#endif

//////////////////////////////////////////////////////////////////////////
// Framebuffer
//////////////////////////////////////////////////////////////////////////

struct Framebuffer
{
	RHI::FramebufferHandle framebufferHandle;
	RHI::TextureHandle color;
	RHI::TextureHandle depth;
	RHI::TextureHandle resolvedColor;
	RHI::TextureHandle entitiesID;
	
	operator bool() const { return framebufferHandle; }
	operator RHI::Framebuffer*() const { return framebufferHandle.Get(); }
};

void FramebufferReset(Framebuffer& fb)
{
	fb.color.Reset();
	fb.resolvedColor.Reset();
	fb.depth.Reset();
	fb.entitiesID.Reset();
	fb.framebufferHandle.Reset();
}

void FramebufferInit(Framebuffer& fb, RHI::Device* device, Math::int2 size, RHI::Format colorFormat, uint32 sampleCount)
{
	FramebufferReset(fb);

	RHI::TextureDesc desc;

	{
		desc.width = size.x;
		desc.height = size.y;
		desc.initialState = RHI::ResourceStates_RenderTarget;
		desc.isRenderTarget = true;
		desc.useClearValue = true;
		desc.clearValue = RHI::Color(0.f);
		desc.sampleCount = sampleCount;
		desc.dimension = sampleCount > 1 ? RHI::TextureDimension_Texture2DMS : RHI::TextureDimension_Texture2D;
		desc.keepInitialState = true;
		desc.isTypeless = false;
		desc.mipLevels = 1;
		desc.isUAV = sampleCount == 1;
		desc.format = colorFormat;
		desc.debugName = "color";
		fb.color = RHI::CreateTexture(device, desc);
		ASSERT(fb.color);
	}

	{
		desc.format = RHI::Format_R32_UINT;
		desc.debugName = "entitiesID";
		fb.entitiesID = RHI::CreateTexture(device, desc);
		ASSERT(fb.entitiesID);
	}

	{
		const RHI::FormatSupport depthFeatures =
			RHI::FormatSupport_Texture |
			RHI::FormatSupport_DepthStencil |
			RHI::FormatSupport_ShaderLoad;

		const RHI::Format depthFormats[] = {
			RHI::Format_D24S8,
			RHI::Format_D32S8,
			RHI::Format_D32,
			RHI::Format_D16
		};

		desc.format = RHI::Utils::ChooseFormat(device, depthFeatures, depthFormats, 4);
		desc.isTypeless = true;
		desc.initialState = RHI::ResourceStates_DepthWrite;
		desc.clearValue = RHI::Color(1.0f);
		desc.debugName = "Depth";
		fb.depth = RHI::CreateTexture(device, desc);
		ASSERT(fb.depth);
	}

	if (sampleCount > 1)
	{
		desc.sampleCount = 1;
		desc.initialState = RHI::ResourceStates_RenderTarget;
		desc.dimension = RHI::TextureDimension_Texture2D;
		desc.format = colorFormat;
		desc.isUAV = false;
		desc.isTypeless = false;
		desc.debugName = "ResolvedColor";
		fb.resolvedColor = RHI::CreateTexture(device, desc);
		ASSERT(fb.resolvedColor);
	}
	else
	{
		fb.resolvedColor = fb.color;
	}

	{
		RHI::FramebufferDesc fbDesc = {
			.colorAttachments = { { .texture = fb.color.Get() }, { .texture = fb.entitiesID.Get() } },
			.depthAttachment = { .texture = fb.depth.Get() }
		};
		fb.framebufferHandle = RHI::CreateFramebuffer(device, fbDesc);
		ASSERT(fb.framebufferHandle);
	}
}

void FramebufferClear(Framebuffer& fb, RHI::CommandList* commandList)
{
	const RHI::TextureDesc& depthDesc = RHI::GetDesc(fb.depth.Get());
	const RHI::FormatInfo& depthInfo = RHI::GetFormatInfo(depthDesc.format);

	RHI::ClearDepthStencilTexture(commandList, fb.depth.Get(), RHI::AllSubresources, true, 1.0f, depthInfo.hasStencil, 0);
	RHI::ClearTextureFloat(commandList, fb.color.Get(), RHI::AllSubresources, RHI::Color(0.f));
	RHI::ClearTextureUInt(commandList, fb.entitiesID.Get(), RHI::AllSubresources, ~0u);
}

//////////////////////////////////////////////////////////////////////////
//  Font
//////////////////////////////////////////////////////////////////////////

#if defined(ENABLE_TINY2D_TEXT)
#include "msdf-atlas-gen.h"
#include "Embeded/fonts/OpenSans-Regular.h"

struct Font
{
	std::vector<msdf_atlas::GlyphGeometry> glyphs;
	msdf_atlas::FontGeometry fontGeometry;
	RHI::TextureHandle atlasTexture;
};

Ref<Font> CreateFont(RHI::IDevice* device, RHI::ICommandList* commandList, msdfgen::FontHandle* fontHandle)
{
	Ref<Font> font = CreateRef<Font>();

	struct CharsetRange { uint32_t Begin, End; };
	const CharsetRange charsetRanges[] = { { 0x0020, 0x00FF } };

	msdf_atlas::Charset charset;
	for (const CharsetRange& range : charsetRanges)
	{
		for (uint32_t c = range.Begin; c <= range.End; c++)
			charset.add(c);
	}

	double fontScale = 1.0;
	font->fontGeometry = msdf_atlas::FontGeometry(&font->glyphs);
	int glyphsLoaded = font->fontGeometry.loadCharset(fontHandle, fontScale, charset);

	double emSize = 40.0;
	msdf_atlas::TightAtlasPacker atlasPacker;
	atlasPacker.setPixelRange(2.0);
	atlasPacker.setMiterLimit(1.0);
	atlasPacker.setScale(emSize);
	int remaining = atlasPacker.pack(font->glyphs.data(), (int)font->glyphs.size());
	CORE_ASSERT(remaining == 0);

	int width, height;
	atlasPacker.getDimensions(width, height);
	emSize = atlasPacker.getScale();

	const double defaultAngleThreshold = 3.0;
	const uint64_t LCGMultiplier = 6364136223846793005ull;
	const uint64_t LCGIncrement = 1442695040888963407ull;
	const unsigned int THREAD_COUNT = std::thread::hardware_concurrency();

	uint64_t coloringSeed = 0;
	unsigned long long glyphSeed = coloringSeed;
	for (msdf_atlas::GlyphGeometry& glyph : font->glyphs)
	{
		glyphSeed *= LCGMultiplier;
		glyph.edgeColoring(msdfgen::edgeColoringInkTrap, defaultAngleThreshold, glyphSeed);
	}

	msdf_atlas::GeneratorAttributes attributes;
	attributes.config.overlapSupport = true;
	attributes.scanlinePass = true;

	msdf_atlas::ImmediateAtlasGenerator<float, 3, msdf_atlas::msdfGenerator, msdf_atlas::BitmapAtlasStorage<uint8_t, 3>> generator(width, height);
	generator.setAttributes(attributes);
	generator.setThreadCount(std::thread::hardware_concurrency());
	generator.generate(font->glyphs.data(), (int)font->glyphs.size());

	msdfgen::BitmapConstRef<uint8_t, 3> bitmap = (msdfgen::BitmapConstRef<uint8_t, 3>)generator.atlasStorage();
	std::vector<uint8_t> rgbaData(bitmap.width * bitmap.height * 4);

	for (size_t i = 0; i < bitmap.width * bitmap.height; ++i)
	{
		rgbaData[i * 4 + 0] = bitmap.pixels[i * 3 + 0];
		rgbaData[i * 4 + 1] = bitmap.pixels[i * 3 + 1];
		rgbaData[i * 4 + 2] = bitmap.pixels[i * 3 + 2];
		rgbaData[i * 4 + 3] = 255;
	}

	RHI::TextureDesc desc;
	desc.width = bitmap.width;
	desc.height = bitmap.height;
	desc.format = RHI::Format_RGBA8_UNORM;
	desc.debugName = "memory";
	RHI::TextureHandle texture = device->createTexture(desc);

	commandList->beginTrackingTextureState(texture, RHI::AllSubresources, RHI::ResourceStates_Common);
	commandList->writeTexture(texture, 0, 0, (void*)rgbaData.data(), desc.width * 4);
	commandList->setPermanentTextureState(texture, RHI::ResourceStates_ShaderResource);
	commandList->commitBarriers();

	font->atlasTexture = texture;

	return font;
}

Ref<Font> LoadFont(RHI::IDevice* device, RHI::ICommandList* commandList, std::filesystem::path& filePath)
{
	msdfgen::FreetypeHandle* ft = msdfgen::initializeFreetype();
	CORE_ASSERT(ft, "Failed to initialize FreeType");
	msdfgen::FontHandle* fontHandle = msdfgen::loadFont(ft, filePath.string().c_str());
	CORE_ASSERT(fontHandle, "Failed to load font data");

	Ref<Font> font = CreateFont(device, commandList, fontHandle);

	msdfgen::destroyFont(fontHandle);
	msdfgen::deinitializeFreetype(ft);

	return font;
}

Ref<Font> LoadFontFromMemory(RHI::IDevice* device, RHI::ICommandList* commandList, uint8_t* bytes, int size)
{
	msdfgen::FreetypeHandle* ft = msdfgen::initializeFreetype();
	CORE_ASSERT(ft, "Failed to initialize FreeType");
	msdfgen::FontHandle* font = msdfgen::loadFontData(ft, bytes, size);
	CORE_ASSERT(font, "Failed to load font data");

	Ref<Font> fontAsset = CreateFont(device, commandList, font);

	msdfgen::destroyFont(font);
	msdfgen::deinitializeFreetype(ft);

	return fontAsset;
}
#endif

//////////////////////////////////////////////////////////////////////////
// Line Pass
//////////////////////////////////////////////////////////////////////////

struct LinePass
{
	struct LineVertex
	{
		Math::float3 position;
		Math::float4 color;
		float thickness;
	};

	RHI::Device* device = nullptr;
	RHI::BufferHandle vertexBuffer;
	RHI::InputLayoutHandle inputLayout;
	RHI::GraphicsPipelineHandle pso;

	LineVertex* vertexBufferBase = nullptr;
	LineVertex* vertexBufferPtr = nullptr;
	uint32 maxLinesCount = 1024;
	uint32 vertexCount = 0;

	~LinePass()
	{
		if (vertexBufferBase)
			MemFree(vertexBufferBase);
	}
};

void LinePassInit(LinePass& pass, RHI::Device* pDevice, RHI::Shader* vertexShader)
{
	pass.device = pDevice;

	// vertex input
	{
		RHI::VertexAttributeDesc attributes[] = {
			{ "POSITION",   RHI::Format_RGB32_FLOAT,  1, 0, offsetof(LinePass::LineVertex, position) , sizeof(LinePass::LineVertex), false },
			{ "COLOR",      RHI::Format_RGBA32_FLOAT, 1, 0, offsetof(LinePass::LineVertex, color)    , sizeof(LinePass::LineVertex), false },
			{ "THICKNESS",  RHI::Format_R32_FLOAT,    1, 0, offsetof(LinePass::LineVertex, thickness), sizeof(LinePass::LineVertex), false },
		};
		pass.inputLayout = RHI::CreateInputLayout(pass.device, attributes, 3, vertexShader);
	}

	const size_t byteSize = sizeof(LinePass::LineVertex) * pass.maxLinesCount * 2;
	RHI::BufferDesc vertexBufferDesc;
	vertexBufferDesc.byteSize = byteSize;
	vertexBufferDesc.isVertexBuffer = true;
	vertexBufferDesc.debugName = "Line-VertexBuffer";
	vertexBufferDesc.initialState = RHI::ResourceStates_VertexBuffer;
	vertexBufferDesc.keepInitialState = true;
	pass.vertexBuffer = RHI::CreateBuffer(pass.device, vertexBufferDesc);
	ASSERT(pass.vertexBuffer);
	pass.vertexBufferBase = (LinePass::LineVertex*)MemAlloc(byteSize);
	ASSERT(pass.vertexBufferBase);
	pass.vertexBufferPtr = pass.vertexBufferBase;
}

void LinePassResizeBuffer(LinePass& pass, uint32 size = 0)
{
	auto prevMaxLinesCount = pass.maxLinesCount;

	pass.maxLinesCount = size ? size : pass.maxLinesCount * 2;

	LOG_INFO("resize MaxLinesCount LinePass %u -> %u", prevMaxLinesCount, pass.maxLinesCount);

	const size_t byteSize = sizeof(LinePass::LineVertex) * pass.maxLinesCount * 2;
	RHI::BufferDesc vertexBufferDesc;
	vertexBufferDesc.byteSize = byteSize;
	vertexBufferDesc.isVertexBuffer = true;
	vertexBufferDesc.debugName = "Line-VertexBuffer";
	vertexBufferDesc.initialState = RHI::ResourceStates_VertexBuffer;
	vertexBufferDesc.keepInitialState = true;

	auto newVertexBuffer = RHI::CreateBuffer(pass.device, vertexBufferDesc);
	ASSERT(newVertexBuffer);
	auto newBufferBase = (LinePass::LineVertex*)MemAlloc(byteSize);
	ASSERT(newBufferBase);

	memcpy(newBufferBase, pass.vertexBufferBase, sizeof(LinePass::LineVertex) * pass.vertexCount);
	MemFree(pass.vertexBufferBase);

	pass.vertexBufferBase = newBufferBase;
	pass.vertexBufferPtr = pass.vertexBufferBase + pass.vertexCount;
	pass.vertexBuffer = newVertexBuffer;
}

void LinePassBegin(LinePass& pass)
{
	pass.vertexBufferPtr = pass.vertexBufferBase;
	pass.vertexCount = 0;
}

void LinePassEnd(
	LinePass& pass,
	RHI::CommandList* commandList,
		RHI::BindingLayout* viewBindingLayout,
		RHI::BindingSet* viewBindingSets,
		RHI::Framebuffer* framebuffer,
		RHI::Shader* vs,
		RHI::Shader* ps,
		RHI::Shader* gs
)
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::LinesPass::End", RENDERING_COLOR);

	ASSERT(commandList);
	ASSERT(framebuffer);
	ASSERT(pass.vertexCount <= pass.maxLinesCount * 2);

	if (pass.vertexCount <= 0)
		return;

	RHI::WriteBuffer(commandList, pass.vertexBuffer.Get(), pass.vertexBufferBase, sizeof(LinePass::LineVertex) * pass.vertexCount);

	const RHI::FramebufferInfoEx& fbInfo = RHI::GetFramebufferInfo(framebuffer);

	if (!pass.pso)
	{
		RHI::GraphicsPipelineDesc psoDesc;
		psoDesc.VS = vs;
		psoDesc.PS = ps;
		psoDesc.GS = gs;
		psoDesc.inputLayout = pass.inputLayout;
		psoDesc.bindingLayouts = { viewBindingLayout };
		psoDesc.primType = RHI::PrimitiveType_LineList;
		psoDesc.renderState.blendState.alphaToCoverageEnable = true;
		psoDesc.renderState.depthStencilState.depthTestEnable = true;
		psoDesc.renderState.rasterState.cullMode = RHI::RasterCullMode_None;
		psoDesc.renderState.rasterState.frontCounterClockwise = true;
		psoDesc.renderState.rasterState.multisampleEnable = true;
		psoDesc.renderState.rasterState.antialiasedLineEnable = true;

		pass.pso = RHI::CreateGraphicsPipeline(pass.device, psoDesc, fbInfo);
		ASSERT(pass.pso);
	}

	RHI::GraphicsState state;
	state.pipeline = pass.pso.Get();
	state.framebuffer = framebuffer;
	RHI::AddViewportAndScissorRect(state.viewport, RHI::GetViewport(fbInfo));

	RHI::BeginMarker(commandList, "Lines");
	{
		state.bindings = { viewBindingSets };
		state.vertexBuffers = { { .buffer = pass.vertexBuffer.Get(), .slot = 0, .offset = 0 } };
		RHI::SetGraphicsState(commandList, state);

		RHI::DrawArguments args;
		args.vertexCount = pass.vertexCount;
		RHI::Draw(commandList, args);
	}
	RHI::EndMarker(commandList);
}

//////////////////////////////////////////////////////////////////////////
//  Mesh instancing
//////////////////////////////////////////////////////////////////////////

#if defined(ENABLE_TINY2D_SPRITE)
struct spriteAttributes
{
	Math::float3 position;
	Math::quat rotation;
	Math::float3 scale;
	glm::vec4 uv;
	Math::float4 color;
	uint32_t textureID;
	uint32_t id;

	static std::span<RHI::VertexAttributeDesc> GetVertexAttributeDesc()
	{
		static RHI::VertexAttributeDesc attributes[] = {
			{ "POSITION",  RHI::Format_RGB32_FLOAT,	1, 0, offsetof(spriteAttributes, position),	 sizeof(spriteAttributes), true },
			{ "ROTATION",  RHI::Format_RGBA32_FLOAT,	1, 1, offsetof(spriteAttributes, rotation),	 sizeof(spriteAttributes), true },
			{ "SCALE",	   RHI::Format_RGB32_FLOAT,	1, 2, offsetof(spriteAttributes, scale),	 sizeof(spriteAttributes), true },
			{ "UV",		   RHI::Format_RGBA32_FLOAT,	1, 3, offsetof(spriteAttributes, uv),		 sizeof(spriteAttributes), true },
			{ "COLOR",     RHI::Format_RGBA32_FLOAT,	1, 4, offsetof(spriteAttributes, color),	 sizeof(spriteAttributes), true },
			{ "TEXTUREID", RHI::Format_R32_SINT,		1, 5, offsetof(spriteAttributes, textureID), sizeof(spriteAttributes), true },
			{ "ENTITYID",  RHI::Format_R32_SINT,		1, 6, offsetof(spriteAttributes, id)       , sizeof(spriteAttributes), true },
		};

		return attributes;
	}

	static RHI::static_vector<RHI::VertexBufferBinding, RHI::c_MaxVertexAttributes> GetVertexBuffers(RHI::BufferHandle instanceBuffer)
	{
		return {
			{ instanceBuffer, 0, 0 },
			{ instanceBuffer, 1, 0 },
			{ instanceBuffer, 2, 0 },
			{ instanceBuffer, 3, 0 },
			{ instanceBuffer, 4, 0 },
			{ instanceBuffer, 5, 0 },
			{ instanceBuffer, 6, 0 }
		};
	}
};
#endif

template <typename T>
StringView GetInstanceName();

template <typename T>
Slice<const RHI::VertexAttributeDesc> GetInstanceAttributes();

struct CircleAttributes
{
	Math::float3 position;
	float radius;
	Math::quat rotation;
	Math::float4 color;
	float thickness;
};

template <>
inline StringView GetInstanceName<CircleAttributes>() { return "Circles"; }

template <>
inline Slice<const RHI::VertexAttributeDesc> GetInstanceAttributes<CircleAttributes>()
{
	static const RHI::VertexAttributeDesc attributes[] = {
		{ "POSITION",	 RHI::Format_RGB32_FLOAT,   1, 0, offsetof(CircleAttributes, position),	sizeof(CircleAttributes), true },
		{ "RADIUS",		 RHI::Format_R32_FLOAT,     1, 0, offsetof(CircleAttributes, radius),	sizeof(CircleAttributes), true },
		{ "ROTATION",	 RHI::Format_RGBA32_FLOAT,  1, 0, offsetof(CircleAttributes, rotation),	sizeof(CircleAttributes), true },
		{ "COLOR",       RHI::Format_RGBA32_FLOAT,  1, 0, offsetof(CircleAttributes, color),		sizeof(CircleAttributes), true },
		{ "THICKNESS",   RHI::Format_R32_FLOAT,     1, 0, offsetof(CircleAttributes, thickness), sizeof(CircleAttributes), true },
	};

	return Slice<const RHI::VertexAttributeDesc>(attributes);
}

#if defined(ENABLE_TINY2D_TEXT)
struct TextAttributes
{
	Math::float3 position;
	Math::quat rotation;
	Math::float3 scale;
	glm::vec4 uv;
	glm::vec4 color;
	uint32_t textureID;

	static std::span<RHI::VertexAttributeDesc> GetVertexAttributeDesc()
	{
		static RHI::VertexAttributeDesc attributes[] = {
			{ "POSITION",  RHI::Format_RGB32_FLOAT,   1, 0, offsetof(TextAttributes, position),  sizeof(TextAttributes), true },
			{ "ROTATION",  RHI::Format_RGBA32_FLOAT,	 1, 1, offsetof(TextAttributes, rotation),  sizeof(TextAttributes), true },
			{ "SCALE",	   RHI::Format_RGB32_FLOAT,	 1, 2, offsetof(TextAttributes, scale),	    sizeof(TextAttributes), true },
			{ "UV",		   RHI::Format_RGBA32_FLOAT,  1, 3, offsetof(TextAttributes, uv),		sizeof(TextAttributes), true },
			{ "COLOR",     RHI::Format_RGBA32_FLOAT,  1, 4, offsetof(TextAttributes, color),	    sizeof(TextAttributes), true },
			{ "TEXTUREID", RHI::Format_R32_UINT,      1, 5, offsetof(TextAttributes, textureID), sizeof(TextAttributes), true },
		};

		return attributes;
	}

	static RHI::static_vector<RHI::VertexBufferBinding, RHI::c_MaxVertexAttributes> GetVertexBuffers(RHI::BufferHandle instanceBuffer)
	{
		return {
			{ instanceBuffer, 0, 0 },
			{ instanceBuffer, 1, 0 },
			{ instanceBuffer, 2, 0 },
			{ instanceBuffer, 3, 0 },
			{ instanceBuffer, 4, 0 },
			{ instanceBuffer, 5, 0 },
		};
	}
};
#endif

struct BoxAttributes
{
	Math::float3 position;
	Math::quat rotation;
	Math::float3 scale;
	Math::float4 color;
};

template <>
inline StringView GetInstanceName<BoxAttributes>() { return "Boxes"; }

template <>
inline Slice<const RHI::VertexAttributeDesc> GetInstanceAttributes<BoxAttributes>()
{
	static const RHI::VertexAttributeDesc attributes[] = {
		{ "POSITION", RHI::Format_RGB32_FLOAT,  1, 0, offsetof(BoxAttributes, position), sizeof(BoxAttributes), true  },
		{ "ROTATION", RHI::Format_RGBA32_FLOAT, 1, 0, offsetof(BoxAttributes, rotation), sizeof(BoxAttributes), true  },
		{ "SCALE",	  RHI::Format_RGB32_FLOAT,  1, 0, offsetof(BoxAttributes, scale),    sizeof(BoxAttributes), true  },
		{ "COLOR",    RHI::Format_RGBA32_FLOAT, 1, 0, offsetof(BoxAttributes, color),    sizeof(BoxAttributes), true  },
	};

	return Slice<const RHI::VertexAttributeDesc>(attributes);
}

template<typename T>
struct InstancedPass
{
	RHI::Device* device = nullptr;
	RHI::BufferHandle instanceBuffer;
	RHI::InputLayoutHandle inputLayout;
	T* instanceDataBase = nullptr;
	T* instanceDataPtr = nullptr;
	uint32 maxInstanceCount = 5000;
	uint32 instanceCount = 0;
	RHI::GraphicsPipelineHandle pso;

	uint32 vertexCount = 6;

	~InstancedPass()
	{
		if (instanceDataBase)
			MemFree(instanceDataBase);
	}
};

template<typename T>
void InstancedPassInit(InstancedPass<T>& pass, RHI::Device* pDevice, RHI::Shader* vertexShader)
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::InstancedPass::init", RENDERING_COLOR);

	pass.device = pDevice;

	// vertex input
	{
		Slice<const RHI::VertexAttributeDesc> attributes = GetInstanceAttributes<T>();
		pass.inputLayout = RHI::CreateInputLayout(pass.device, attributes.data, (uint32)attributes.count, vertexShader);
	}
	
	// vertex buffer
	{
		const size_t byteSize = sizeof(T) * pass.maxInstanceCount;
		RHI::BufferDesc instanceBufferDesc;
		instanceBufferDesc.byteSize = byteSize;
		instanceBufferDesc.isVertexBuffer = true;
		instanceBufferDesc.debugName = GetInstanceName<T>();
		instanceBufferDesc.initialState = RHI::ResourceStates_VertexBuffer;
		instanceBufferDesc.keepInitialState = true;
		pass.instanceBuffer = RHI::CreateBuffer(pass.device, instanceBufferDesc);
		ASSERT(pass.instanceBuffer);

		pass.instanceDataBase = (T*)MemAlloc(byteSize);
		ASSERT(pass.instanceDataBase);
		pass.instanceDataPtr = pass.instanceDataBase;
	}
}

template<typename T>
void InstancedPassResizeBuffer(InstancedPass<T>& pass, uint32 size = 0)
{
	auto prevMaxQuadCount = pass.maxInstanceCount;
	StringView name = GetInstanceName<T>();

	pass.maxInstanceCount = size ? size : pass.maxInstanceCount * 2;

	LOG_INFO("resize maxInstanceCount %.*s %u -> %u", (int)name.size, name.data, prevMaxQuadCount, pass.maxInstanceCount);

	const size_t byteSize = sizeof(T) * pass.maxInstanceCount;
	RHI::BufferDesc instanceBufferDesc;
	instanceBufferDesc.byteSize = byteSize;
	instanceBufferDesc.isVertexBuffer = true;
	instanceBufferDesc.debugName = name;
	instanceBufferDesc.initialState = RHI::ResourceStates_VertexBuffer;
	instanceBufferDesc.keepInitialState = true;

	auto newBuffer = RHI::CreateBuffer(pass.device, instanceBufferDesc);
	ASSERT(newBuffer);

	auto newBufferBase = (T*)MemAlloc(byteSize);
	ASSERT(newBufferBase);

	memcpy(newBufferBase, pass.instanceDataBase, sizeof(T) * pass.instanceCount);
	MemFree(pass.instanceDataBase);

	pass.instanceDataBase = newBufferBase;
	pass.instanceDataPtr = pass.instanceDataBase + pass.instanceCount;
	pass.instanceBuffer = newBuffer;
}

template<typename T>
void InstancedPassBegin(InstancedPass<T>& pass)
{
	pass.instanceDataPtr = pass.instanceDataBase;
	pass.instanceCount = 0;
}

template<typename T>
void InstancedPassEnd(
	InstancedPass<T>& pass,
	RHI::CommandList* commandList,
		RHI::BindingLayout* bindingLayout,
		RHI::BindingSet* bindings,
		RHI::Framebuffer* fb,
		RHI::Shader* vs,
		RHI::Shader* ps,
		RHI::Shader* gs = nullptr,
		uint32 vertexCount = 6,
		RHI::PrimitiveType primType = RHI::PrimitiveType_TriangleList
)
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::InstancedPass::Render", RENDERING_COLOR);

	if (pass.instanceCount <= 0)
		return;

	RHI::WriteBuffer(commandList, pass.instanceBuffer.Get(), pass.instanceDataBase, sizeof(T) * pass.instanceCount);

	const RHI::FramebufferInfoEx& fbInfo = RHI::GetFramebufferInfo(fb);

	if (!pass.pso)
	{
		CORE_PROFILE_SCOPE_NC("Tiny2D::InstancedPass::CreatePipeline", RENDERING_COLOR);
		RHI::GraphicsPipelineDesc psoDesc;

		psoDesc.VS = vs;
		psoDesc.PS = ps;
		psoDesc.GS = gs;
		psoDesc.inputLayout = pass.inputLayout;
		psoDesc.bindingLayouts = { bindingLayout };
		psoDesc.primType = primType;
		psoDesc.renderState.blendState.alphaToCoverageEnable = true;
		psoDesc.renderState.depthStencilState.depthTestEnable = true;
		psoDesc.renderState.rasterState.cullMode = RHI::RasterCullMode_None;
		psoDesc.renderState.rasterState.frontCounterClockwise = true;
		psoDesc.renderState.rasterState.multisampleEnable = true;
		psoDesc.renderState.rasterState.antialiasedLineEnable = true;

		const RHI::FramebufferDesc& fbDesc = RHI::GetDesc(fb);
		for (uint32 i = 0; i < fbDesc.colorAttachments.size; i++)
		{
			const RHI::TextureDesc& texDesc = RHI::GetDesc(fbDesc.colorAttachments[i].texture);
			const RHI::FormatInfo& formatInfo = RHI::GetFormatInfo(texDesc.format);

			if (formatInfo.hasAlpha)
			{
				RHI::BlendState::RenderTarget& target = psoDesc.renderState.blendState.targets[i];
				target.blendEnable = true;
				target.srcBlend = RHI::BlendFactor_SrcAlpha;
				target.destBlend = RHI::BlendFactor_InvSrcAlpha;
				target.blendOp = RHI::BlendOp_Add;
				target.srcBlendAlpha = RHI::BlendFactor_One;
				target.destBlendAlpha = RHI::BlendFactor_One;
				target.blendOpAlpha = RHI::BlendOp_Add;
				target.colorWriteMask = RHI::ColorMask_All;
			}
		}

		pass.pso = RHI::CreateGraphicsPipeline(pass.device, psoDesc, fbInfo);
		ASSERT(pass.pso);
	}

	// draw
	{
		CORE_PROFILE_SCOPE_NC("Tiny2D::InstancedPass::draw", RENDERING_COLOR);

		RHI::GraphicsState state;
		state.pipeline = pass.pso.Get();
		state.framebuffer = fb;
		RHI::AddViewportAndScissorRect(state.viewport, RHI::GetViewport(fbInfo));

		RHI::BeginMarker(commandList, GetInstanceName<T>());
		{
			state.bindings = { bindings };
			state.vertexBuffers = { { .buffer = pass.instanceBuffer.Get(), .slot = 0, .offset = 0 } };
			RHI::SetGraphicsState(commandList, state);
			RHI::DrawArguments args;
			args.vertexCount = vertexCount;
			args.instanceCount = pass.instanceCount;
			RHI::Draw(commandList, args);
		}
		RHI::EndMarker(commandList);
	}
}

//////////////////////////////////////////////////////////////////////////
// Renderer
//////////////////////////////////////////////////////////////////////////

struct ViewBuffer
{
	Math::float4x4 ViewProjMatrix;
	Math::float2 viewSize;
	Math::float2 padding;
};

struct ViewData
{
	Framebuffer framebuffer;
	RHI::BindingSetHandle bindingSet;
	RHI::BufferHandle viewBuffer;

	LinePass line;
#if defined(ENABLE_TINY2D_SPRITE)
	InstancedPass<spriteAttributes> sprite;
#endif
	InstancedPass<CircleAttributes> circle;
#if defined(ENABLE_TINY2D_TEXT)
	InstancedPass<TextAttributes> text;
#endif
	InstancedPass<BoxAttributes> box;
	Tiny2D::Stats stats;
};

struct RendererData
{
	RHI::Device* device = nullptr;
	RHI::CommandList* commandList = nullptr;
	
	RHI::BindingLayoutHandle bindingLayout;
#if defined(ENABLE_TINY2D_SPRITE) || defined(ENABLE_TINY2D_TEXT)
	RHI::BindingLayoutHandle bindlessLayout;
	RHI::SamplerHandle sampler;
	DescriptorTableManager descriptorTableManager;
#endif
	
#if defined(ENABLE_TINY2D_SPRITE)
	RHI::TextureHandle whiteTexture;
#endif

	RHI::ShaderHandle lineVertexShader;
	RHI::ShaderHandle linePixelShader;
	RHI::ShaderHandle lineGeoShader;

#if defined(ENABLE_TINY2D_SPRITE)
	RHI::ShaderHandle spriteVertexShader;
	RHI::ShaderHandle spritePixelShader;
#endif

	RHI::ShaderHandle circleVertexShader;
	RHI::ShaderHandle circlePixelShader;

#if defined(ENABLE_TINY2D_TEXT)
	RHI::ShaderHandle textVertexShader;
	RHI::ShaderHandle textPixelShader;
#endif

	RHI::ShaderHandle boxVertexShader;
	RHI::ShaderHandle boxPixelShader;

#if defined(ENABLE_TINY2D_TEXT)
	Ref<Font> defaultFont;
#endif
	ViewData* fd = nullptr;
};

static RendererData* s_Data = nullptr;

void Tiny2D::Init(RHI::Device* device)
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::Init", RENDERING_COLOR);

	ASSERT(!s_Data);
	s_Data = new RendererData();
	s_Data->device = device;

	{
		RHI::ShaderDesc vsDesc;
		vsDesc.shaderType = RHI::ShaderType_Vertex;
		vsDesc.entryName = "main_vs";

		RHI::ShaderDesc psDesc;
		psDesc.shaderType = RHI::ShaderType_Pixel;
		psDesc.entryName = "main_ps";

		RHI::ShaderDesc gsDesc;
		gsDesc.entryName = "main_gs";
		gsDesc.shaderType = RHI::ShaderType_Geometry;

		{
			vsDesc.debugName = "line_vs";
			psDesc.debugName = "line_ps";
			gsDesc.debugName = "line_gs";
			s_Data->lineVertexShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(line_main_vs), {}, vsDesc);
			s_Data->linePixelShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(line_main_ps), {}, psDesc);
			s_Data->lineGeoShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(line_main_gs), {}, gsDesc);
			ASSERT(s_Data->lineVertexShader);
			ASSERT(s_Data->linePixelShader);
			ASSERT(s_Data->lineGeoShader);
		}

#if defined(ENABLE_TINY2D_SPRITE)
		{
			vsDesc.debugName = "sprite_vs";
			psDesc.debugName = "sprite_ps";
			s_Data->spriteVertexShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(sprite_main_vs), {}, vsDesc);
			s_Data->spritePixelShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(sprite_main_ps), {}, psDesc);
			CORE_ASSERT(s_Data->spriteVertexShader);
			CORE_ASSERT(s_Data->spritePixelShader);
		}
#endif

		{
			vsDesc.debugName = "circle_vs";
			psDesc.debugName = "circle_ps";
			s_Data->circleVertexShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(circle_main_vs), {}, vsDesc);
			s_Data->circlePixelShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(circle_main_ps), {}, psDesc);
			ASSERT(s_Data->circleVertexShader);
			ASSERT(s_Data->circlePixelShader);
		}

#if defined(ENABLE_TINY2D_TEXT)
		{
			vsDesc.debugName = "text_vs";
			psDesc.debugName = "text_ps";
			s_Data->textVertexShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(text_main_vs), {}, vsDesc);
			s_Data->textPixelShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(text_main_ps), {}, psDesc);
			CORE_ASSERT(s_Data->textVertexShader);
			CORE_ASSERT(s_Data->textPixelShader);
		}
#endif

		{
			vsDesc.debugName = "box_vs";
			psDesc.debugName = "box_ps";
			s_Data->boxVertexShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(box_main_vs), {}, vsDesc);
			s_Data->boxPixelShader = Core::GPU::CreateStaticShader(device, STATIC_SHADER(box_main_ps), {}, psDesc);
			ASSERT(s_Data->boxVertexShader);
			ASSERT(s_Data->boxPixelShader);
		}
	}

#if defined(ENABLE_TINY2D_SPRITE) || defined(ENABLE_TINY2D_TEXT)
	{
		RHI::BindlessLayoutDesc bindlessLayoutDesc;
		bindlessLayoutDesc.visibility = RHI::ShaderType_Pixel;
		bindlessLayoutDesc.firstSlot = 0;
		bindlessLayoutDesc.maxCapacity = 1024;
		bindlessLayoutDesc.registerSpaces = {
			RHI::BindingLayoutItemTexture_SRV(1)
		};
		s_Data->bindlessLayout = device->createBindlessLayout(bindlessLayoutDesc);
		s_Data->descriptorTableManager.Init(device, s_Data->bindlessLayout);
	}

	{
		auto desc = RHI::SamplerDesc()
			.setAllFilters(false)
			.setAllAddressModes(RHI::SamplerAddressMode_Clamp)
			.setAllFilters(true)
			.setAllAddressModes(RHI::SamplerAddressMode_Wrap)
			.setMaxAnisotropy(16);
		s_Data->sampler = device->createSampler(desc);
		CORE_VERIFY(s_Data->sampler);
	}
#endif

	{
		RHI::BindingLayoutItem descItems[] = { RHI::BindingLayoutItemVolatileConstantBuffer(0) };
		RHI::BindingLayoutDesc desc = {
			.visibility = RHI::ShaderType_All,
			.bindings = descItems
		};
		s_Data->bindingLayout = RHI::CreateBindingLayout(s_Data->device, desc);
		ASSERT(s_Data->bindingLayout);
	}

#if defined(ENABLE_TINY2D_SPRITE) || defined(ENABLE_TINY2D_TEXT)
	{
		RHI::CommandListHandle cl = device->createCommandList();
		cl->open();

		{
			uint32_t whiteImage = 0xffffffff;
			RHI::TextureDesc textureDesc;
			textureDesc.format = RHI::Format_RGBA8_UNORM;
			textureDesc.width = 1;
			textureDesc.height = 1;
			textureDesc.mipLevels = 1;

			textureDesc.debugName = "whiteTexture";
			s_Data->whiteTexture = device->createTexture(textureDesc);

			cl->beginTrackingTextureState(s_Data->whiteTexture, RHI::AllSubresources, RHI::ResourceStates_Common);
			cl->writeTexture(s_Data->whiteTexture, 0, 0, &whiteImage, 4);
			cl->setPermanentTextureState(s_Data->whiteTexture, RHI::ResourceStates_ShaderResource);
			cl->commitBarriers();

			auto ind = s_Data->descriptorTableManager.CreateDescriptor(RHI::BindingSetItemTexture_SRV(0, s_Data->whiteTexture));
		}

		s_Data->defaultFont = LoadFontFromMemory(device, cl, OpenSans_Regular_ttf, OpenSans_Regular_ttf_len);

		cl->close();
		device->executeCommandList(cl);
	}
#endif
}

void Tiny2D::Shutdown()
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::Shutdown", RENDERING_COLOR);

	RHI::WaitForIdle(s_Data->device);
	delete s_Data;
	s_Data = nullptr;
}

void Tiny2D::BeginScene(Tiny2D::ViewHandle& viewHandle, RHI::CommandList* commandList, const ViewDesc& desc)
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::BeginScene", RENDERING_COLOR);

	s_Data->commandList = commandList;
	
	if (!viewHandle)
	{
		viewHandle = new ViewData();

		LinePassInit(viewHandle->line, s_Data->device, s_Data->lineVertexShader.Get());
		InstancedPassInit(viewHandle->circle, s_Data->device, s_Data->circleVertexShader.Get());
		InstancedPassInit(viewHandle->box, s_Data->device, s_Data->boxVertexShader.Get());
	}

	ViewData* viewData = viewHandle;

	s_Data->fd = viewData;

	if (!viewData->viewBuffer)
	{
		viewData->viewBuffer = RHI::CreateBuffer(s_Data->device, RHI::Utils::CreateVolatileConstantBufferDesc(sizeof(ViewBuffer), "ViewBuffer", 16));
		ASSERT(viewData->viewBuffer);
	}

	if (!viewData->framebuffer)
	{
		FramebufferInit(viewData->framebuffer, s_Data->device, { desc.viewSize.x, desc.viewSize.y }, desc.renderTargetColorFormat, desc.sampleCount);
	}

	// resize
	const RHI::TextureDesc& rt = RHI::GetDesc(viewData->framebuffer.color.Get());
	if (rt.width != (uint32)desc.viewSize.x || rt.height != (uint32)desc.viewSize.y
		|| rt.format != desc.renderTargetColorFormat || rt.sampleCount != desc.sampleCount)
	{
		viewData->line.pso.Reset();
		viewData->circle.pso.Reset();
		viewData->box.pso.Reset();

		FramebufferInit(viewData->framebuffer, s_Data->device, { desc.viewSize.x, desc.viewSize.y }, desc.renderTargetColorFormat, desc.sampleCount);
	}

	FramebufferClear(viewData->framebuffer, commandList);

	{
		ViewBuffer viewBuffer = {};
		viewBuffer.ViewProjMatrix = desc.viewProj;
		viewBuffer.viewSize = { (float)desc.viewSize.x, (float)desc.viewSize.y };
		RHI::WriteBuffer(commandList, viewData->viewBuffer.Get(), &viewBuffer, sizeof(ViewBuffer));
	}

	{
		viewData->stats.quadCount = viewData->circle.instanceCount;
		viewData->stats.boxCount = viewData->box.instanceCount;
		viewData->stats.LineCount = viewData->line.vertexCount / 2;

		LinePassBegin(viewData->line);
		InstancedPassBegin(viewData->circle);
		InstancedPassBegin(viewData->box);
	}
}

void Tiny2D::EndScene()
{
	CORE_PROFILE_SCOPE_NC("Tiny2D::EndScene", RENDERING_COLOR);
	BUILTIN_PROFILE(s_Data->device, s_Data->commandList, "Tiny2D");

	ViewData* viewData = s_Data->fd;

	if (!viewData->bindingSet)
	{
		RHI::BindingSetItem descItems[] = { RHI::BindingSetItemConstantBuffer(0, viewData->viewBuffer.Get()) };
		RHI::BindingSetDesc desc = {
			.bindings = descItems
		};

		viewData->bindingSet = RHI::CreateBindingSet(s_Data->device, desc, s_Data->bindingLayout.Get());
		ASSERT(viewData->bindingSet);
	}

	LinePassEnd(viewData->line,
		s_Data->commandList,
		s_Data->bindingLayout.Get(),
		viewData->bindingSet.Get(),
		viewData->framebuffer,
		s_Data->lineVertexShader.Get(),
		s_Data->linePixelShader.Get(),
		s_Data->lineGeoShader.Get()
	);

#if defined(ENABLE_TINY2D_SPRITE)
	InstancedPassEnd(viewData->sprite,
		s_Data->commandList,
		{ s_Data->bindingLayout ,s_Data->bindlessLayout },
		{ viewData->bindingSet, s_Data->descriptorTableManager.descriptorTable.Get() },
		viewData->framebuffer,
		s_Data->spriteVertexShader, s_Data->spritePixelShader, nullptr
	);
#endif

#if defined(ENABLE_TINY2D_TEXT)
	InstancedPassEnd(viewData->text,
		s_Data->commandList,
		{ s_Data->bindingLayout ,s_Data->bindlessLayout },
		{ viewData->bindingSet, s_Data->descriptorTableManager.descriptorTable.Get() },
		viewData->framebuffer,
		s_Data->textVertexShader, s_Data->textPixelShader, nullptr
	);
#endif

	InstancedPassEnd(viewData->circle,
		s_Data->commandList,
		s_Data->bindingLayout.Get(),
		viewData->bindingSet.Get(),
		viewData->framebuffer,
		s_Data->circleVertexShader.Get(),
		s_Data->circlePixelShader.Get()
	);

	InstancedPassEnd(viewData->box,
		s_Data->commandList,
		s_Data->bindingLayout.Get(),
		viewData->bindingSet.Get(),
		viewData->framebuffer,
		s_Data->boxVertexShader.Get(),
		s_Data->boxPixelShader.Get(),
		nullptr,
		36
	);

	const RHI::TextureDesc& colorDesc = RHI::GetDesc(viewData->framebuffer.color.Get());
	if (colorDesc.sampleCount > 1)
	{
		const RHI::TextureSubresourceSet subresources(0, 1, 0, 1);
		RHI::ResolveTexture(s_Data->commandList, viewData->framebuffer.resolvedColor.Get(), subresources, viewData->framebuffer.color.Get(), subresources);
	}

	s_Data->fd = nullptr;
	s_Data->commandList = nullptr;
}

void Tiny2D::DestroyView(ViewHandle& viewHandle)
{
	delete viewHandle;
	viewHandle = nullptr;
}

RHI::Texture* Tiny2D::GetColorTarget(ViewHandle viewHandle) { return viewHandle->framebuffer.resolvedColor.Get(); }
RHI::Texture* Tiny2D::GetDepthTarget(ViewHandle viewHandle) { return viewHandle->framebuffer.depth.Get(); }
RHI::Texture* Tiny2D::GetEntitiesIDTarget(ViewHandle viewHandle) { return viewHandle->framebuffer.entitiesID.Get(); }
const Tiny2D::Stats& Tiny2D::GetStats(ViewHandle viewHandle) { return viewHandle->stats; }

//////////////////////////////////////////////////////////////////////////
// Draw
//////////////////////////////////////////////////////////////////////////

void Tiny2D::DrawLine(const Tiny2D::LineDesc& desc)
{
	auto& lines = s_Data->fd->line;

	if (lines.vertexCount + 2 > lines.maxLinesCount * 2)
		LinePassResizeBuffer(lines);

	lines.vertexBufferPtr->position = desc.from;
	lines.vertexBufferPtr->color = desc.fromColor;
	lines.vertexBufferPtr->thickness = desc.thickness;
	lines.vertexBufferPtr++;

	lines.vertexBufferPtr->position = desc.to;
	lines.vertexBufferPtr->color = desc.toColor;
	lines.vertexBufferPtr->thickness = desc.thickness;
	lines.vertexBufferPtr++;

	lines.vertexCount += 2;
}

void Tiny2D::DrawLineList(const Math::float3* points, uint32 size, const Math::float4& color, float thickness)
{
	ASSERT(points);

	auto& lines = s_Data->fd->line;

	uint32 requiredSize = lines.vertexCount + size;
	if (requiredSize >= lines.maxLinesCount * 2)
		LinePassResizeBuffer(lines, requiredSize * 2);

	if (size % 2 != 0)
	{
		LOG_WARN("Line lists require an even number of points, The input size is (%u).", size);
		return;
	}

	for (uint32 i = 0; i < size - 1; i += 2)
	{
		lines.vertexBufferPtr->position = points[i];
		lines.vertexBufferPtr->thickness = thickness;
		lines.vertexBufferPtr->color = color;
		lines.vertexBufferPtr++;

		lines.vertexBufferPtr->position = points[i + 1];
		lines.vertexBufferPtr->thickness = thickness;
		lines.vertexBufferPtr->color = color;
		lines.vertexBufferPtr++;

		lines.vertexCount += 2;
	}
}

void Tiny2D::DrawLineStrip(const Math::float3* points, uint32 size, const Math::float4& color, float thickness)
{
	ASSERT(points);

	if (size < 2)
	{
		LOG_ERROR("at least 2 points are required, The input size is (%u).", size);
		return;
	}

	auto& lines = s_Data->fd->line;

	uint32 requiredSize = lines.vertexCount + (size - 1) * 2;
	if (requiredSize >= lines.maxLinesCount * 2)
		LinePassResizeBuffer(lines, requiredSize * 2);

	for (uint32 i = 0; i < size - 1; i++)
	{
		lines.vertexBufferPtr->position = points[i];
		lines.vertexBufferPtr->thickness = thickness;
		lines.vertexBufferPtr->color = color;
		lines.vertexBufferPtr++;

		lines.vertexBufferPtr->position = points[i + 1];
		lines.vertexBufferPtr->thickness = thickness;
		lines.vertexBufferPtr->color = color;
		lines.vertexBufferPtr++;

		lines.vertexCount += 2;
	}
}

void Tiny2D::DrawWireBox(const WireBoxDesc& desc)
{
	auto transform = Math::transformMatrix(desc.position, desc.rotation, desc.scale);

	Math::float3 vertices[8] = {
		Math::float3(-0.5f, -0.5f, -0.5f), // Bottom-left-front
		Math::float3(0.5f, -0.5f, -0.5f),  // Bottom-right-front
		Math::float3(0.5f, -0.5f,  0.5f),  // Bottom-right-back
		Math::float3(-0.5f, -0.5f,  0.5f), // Bottom-left-back
		Math::float3(-0.5f,  0.5f, -0.5f), // Top-left-front
		Math::float3(0.5f,  0.5f, -0.5f),  // Top-right-front
		Math::float3(0.5f,  0.5f,  0.5f),  // Top-right-back
		Math::float3(-0.5f,  0.5f,  0.5f)  // Top-left-back
	};

	Math::float3 transformedVertices[8];
	for (size_t i = 0; i < 8; i++)
	{
		Math::float4 p = transform * Math::float4(vertices[i].x, vertices[i].y, vertices[i].z, 1.0f);
		transformedVertices[i] = { p.x, p.y, p.z };
	}

	// Define the line segments of the box
	Math::float3 boxLines[24] = {
		// Top edges
		transformedVertices[4], transformedVertices[5],
		transformedVertices[5], transformedVertices[6],
		transformedVertices[6], transformedVertices[7],
		transformedVertices[7], transformedVertices[4],
		// Bottom edges
		transformedVertices[0], transformedVertices[1],
		transformedVertices[1], transformedVertices[2],
		transformedVertices[2], transformedVertices[3],
		transformedVertices[3], transformedVertices[0],
		// Vertical edges
		transformedVertices[0], transformedVertices[4],
		transformedVertices[1], transformedVertices[5],
		transformedVertices[2], transformedVertices[6],
		transformedVertices[3], transformedVertices[7]
	};

	Tiny2D::DrawLineList(boxLines, 24, desc.color, desc.thickness);
}

void Tiny2D::DrawWireSphere(const WireSphereDesc& desc)
{
	Tiny2D::DrawCircle({
		.position = desc.position,
		.rotation = desc.rotation,
		.radius = desc.radius,
		.color = desc.color,
		.thickness = desc.thickness,
	});

	Tiny2D::DrawCircle({
		.position = desc.position,
		.rotation = desc.rotation * Math::angleAxis(Math::c_Pi * 0.5f, Math::float3(1.0f, 0.0f, 0.0f)),
		.radius = desc.radius,
		.color = desc.color,
		.thickness = desc.thickness,
	});

	Tiny2D::DrawCircle({
		.position = desc.position,
		.rotation = desc.rotation * Math::angleAxis(Math::c_Pi * 0.5f, Math::float3(0.0f, 1.0f, 0.0f)),
		.radius = desc.radius,
		.color = desc.color,
		.thickness = desc.thickness,
	});
}

void Tiny2D::DrawWireCylinder(const WireCylinderDesc& desc)
{
	float r = desc.radius;
	float halfHeight = desc.height * 0.5f;

	Math::float3 topPos = desc.position + desc.rotation * Math::float3(0, halfHeight, 0);
	Math::float3 bottomPos = desc.position + desc.rotation * Math::float3(0, -halfHeight, 0);
	Math::float3 up = Math::normalize(topPos - bottomPos);
	Math::float3 temp = (Math::abs(up.x) < 0.99f) ? Math::float3(1, 0, 0) : Math::float3(0, 0, 1);
	Math::float3 right = Math::normalize(Math::cross(up, temp));
	Math::float3 forward = Math::normalize(Math::cross(right, up));

	{
		Math::float3 p[8] = {
			topPos + right * r, bottomPos + right * r,
			topPos + forward * r, bottomPos + forward * r,
			topPos - right * r, bottomPos - right * r,
			topPos - forward * r, bottomPos - forward * r
		};

		Tiny2D::DrawLineList(p, 8, desc.color, desc.thickness);
	}

	auto drawFullCircle = [&](Math::float3 center, Math::float3 axis) {
		Math::float3 points[33];

		Math::float3 tangent = Math::normalize(Math::cross(axis, right));
		if (Math::dot(tangent, tangent) < 1e-4f) tangent = Math::normalize(Math::cross(axis, forward));
		Math::float3 bitangent = Math::normalize(Math::cross(axis, tangent));

		constexpr float step = Math::c_TwoPi / 32.0f;
		
		for (int i = 0; i <= 32; i++)
			points[i] = center + (tangent * Math::cos(i * step) + bitangent * Math::sin(i * step)) * r;

		Tiny2D::DrawLineStrip(points, 33, desc.color, desc.thickness);
	};

	drawFullCircle(topPos, up);
	drawFullCircle(bottomPos, up);
}

void Tiny2D::DrawWireCapsule(const WireCapsuleDesc& desc)
{
	float r = desc.radius;
	float halfHeight = desc.height * 0.5f;

	Math::float3 topPos = desc.position + desc.rotation * Math::float3(0, halfHeight, 0);
	Math::float3 bottomPos = desc.position + desc.rotation * Math::float3(0, -halfHeight, 0);
	Math::float3 up = Math::normalize(topPos - bottomPos);
	Math::float3 temp = (Math::abs(up.x) < 0.99f) ? Math::float3(1, 0, 0) : Math::float3(0, 0, 1);
	Math::float3 right = Math::normalize(Math::cross(up, temp));
	Math::float3 forward = Math::normalize(Math::cross(right, up));

	{
		Math::float3 p[8] = {
			topPos + right * r, bottomPos + right * r,
			topPos + forward * r, bottomPos + forward * r,
			topPos - right * r, bottomPos - right * r,
			topPos - forward * r, bottomPos - forward * r
		};
		Tiny2D::DrawLineList(p, 8, desc.color, desc.thickness);
	}

	auto drawFullCircle = [&](Math::float3 center, Math::float3 axis) {

		Math::float3 points[33];

		Math::float3 tangent = Math::normalize(Math::cross(axis, right));
		if (Math::dot(tangent, tangent) < 1e-4f) tangent = Math::normalize(Math::cross(axis, forward));
		Math::float3 bitangent = Math::normalize(Math::cross(axis, tangent));

		constexpr float step = Math::c_TwoPi / 32.0f;

		for (int i = 0; i <= 32; i++)
			points[i] = center + (tangent * Math::cos(i * step) + bitangent * Math::sin(i * step)) * r;

		Tiny2D::DrawLineStrip(points, 33, desc.color, desc.thickness);
	};

	drawFullCircle(topPos, up);
	drawFullCircle(bottomPos, up);

	auto drawHalfCircle = [&](Math::float3 axis) {
		
		Math::float3 points[17];
		Math::float3 tangent = Math::normalize(Math::cross(axis, up));
		if (Math::dot(tangent, tangent) < 1e-4f) tangent = Math::normalize(Math::cross(axis, right));
		Math::float3 bitangent = Math::normalize(Math::cross(axis, tangent));
		
		constexpr float step = Math::c_TwoPi / 32.0f;

		for (int i = 32; i >= 16; i--)
			points[32 - i] = topPos + (tangent * Math::cos(i * step) + bitangent * Math::sin(i * step)) * r;
		
		Tiny2D::DrawLineStrip(points, 17, desc.color, desc.thickness);

		for (int i = 0; i < 17; i++)
			points[i] = bottomPos + (tangent * Math::cos(i * step) + bitangent * Math::sin(i * step)) * r;
		
		Tiny2D::DrawLineStrip(points, 17, desc.color, desc.thickness);
	};

	drawHalfCircle(right);
	drawHalfCircle(forward);
}

static Math::float3 Transform(const Math::float3& v, const Math::float4x4& m)
{
	Math::float4 p = m * Math::float4(v.x, v.y, v.z, 1.0f);
	return { p.x, p.y, p.z };
}

void Tiny2D::DrawMeshWireframe(Math::float4x4 wt, const Math::float3* vertices, size_t vertexCount, const uint32* indices, size_t indexCount, const Math::float4& color)
{
	if (indices && indexCount >= 3)
	{
		for (size_t i = 0; i < indexCount; i += 3)
		{
			Math::float3 a = Transform(vertices[indices[i + 0]], wt);
			Math::float3 b = Transform(vertices[indices[i + 1]], wt);
			Math::float3 c = Transform(vertices[indices[i + 2]], wt);

			Tiny2D::DrawLine({ .from = a, .to = b, .fromColor = color, .toColor = color });
			Tiny2D::DrawLine({ .from = b, .to = c, .fromColor = color, .toColor = color });
			Tiny2D::DrawLine({ .from = c, .to = a, .fromColor = color, .toColor = color });
		}
	}
	else
	{
		for (size_t i = 0; i + 2 < vertexCount; i += 3)
		{
			Math::float3 a = Transform(vertices[i + 0], wt);
			Math::float3 b = Transform(vertices[i + 1], wt);
			Math::float3 c = Transform(vertices[i + 2], wt);

			Tiny2D::DrawLine({ .from = a, .to = b, .fromColor = color, .toColor = color });
			Tiny2D::DrawLine({ .from = b, .to = c, .fromColor = color, .toColor = color });
			Tiny2D::DrawLine({ .from = c, .to = a, .fromColor = color, .toColor = color });
		}
	}
}

void Tiny2D::DrawAABB(const AABBDesc& aabb)
{
	Math::float3 diff = aabb.max - aabb.min;
	Math::float3 shift = { Math::abs(diff.x), Math::abs(diff.y), Math::abs(diff.z) };

	Math::float3 top1 = aabb.max;
	Math::float3 top2 = aabb.max - Math::float3(shift.x, 0.0f, 0.0f);
	Math::float3 top3 = aabb.max - Math::float3(shift.x, 0.0f, shift.z);
	Math::float3 top4 = aabb.max - Math::float3(0.0f, 0.0f, shift.z);

	Math::float3 bottom1 = aabb.min + Math::float3(shift.x, 0.0f, shift.z);
	Math::float3 bottom2 = aabb.min + Math::float3(0.0f, 0.0f, shift.z);
	Math::float3 bottom3 = aabb.min;
	Math::float3 bottom4 = aabb.min + Math::float3(shift.x, 0.0f, 0.0f);

	Math::float3 boxLines[24] = {
		top1, top2, top2, top3, top3, top4, top4, top1,
		bottom1, bottom2, bottom2, bottom3, bottom3, bottom4, bottom4, bottom1,
		top1, bottom1, top2, bottom2, top3, bottom3, top4, bottom4 // Vertical lines
	};

	Tiny2D::DrawLineList(boxLines, 24, aabb.color, aabb.thickness);
}

void Tiny2D::DrawBox(const Tiny2D::BoxDesc& desc)
{
	auto& box = s_Data->fd->box;

	if (box.instanceCount >= box.maxInstanceCount)
		InstancedPassResizeBuffer(box);
	{
		box.instanceDataPtr->position = desc.position;
		box.instanceDataPtr->rotation = desc.rotation;
		box.instanceDataPtr->scale = desc.scale;
		box.instanceDataPtr->color = desc.color;
		box.instanceDataPtr++;

		box.instanceCount++;
	}
}

void Tiny2D::DrawCircle(const Tiny2D::CircleDesc& desc)
{
	auto& circle = s_Data->fd->circle;

	if (circle.instanceCount >= circle.maxInstanceCount)
		InstancedPassResizeBuffer(circle);
	{
		circle.instanceDataPtr->position = desc.position;
		circle.instanceDataPtr->radius = desc.radius;
		circle.instanceDataPtr->rotation = desc.rotation;
		circle.instanceDataPtr->color = desc.color;
		circle.instanceDataPtr->thickness = desc.thickness;
		circle.instanceDataPtr++;

		circle.instanceCount++;
	}
}

#if defined(ENABLE_TINY2D_SPRITE)
void Tiny2D::DrawQuad(const Tiny2D::QuadDesc& desc)
{
	int textureID = desc.texture ? s_Data->descriptorTableManager.CreateDescriptor(RHI::BindingSetItemTexture_SRV(0, desc.texture)) : 0;

	auto& sprite = s_Data->fd->sprite;

	if (sprite.instanceCount >= sprite.maxInstanceCount)
		InstancedPassResizeBuffer(sprite);

	{
		sprite.instanceDataPtr->position = desc.position;
		sprite.instanceDataPtr->rotation = desc.rotation;
		sprite.instanceDataPtr->scale = desc.scale;
		sprite.instanceDataPtr->uv = { desc.minUV.x, desc.minUV.y, desc.maxUV.x, desc.maxUV.y };
		sprite.instanceDataPtr->color = desc.color;
		sprite.instanceDataPtr->textureID = textureID;
		sprite.instanceDataPtr->id = desc.id;
		sprite.instanceDataPtr++;

		sprite.instanceCount++;
	}
}
#endif

#if defined(ENABLE_TINY2D_TEXT)
void Tiny2D::DrawText(const TextDesc& desc)
{
	auto& font = s_Data->defaultFont;
	if (!font) return;

	auto& text = s_Data->fd->text;

	uint32_t requiredSize = text.instanceCount + (uint32_t)desc.text.size();
	if (requiredSize >= text.maxInstanceCount)
		InstancedPassResizeBuffer(text, requiredSize * 2);

	int textureID = s_Data->descriptorTableManager.CreateDescriptor(RHI::BindingSetItemTexture_SRV(0, font->atlasTexture));

	const auto& fontGeometry = font->fontGeometry;
	const auto& metrics = fontGeometry.getMetrics();

	const double fsScale = 1.0 / (metrics.ascenderY - metrics.descenderY);
	double x = 0.0, y = 0.0;

	for (size_t i = 0; i < desc.text.size(); i++)
	{
		const char character = desc.text[i];

		if (character == '\r')
			continue;

		if (character == '\n')
		{
			x = 0;
			y -= fsScale * metrics.lineHeight;
			continue;
		}

		auto glyph = fontGeometry.getGlyph(character);
		if (!glyph) glyph = fontGeometry.getGlyph('?');
		if (!glyph) return; // if '?' glyph is missing, exit

		if (character == '\t')
		{
			glyph = fontGeometry.getGlyph(' ');
			x += (fsScale * glyph->getAdvance() + desc.kerningOffset) * 4;
		}

		double al, ab, ar, at;
		glyph->getQuadAtlasBounds(al, ab, ar, at);
		Math::float2 texCoordMin((float)al, (float)ab);
		Math::float2 texCoordMax((float)ar, (float)at);

		double pl, pb, pr, pt;
		glyph->getQuadPlaneBounds(pl, pb, pr, pt);
		Math::float2 quadMin((float)pl, (float)pb);
		Math::float2 quadMax((float)pr, (float)pt);

		quadMin = quadMin * fsScale + Math::float2(x, y);
		quadMax = quadMax * fsScale + Math::float2(x, y);

		float texelWidth = 1.0f / font->atlasTexture->getDesc().width;
		float texelHeight = 1.0f / font->atlasTexture->getDesc().height;
		texCoordMin *= Math::float2(texelWidth, texelHeight);
		texCoordMax *= Math::float2(texelWidth, texelHeight);

		Math::float2 center = (quadMin + quadMax) * 0.5f;
		Math::float2 size = quadMax - quadMin;

		Math::float3 worldPos = desc.position + desc.rotation * Math::float3(center, 0.0f) * desc.scale;
		Math::float3 worldScale = Math::float3(size, 1.0f) * desc.scale;

		text.instanceDataPtr->position = worldPos;
		text.instanceDataPtr->rotation = desc.rotation;
		text.instanceDataPtr->scale = worldScale;
		text.instanceDataPtr->color = desc.color;
		text.instanceDataPtr->uv = { texCoordMin, texCoordMax };
		text.instanceDataPtr->textureID = textureID;
		text.instanceDataPtr++;

		text.instanceCount++;

		if (i < desc.text.size() - 1)
		{
			double advance = glyph->getAdvance();
			fontGeometry.getAdvance(advance, character, desc.text[i + 1]);
			x += fsScale * advance + desc.kerningOffset;
		}
	}
}
#endif

#endif // TINY2D_IMPLEMENTATION
