#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

#include "Embeded/dxbc/spinning_cube_vs.bin.h"
#include "Embeded/dxbc/spinning_cube_ps.bin.h"

struct Vertex
{
    float pos[3];
    float nrm[3];
    float uv[2];
};

struct Constants
{
    float mvp[16];
    float world[16];
    float lightDir[4];
};

// ------------------------------------------------------------------------------------
// math: row-major matrices, row vectors (v * M), left handed
// ------------------------------------------------------------------------------------
static void Multiply(const float* a, const float* b, float* out)
{
    for (int r = 0; r < 4; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            float sum = 0.f;
            for (int k = 0; k < 4; k++)
                sum += a[r * 4 + k] * b[k * 4 + c];
            out[r * 4 + c] = sum;
        }
    }
}

static void Identity(float* out)
{
    memset(out, 0, sizeof(float) * 16);
    out[0] = out[5] = out[10] = out[15] = 1.f;
}

static void RotationY(float a, float* out)
{
    const float s = sinf(a);
    const float c = cosf(a);
    Identity(out);
    out[0] = c;
    out[2] = -s;
    out[8] = s;
    out[10] = c;
}

static void RotationX(float a, float* out)
{
    const float s = sinf(a);
    const float c = cosf(a);
    Identity(out);
    out[5] = c;
    out[6] = s;
    out[9] = -s;
    out[10] = c;
}

static void Translation(float x, float y, float z, float* out)
{
    Identity(out);
    out[12] = x;
    out[13] = y;
    out[14] = z;
}

static void Perspective(float fovY, float aspect, float zn, float zf, float* out)
{
    const float ys = 1.f / tanf(fovY * 0.5f);
    const float xs = ys / aspect;
    memset(out, 0, sizeof(float) * 16);
    out[0] = xs;
    out[5] = ys;
    out[10] = zf / (zf - zn);
    out[11] = 1.f;
    out[14] = -zn * zf / (zf - zn);
}


// ------------------------------------------------------------------------------------
// geometry and texture data
// ------------------------------------------------------------------------------------
static const int c_VertexCount = 24;
static const int c_IndexCount = 36;
static const int c_TexSize = 256;

static void BuildCube(Vertex* vertices, uint32* indices)
{
    // normal, u axis, v axis
    const float faces[6][9] = {
        {  1, 0, 0,   0, 0,-1,   0, 1, 0 },
        { -1, 0, 0,   0, 0, 1,   0, 1, 0 },
        {  0, 1, 0,   1, 0, 0,   0, 0,-1 },
        {  0,-1, 0,   1, 0, 0,   0, 0, 1 },
        {  0, 0, 1,   1, 0, 0,   0, 1, 0 },
        {  0, 0,-1,  -1, 0, 0,   0, 1, 0 },
    };
    const float cornerU[4] = { -1.f, 1.f, 1.f, -1.f };
    const float cornerV[4] = { -1.f, -1.f, 1.f, 1.f };

    for (int f = 0; f < 6; f++)
    {
        const float* n = &faces[f][0];
        const float* u = &faces[f][3];
        const float* v = &faces[f][6];
        const uint32 base = (uint32)(f * 4);

        for (int c = 0; c < 4; c++)
        {
            Vertex vert;
            for (int k = 0; k < 3; k++)
            {
                vert.pos[k] = n[k] + u[k] * cornerU[c] + v[k] * cornerV[c];
                vert.nrm[k] = n[k];
            }
            vert.uv[0] = (cornerU[c] + 1.f) * 0.5f;
            vert.uv[1] = (1.f - cornerV[c]) * 0.5f;
            vertices[base + c] = vert;
        }

        const uint32 quad[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++)
            indices[f * 6 + i] = base + quad[i];
    }
}

static void FillChecker(uint32* pixels, int size, int cells)
{
    const uint32 colorA = 0xFF2E8CF0; // orange (ABGR)
    const uint32 colorB = 0xFF3A2A24; // dark blue-grey
    const uint32 line = 0xFFE8E8E8;
    const int cell = size / cells;

    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            const bool odd = ((x / cell) + (y / cell)) & 1;
            const bool edge = (x % cell) < 2 || (y % cell) < 2;
            pixels[(size_t)y * size + x] = edge ? line : (odd ? colorA : colorB);
        }
    }
}

struct CubeLayer : Core::Layer
{
    nvrhi::DeviceHandle device;
    nvrhi::CommandListHandle cl;
    nvrhi::BufferHandle vb;
    nvrhi::BufferHandle ib;
    nvrhi::BufferHandle cb;
    nvrhi::TextureHandle checker;
    nvrhi::SamplerHandle sampler;
    nvrhi::ShaderHandle shaders[2];
    nvrhi::InputLayoutHandle inputLayout;
    nvrhi::BindingLayoutHandle bindingLayout;
    nvrhi::BindingSetHandle bindingSet;
    nvrhi::GraphicsPipelineHandle pso;

    // Drawn off screen and copied to the back buffer, so no reference
    // to the swap chain is held while it resizes
    nvrhi::TextureHandle color;
    nvrhi::TextureHandle depth;
    nvrhi::FramebufferHandle fb;

    double titleTime = 0.0;
    int frames = 0;

    void OnAttach() override
    {
        device = Core::RHI::GetDevice();

        // ---- mesh ----
        Vertex vertices[c_VertexCount];
        uint32 indices[c_IndexCount];
        BuildCube(vertices, indices);

        nvrhi::BufferDesc vbd;
        vbd.byteSize = sizeof(vertices);
        vbd.isVertexBuffer = true;
        vbd.initialState = nvrhi::ResourceStates::VertexBuffer;
        vbd.keepInitialState = true;
        vbd.debugName = "cube vertices";
        vb = nvrhi::createBuffer(device, vbd);

        nvrhi::BufferDesc ibd;
        ibd.byteSize = sizeof(indices);
        ibd.isIndexBuffer = true;
        ibd.initialState = nvrhi::ResourceStates::IndexBuffer;
        ibd.keepInitialState = true;
        ibd.debugName = "cube indices";
        ib = nvrhi::createBuffer(device, ibd);

        // ---- constant buffer, updated every frame ----
        nvrhi::BufferDesc cbd;
        cbd.byteSize = sizeof(Constants);
        cbd.isConstantBuffer = true;
        cbd.isVolatile = true;
        cbd.maxVersions = 16;
        cbd.debugName = "constants";
        cb = nvrhi::createBuffer(device, cbd);

        // ---- procedural texture and sampler ----
        const int texSize = c_TexSize;
        static uint32 pixels[c_TexSize * c_TexSize];
        FillChecker(pixels, texSize, 8);

        nvrhi::TextureDesc ctd;
        ctd.width = texSize;
        ctd.height = texSize;
        ctd.format = nvrhi::Format::RGBA8_UNORM;
        ctd.initialState = nvrhi::ResourceStates::ShaderResource;
        ctd.keepInitialState = true;
        ctd.debugName = "checker";
        checker = nvrhi::createTexture(device, ctd);

        nvrhi::SamplerDesc smd;
        smd.minFilter = smd.magFilter = smd.mipFilter = true;
        smd.addressU = smd.addressV = smd.addressW = nvrhi::SamplerAddressMode::Wrap;
        sampler = nvrhi::createSampler(device, smd);

        // ---- upload everything once ----
        cl = nvrhi::createCommandList(device);
        nvrhi::open(cl);
        nvrhi::writeBuffer(cl, vb.Get(), vertices, vbd.byteSize);
        nvrhi::writeBuffer(cl, ib.Get(), indices, ibd.byteSize);
        nvrhi::writeTexture(cl, checker.Get(), 0, 0, pixels, texSize * sizeof(uint32));
        nvrhi::close(cl);
        nvrhi::executeCommandList(device, cl.Get());

        // ---- shaders ----
        {
            nvrhi::ShaderDesc vsd;
            vsd.shaderType = nvrhi::ShaderType::Vertex;
            vsd.debugName = "vs";
            shaders[0] = nvrhi::createShader(device, vsd, g_spinning_cube_vs_dxbc, sizeof(g_spinning_cube_vs_dxbc));

            nvrhi::ShaderDesc psd;
            psd.shaderType = nvrhi::ShaderType::Pixel;
            psd.debugName = "ps";
            shaders[1] = nvrhi::createShader(device, psd, g_spinning_cube_ps_dxbc, sizeof(g_spinning_cube_ps_dxbc));
        }

        // ---- input layout: position, normal, uv ----
        const char* semantics[3] = { "POSITION", "NORMAL", "TEXCOORD" };
        const nvrhi::Format formats[3] = { nvrhi::Format::RGB32_FLOAT, nvrhi::Format::RGB32_FLOAT, nvrhi::Format::RG32_FLOAT };
        const uint32 offsets[3] = { 0, 12, 24 };
        nvrhi::VertexAttributeDesc attribs[3];
        for (int i = 0; i < 3; i++)
        {
            attribs[i].name = semantics[i];
            attribs[i].format = formats[i];
            attribs[i].offset = offsets[i];
            attribs[i].elementStride = sizeof(Vertex);
        }
        inputLayout = nvrhi::createInputLayout(device, attribs, 3, shaders[0].Get());

        // ---- bindings: constant buffer b0, texture t0, sampler s0 ----
        nvrhi::BindingLayoutItem bldItems[] = {
            nvrhi::BindingLayoutItem::VolatileConstantBuffer(0),
            nvrhi::BindingLayoutItem::Texture_SRV(0),
            nvrhi::BindingLayoutItem::Sampler(0),
        };
        nvrhi::BindingLayoutDesc bld = {
            .visibility = nvrhi::ShaderType::All,
            .bindings = bldItems
        };
        bindingLayout = nvrhi::createBindingLayout(device, bld);

        nvrhi::BindingSetItem bsdItems[] = {
            nvrhi::BindingSetItem::ConstantBuffer(0, cb.Get()),
            nvrhi::BindingSetItem::Texture_SRV(0, checker.Get()),
            nvrhi::BindingSetItem::Sampler(0, sampler.Get()),
        };
        nvrhi::BindingSetDesc bsd = {
            .bindings = bsdItems
        };
        bindingSet = nvrhi::createBindingSet(device, bsd, bindingLayout.Get());

        // ---- pipeline ----
    }

    void CreateTargets(uint32 width, uint32 height, nvrhi::Format format)
    {
        nvrhi::TextureDesc td;
        td.width = width;
        td.height = height;
        td.format = format;
        td.isRenderTarget = true;
        td.initialState = nvrhi::ResourceStates::RenderTarget;
        td.keepInitialState = true;
        td.debugName = "color";
        color = nvrhi::createTexture(device, td);

        td.format = nvrhi::Format::D24S8;
        td.isShaderResource = false;
        td.initialState = nvrhi::ResourceStates::DepthWrite;
        td.debugName = "depth";
        depth = nvrhi::createTexture(device, td);

        nvrhi::FramebufferDesc fd = {
            .colorAttachments = { { .texture = color.Get() } },
            .depthAttachment = { .texture = depth.Get() }
        };
        fb = nvrhi::createFramebuffer(device, fd);
    }

    // F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
            Core::Application::Shutdown();

        if (Core::Input::IsKeyPressed(Core::Key_F11))
            Core::ToggleWindowFullScreen(window);

        // fps / ms in the title, twice a second
        frames++;
        const double time = Core::Application::GetTime();
        const double elapsed = time - titleTime;
        if (elapsed >= 0.5)
        {
            const int fps = (int)(frames / elapsed + 0.5);
            const int us = (int)(elapsed * 1000000.0 / frames);
            ArenaScope scratch(ScratchBegin());
            StringView title = PushFormat(scratch, "engine cube - %d fps, %d.%02d ms", fps, us / 1000, us % 1000 / 10);
            Core::SetWindowTitle(window, title);
            frames = 0;
            titleTime = time;
        }

        nvrhi::Framebuffer* target = window.framebuffer;
        if (!target)
            return;

        const nvrhi::FramebufferInfoEx& backBufferInfo = nvrhi::getFramebufferInfo(target);
        const uint32 width = backBufferInfo.width;
        const uint32 height = backBufferInfo.height;
        const nvrhi::FramebufferDesc& backBufferDesc = nvrhi::getDesc(target);
        nvrhi::Texture* backBuffer = backBufferDesc.colorAttachments[0].texture;

        if (!fb || nvrhi::getFramebufferInfo(fb).width != width || nvrhi::getFramebufferInfo(fb).height != height)
        {
            const nvrhi::TextureDesc& textureDesc = nvrhi::getDesc(backBuffer);
            CreateTargets(width, height, textureDesc.format);
        }

        if (!pso)
        {
            nvrhi::GraphicsPipelineDesc pd;
            pd.inputLayout = inputLayout;
            pd.VS = shaders[0];
            pd.PS = shaders[1];
            pd.bindingLayouts = { bindingLayout };
            pd.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
            pd.renderState.depthStencilState.depthTestEnable = true;
            pd.renderState.depthStencilState.depthWriteEnable = true;
            pd.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
            const nvrhi::FramebufferInfoEx fbInfo = nvrhi::getFramebufferInfo(fb);
            pso = nvrhi::createGraphicsPipeline(device, pd, fbInfo);
        }

        nvrhi::GraphicsState gs = {
            .pipeline = pso.Get(),
            .framebuffer = fb.Get(),
            .bindings = { bindingSet.Get() },
            .vertexBuffers = { { .buffer = vb.Get(), .slot = 0, .offset = 0 } },
            .indexBuffer = { .buffer = ib.Get(), .format = nvrhi::Format::R32_UINT, .offset = 0 }
        };
        gs.viewport.addViewportAndScissorRect(nvrhi::Viewport((float)width, (float)height));

        nvrhi::DrawArguments da;
        da.vertexCount = c_IndexCount;

        const float t = (float)time;
        float proj[16];
        float rotY[16];
        float rotX[16];
        float translation[16];
        float tmp[16];
        Constants constants;
        Perspective(1.0f, (float)width / (float)height, 0.1f, 100.f, proj);
        RotationY(t, rotY);
        RotationX(t * 0.6f, rotX);
        Translation(0.f, 0.f, 5.f, translation);
        Multiply(rotY, rotX, tmp);
        Multiply(tmp, translation, constants.world);
        Multiply(constants.world, proj, constants.mvp);
        constants.lightDir[0] = 0.3f;
        constants.lightDir[1] = -0.6f;
        constants.lightDir[2] = 0.7f;
        constants.lightDir[3] = 0.f;

        const nvrhi::Color clearColor(0.08f, 0.08f, 0.12f, 1.f);

        nvrhi::open(cl);
        nvrhi::writeBuffer(cl, cb.Get(), &constants, sizeof(constants));
        nvrhi::clearTextureFloat(cl, color.Get(), nvrhi::AllSubresources, clearColor);
        nvrhi::clearDepthStencilTexture(cl, depth.Get(), nvrhi::AllSubresources, true, 1.f, false, 0);
        nvrhi::setGraphicsState(cl, gs);
        nvrhi::drawIndexed(cl, da);
        nvrhi::copyTexture(cl, backBuffer, nvrhi::TextureSlice(), color.Get(), nvrhi::TextureSlice());
        nvrhi::close(cl);
        nvrhi::executeCommandList(device, cl.Get());
    }
};

Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    Core::ApplicationDesc desc;
    desc.windowDesc.title = "engine cube";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    CubeLayer* layer = new CubeLayer();
    Core::Application::PushLayer(layer);
    return app;
}
