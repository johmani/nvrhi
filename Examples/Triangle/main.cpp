#define ENABLE_WINDOW_EVENTS
#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

#define TINY2D_IMPLEMENTATION
#include "Tiny2D/Tiny2D.h"

#define CAMERA_IMPLEMENTATION
#include "Camera.h"

#include "Embeded/dxbc/triangle_vs.bin.h"
#include "Embeded/dxbc/triangle_ps.bin.h"
#include "Embeded/dxbc/spinning_cube_vs.bin.h"
#include "Embeded/dxbc/spinning_cube_ps.bin.h"

// ------------------------------------------------------------------------------------
// Triangle
// ------------------------------------------------------------------------------------
struct TriangleState
{
    RHI::ShaderHandle vertexShader;
    RHI::ShaderHandle pixelShader;
    RHI::GraphicsPipelineHandle pipeline;
};

static void InitTriangle(TriangleState& tri, RHI::Device* device)
{
    RHI::ShaderDesc vertexDesc;
    vertexDesc.shaderType = RHI::ShaderType_Vertex;
    vertexDesc.debugName = "vs";
    tri.vertexShader = RHI::CreateShader(device, vertexDesc, g_triangle_vs_dxbc, sizeof(g_triangle_vs_dxbc));

    RHI::ShaderDesc pixelDesc;
    pixelDesc.shaderType = RHI::ShaderType_Pixel;
    pixelDesc.debugName = "ps";
    tri.pixelShader = RHI::CreateShader(device, pixelDesc, g_triangle_ps_dxbc, sizeof(g_triangle_ps_dxbc));
}

static void DrawTriangle(TriangleState& tri, RHI::Device* device, RHI::CommandList* commandList, RHI::Framebuffer* target, const RHI::Color& clearColor)
{
    const RHI::FramebufferInfoEx& framebufferInfo = RHI::GetFramebufferInfo(target);
    if (!tri.pipeline)
    {
        RHI::GraphicsPipelineDesc pipelineDesc = {
            .VS = tri.vertexShader,
            .PS = tri.pixelShader,
            .renderState = {
                .depthStencilState = {
                    .depthTestEnable = false,
                    .depthWriteEnable = false
                },
                .rasterState = {
                    .cullMode = RHI::RasterCullMode_None
                },
            }
        };
        tri.pipeline = RHI::CreateGraphicsPipeline(device, pipelineDesc, framebufferInfo);
    }

    RHI::GraphicsState state = {
        .pipeline = tri.pipeline,
        .framebuffer = target,
        .viewport = {
            .viewports = { RHI::Viewport((float)framebufferInfo.width, (float)framebufferInfo.height) },
            .scissorRects = { RHI::Rect(framebufferInfo.width, framebufferInfo.height) }
        }
    };

    RHI::DrawArguments drawArguments = {
        .vertexCount = 3,
    };

    RHI::Open(commandList);
    RHI::Utils::ClearColorAttachment(commandList, target, 0, clearColor);
    RHI::SetGraphicsState(commandList, state);
    RHI::Draw(commandList, drawArguments);
    RHI::Close(commandList);
    RHI::ExecuteCommandList(device, commandList);
}

// ------------------------------------------------------------------------------------
// Spinning cube
// ------------------------------------------------------------------------------------
static const int c_CubeVertexCount = 24;
static const int c_CubeIndexCount = 36;
static const int c_CubeTexSize = 256;

struct CubeVertex
{
    float pos[3];
    float nrm[3];
    float uv[2];
};

struct CubeConstants
{
    Math::float4x4 mvp;
    Math::float4x4 world;
    Math::float4 lightDir;
};

struct CubeState
{
    RHI::BufferHandle vb;
    RHI::BufferHandle ib;
    RHI::BufferHandle cb;
    RHI::TextureHandle checker;
    RHI::SamplerHandle sampler;
    RHI::ShaderHandle vertexShader;
    RHI::ShaderHandle pixelShader;
    RHI::InputLayoutHandle inputLayout;
    RHI::BindingLayoutHandle bindingLayout;
    RHI::BindingSetHandle bindingSet;
    RHI::GraphicsPipelineHandle pipeline;
    RHI::TextureHandle color;
    RHI::TextureHandle depth;
    RHI::FramebufferHandle fb;
};

static void BuildCube(CubeVertex* vertices, uint32* indices)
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
            CubeVertex vert;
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

static void CreateCubeTargets(CubeState& cube, RHI::Device* device, uint32 width, uint32 height, RHI::Format format)
{
    RHI::TextureDesc td;
    td.width = width;
    td.height = height;
    td.format = format;
    td.isRenderTarget = true;
    td.initialState = RHI::ResourceStates_RenderTarget;
    td.keepInitialState = true;
    td.debugName = "cube color";
    cube.color = RHI::CreateTexture(device, td);

    td.format = RHI::Format_D24S8;
    td.isShaderResource = false;
    td.initialState = RHI::ResourceStates_DepthWrite;
    td.debugName = "cube depth";
    cube.depth = RHI::CreateTexture(device, td);

    RHI::FramebufferDesc fd = {
        .colorAttachments = { { .texture = cube.color.Get() } },
        .depthAttachment = { .texture = cube.depth.Get() }
    };
    cube.fb = RHI::CreateFramebuffer(device, fd);
}

static void InitCube(CubeState& cube, RHI::Device* device, RHI::CommandList* commandList)
{
    CubeVertex vertices[c_CubeVertexCount];
    uint32 indices[c_CubeIndexCount];
    BuildCube(vertices, indices);

    RHI::BufferDesc vbd;
    vbd.byteSize = sizeof(vertices);
    vbd.isVertexBuffer = true;
    vbd.initialState = RHI::ResourceStates_VertexBuffer;
    vbd.keepInitialState = true;
    vbd.debugName = "cube vertices";
    cube.vb = RHI::CreateBuffer(device, vbd);

    RHI::BufferDesc ibd;
    ibd.byteSize = sizeof(indices);
    ibd.isIndexBuffer = true;
    ibd.initialState = RHI::ResourceStates_IndexBuffer;
    ibd.keepInitialState = true;
    ibd.debugName = "cube indices";
    cube.ib = RHI::CreateBuffer(device, ibd);

    RHI::BufferDesc cbd;
    cbd.byteSize = sizeof(CubeConstants);
    cbd.isConstantBuffer = true;
    cbd.isVolatile = true;
    cbd.maxVersions = 16;
    cbd.debugName = "cube constants";
    cube.cb = RHI::CreateBuffer(device, cbd);

    static uint32 pixels[c_CubeTexSize * c_CubeTexSize];
    FillChecker(pixels, c_CubeTexSize, 8);

    RHI::TextureDesc ctd;
    ctd.width = c_CubeTexSize;
    ctd.height = c_CubeTexSize;
    ctd.format = RHI::Format_RGBA8_UNORM;
    ctd.initialState = RHI::ResourceStates_ShaderResource;
    ctd.keepInitialState = true;
    ctd.debugName = "checker";
    cube.checker = RHI::CreateTexture(device, ctd);

    RHI::SamplerDesc smd;
    smd.minFilter = smd.magFilter = smd.mipFilter = true;
    smd.addressU = smd.addressV = smd.addressW = RHI::SamplerAddressMode_Wrap;
    cube.sampler = RHI::CreateSampler(device, smd);

    RHI::Open(commandList);
    RHI::WriteBuffer(commandList, cube.vb.Get(), vertices, vbd.byteSize);
    RHI::WriteBuffer(commandList, cube.ib.Get(), indices, ibd.byteSize);
    RHI::WriteTexture(commandList, cube.checker.Get(), 0, 0, pixels, c_CubeTexSize * sizeof(uint32));
    RHI::Close(commandList);
    RHI::ExecuteCommandList(device, commandList);

    RHI::ShaderDesc vsd;
    vsd.shaderType = RHI::ShaderType_Vertex;
    vsd.debugName = "cube vs";
    cube.vertexShader = RHI::CreateShader(device, vsd, g_spinning_cube_vs_dxbc, sizeof(g_spinning_cube_vs_dxbc));

    RHI::ShaderDesc psd;
    psd.shaderType = RHI::ShaderType_Pixel;
    psd.debugName = "cube ps";
    cube.pixelShader = RHI::CreateShader(device, psd, g_spinning_cube_ps_dxbc, sizeof(g_spinning_cube_ps_dxbc));

    const char* semantics[3] = { "POSITION", "NORMAL", "TEXCOORD" };
    const RHI::Format formats[3] = { RHI::Format_RGB32_FLOAT, RHI::Format_RGB32_FLOAT, RHI::Format_RG32_FLOAT };
    const uint32 offsets[3] = { 0, 12, 24 };
    RHI::VertexAttributeDesc attribs[3];
    for (int i = 0; i < 3; i++)
    {
        attribs[i].name = semantics[i];
        attribs[i].format = formats[i];
        attribs[i].offset = offsets[i];
        attribs[i].elementStride = sizeof(CubeVertex);
    }
    cube.inputLayout = RHI::CreateInputLayout(device, attribs, 3, cube.vertexShader.Get());

    RHI::BindingLayoutItem bldItems[] = {
        RHI::BindingLayoutItemVolatileConstantBuffer(0),
        RHI::BindingLayoutItemTexture_SRV(0),
        RHI::BindingLayoutItemSampler(0),
    };
    RHI::BindingLayoutDesc bld = {
        .visibility = RHI::ShaderType_All,
        .bindings = bldItems
    };
    cube.bindingLayout = RHI::CreateBindingLayout(device, bld);

    RHI::BindingSetItem bsdItems[] = {
        RHI::BindingSetItemConstantBuffer(0, cube.cb.Get()),
        RHI::BindingSetItemTexture_SRV(0, cube.checker.Get()),
        RHI::BindingSetItemSampler(0, cube.sampler.Get()),
    };
    RHI::BindingSetDesc bsd = {
        .bindings = bsdItems
    };
    cube.bindingSet = RHI::CreateBindingSet(device, bsd, cube.bindingLayout.Get());
}

static void DrawCube(CubeState& cube, RHI::Device* device, RHI::CommandList* commandList, RHI::Framebuffer* target, const RHI::Color& clearColor, float t)
{
    const RHI::FramebufferInfoEx& backBufferInfo = RHI::GetFramebufferInfo(target);
    const uint32 width = backBufferInfo.width;
    const uint32 height = backBufferInfo.height;
    const RHI::FramebufferDesc& backBufferDesc = RHI::GetDesc(target);
    RHI::Texture* backBuffer = backBufferDesc.colorAttachments[0].texture;

    if (!cube.fb || RHI::GetFramebufferInfo(cube.fb).width != width || RHI::GetFramebufferInfo(cube.fb).height != height)
    {
        const RHI::TextureDesc& textureDesc = RHI::GetDesc(backBuffer);
        CreateCubeTargets(cube, device, width, height, textureDesc.format);
    }

    if (!cube.pipeline)
    {
        RHI::GraphicsPipelineDesc pd;
        pd.inputLayout = cube.inputLayout;
        pd.VS = cube.vertexShader;
        pd.PS = cube.pixelShader;
        pd.bindingLayouts = { cube.bindingLayout };
        pd.renderState.rasterState.cullMode = RHI::RasterCullMode_None;
        pd.renderState.depthStencilState.depthTestEnable = true;
        pd.renderState.depthStencilState.depthWriteEnable = true;
        pd.renderState.depthStencilState.depthFunc = RHI::ComparisonFunc_Less;
        const RHI::FramebufferInfoEx fbInfo = RHI::GetFramebufferInfo(cube.fb);
        cube.pipeline = RHI::CreateGraphicsPipeline(device, pd, fbInfo);
    }

    RHI::GraphicsState gs = {
        .pipeline = cube.pipeline.Get(),
        .framebuffer = cube.fb.Get(),
        .bindings = { cube.bindingSet.Get() },
        .vertexBuffers = { { .buffer = cube.vb.Get(), .slot = 0, .offset = 0 } },
        .indexBuffer = { .buffer = cube.ib.Get(), .format = RHI::Format_R32_UINT, .offset = 0 }
    };
    RHI::AddViewportAndScissorRect(gs.viewport, RHI::Viewport((float)width, (float)height));

    RHI::DrawArguments da;
    da.vertexCount = c_CubeIndexCount;

    CubeConstants constants;
    Math::float4x4 world;
    world = Math::translate(world, { 0.f, 0.f, -5.f });
    world = Math::rotate(world, t * 0.6f, { 1.f, 0.f, 0.f });
    world = Math::rotate(world, t, { 0.f, 1.f, 0.f });
    const Math::float4x4 proj = Math::perspective(1.0f, (float)width / (float)height, 0.1f, 100.f);
    constants.world = world;
    constants.mvp = proj * world;
    constants.lightDir = { 0.3f, -0.6f, -0.7f, 0.f };

    RHI::Open(commandList);
    RHI::WriteBuffer(commandList, cube.cb.Get(), &constants, sizeof(constants));
    RHI::Utils::ClearColorAttachment(commandList, cube.fb.Get(), 0, clearColor);
    RHI::ClearDepthStencilTexture(commandList, cube.depth.Get(), RHI::AllSubresources, true, 1.f, false, 0);
    RHI::SetGraphicsState(commandList, gs);
    RHI::DrawIndexed(commandList, da);
    RHI::CopyTexture(commandList, backBuffer, RHI::TextureSlice(), cube.color.Get(), RHI::TextureSlice());
    RHI::Close(commandList);
    RHI::ExecuteCommandList(device, commandList);
}

// ------------------------------------------------------------------------------------
// Tiny2D
// ------------------------------------------------------------------------------------
struct Tiny2DState
{
    Tiny2D::ViewHandle view = nullptr;
    OrbitCamera orbitCamera;
    FlyCamera flyCamera;
    bool useFlyCamera = true;
};

static void InitTiny2D(Tiny2DState& state, RHI::Device* device, uint32 width, uint32 height)
{
    Tiny2D::Init(device);

    const float aspect = height > 0 ? (float)width / (float)height : 16.0f / 9.0f;
    state.orbitCamera = OrbitCamera(45.0f, aspect, 0.1f, 100.0f);
    state.orbitCamera.transform.rotation = Math::normalize(
        Math::angleAxis(0.785f, Math::float3(0.0f, 1.0f, 0.0f)) *
        Math::angleAxis(-0.45f, Math::float3(1.0f, 0.0f, 0.0f)));
    CameraFocus(state.orbitCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);

    state.flyCamera = FlyCamera(45.0f, aspect, 0.1f, 100.0f, 10.0f);
    state.flyCamera.transform = state.orbitCamera.transform;
    CameraUpdateView(state.flyCamera);
}

static void DestroyTiny2D(Tiny2DState& state)
{
    Tiny2D::DestroyView(state.view);
    state.view = nullptr;
    Tiny2D::Shutdown();
}

static void DrawTiny2DScene(float time)
{
    const Math::float3 axisY = { 0.0f, 1.0f, 0.0f };
    const Math::float3 axisX = { 1.0f, 0.0f, 0.0f };
    const Math::float4 gridColor = { 0.3f, 0.3f, 0.35f, 1.0f };

    for (int i = -5; i <= 5; i++)
    {
        const float offset = (float)i;
        Tiny2D::DrawLine({ .from = { offset, 0.0f, -5.0f }, .to = { offset, 0.0f, 5.0f }, .fromColor = gridColor, .toColor = gridColor });
        Tiny2D::DrawLine({ .from = { -5.0f, 0.0f, offset }, .to = { 5.0f, 0.0f, offset }, .fromColor = gridColor, .toColor = gridColor });
    }

    // world axes: x red, y green, z blue
    const Math::float4 red = { 1.0f, 0.2f, 0.2f, 1.0f };
    const Math::float4 green = { 0.2f, 1.0f, 0.2f, 1.0f };
    const Math::float4 blue = { 0.3f, 0.5f, 1.0f, 1.0f };
    Tiny2D::DrawLine({ .to = { 2.0f, 0.0f, 0.0f }, .fromColor = red, .toColor = red, .thickness = 3.0f });
    Tiny2D::DrawLine({ .to = { 0.0f, 2.0f, 0.0f }, .fromColor = green, .toColor = green, .thickness = 3.0f });
    Tiny2D::DrawLine({ .to = { 0.0f, 0.0f, 2.0f }, .fromColor = blue, .toColor = blue, .thickness = 3.0f });

    const Math::quat spin = Math::angleAxis(time, axisY);
    const Math::quat flat = Math::angleAxis(Math::c_Pi * 0.5f, axisX);

    Tiny2D::DrawBox({ .position = { -3.0f, 0.5f, -2.0f }, .rotation = spin, .color = { 0.9f, 0.55f, 0.2f, 1.0f } });
    Tiny2D::DrawWireBox({ .position = { -3.0f, 0.5f, -2.0f }, .rotation = spin, .scale = { 1.3f, 1.3f, 1.3f } });
    Tiny2D::DrawCircle({ .position = { 3.0f, 0.01f, -2.0f }, .rotation = flat, .radius = 1.0f, .color = green, .thickness = 0.1f });
    Tiny2D::DrawWireSphere({ .position = { 0.0f, 1.0f, -3.0f }, .rotation = spin, .radius = 0.8f, .color = red });
    Tiny2D::DrawWireCylinder({ .position = { -3.0f, 1.0f, 2.0f }, .rotation = spin, .color = blue });
    Tiny2D::DrawWireCapsule({ .position = { 0.0f, 1.1f, 3.0f }, .rotation = spin, .color = green });
    Tiny2D::DrawAABB({ .min = { 2.5f, 0.0f, 1.5f }, .max = { 3.5f, 1.5f, 2.5f }, .color = red });

    const Math::float3 vertices[4] = { { 0.0f, 0.8f, 0.0f }, { -0.7f, -0.4f, 0.4f }, { 0.7f, -0.4f, 0.4f }, { 0.0f, -0.4f, -0.8f } };
    const uint32 indices[12] = { 0, 1, 2, 0, 2, 3, 0, 3, 1, 1, 3, 2 };
    const Math::float3 position = { 0.0f, 2.2f, 0.0f };
    const Math::float3 scale = { 1.0f, 1.0f, 1.0f };
    const Math::float4x4 transform = Math::transformMatrix(position, spin, scale);
    Tiny2D::DrawMeshWireframe(transform, vertices, 4, indices, 12);
}

static void DrawTiny2D(Tiny2DState& state, RHI::Device* device, RHI::CommandList* commandList, Core::Window& window, Core::Timestep ts, float time)
{
    RHI::Framebuffer* target = window.framebuffer;
    if (!target)
        return;

    if (Core::IsWindowFocused(window))
    {
        if (Core::Input::IsKeyPressed(Core::Key_Tab))
        {
            if (state.useFlyCamera)
            {
                state.orbitCamera.transform = state.flyCamera.transform;
                CameraUpdateView(state.orbitCamera);
            }
            else
            {
                state.flyCamera.transform = state.orbitCamera.transform;
                CameraUpdateView(state.flyCamera);
            }
            state.useFlyCamera = !state.useFlyCamera;
            Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
            state.orbitCamera.dragging = false;
            state.flyCamera.dragging = false;
        }

        if (Core::Input::IsKeyPressed(Core::Key_F))
        {
            if (state.useFlyCamera)
                CameraFocus(state.flyCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);
            else
                CameraFocus(state.orbitCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);
        }
    }

    const RHI::FramebufferDesc& targetDesc = RHI::GetDesc(target);
    RHI::Texture* backBuffer = targetDesc.colorAttachments[0].texture;
    const RHI::TextureDesc& backBufferDesc = RHI::GetDesc(backBuffer);

    if (state.useFlyCamera)
    {
        CameraSetViewportSize(state.flyCamera, backBufferDesc.width, backBufferDesc.height);
        CameraUpdate(state.flyCamera, window, ts);
    }
    else
    {
        CameraSetViewportSize(state.orbitCamera, backBufferDesc.width, backBufferDesc.height);
        CameraUpdate(state.orbitCamera, window, ts);
    }

    Tiny2D::ViewDesc viewDesc;
    viewDesc.viewProj = state.useFlyCamera ? state.flyCamera.view.viewProjection : state.orbitCamera.view.viewProjection;
    viewDesc.viewSize = { (int)backBufferDesc.width, (int)backBufferDesc.height };
    viewDesc.renderTargetColorFormat = backBufferDesc.format;

    RHI::Open(commandList);
    Tiny2D::BeginScene(state.view, commandList, viewDesc);
    DrawTiny2DScene(time);
    Tiny2D::EndScene();
    RHI::Texture* color = Tiny2D::GetColorTarget(state.view);
    RHI::CopyTexture(commandList, backBuffer, RHI::TextureSlice(), color, RHI::TextureSlice());
    RHI::Close(commandList);
    RHI::ExecuteCommandList(device, commandList);
}

// ------------------------------------------------------------------------------------
// Layer
// ------------------------------------------------------------------------------------
struct TriangleLayer : Core::Layer
{
    RHI::DeviceHandle device;
    RHI::CommandListHandle commandList;
    TriangleState triangle;
    CubeState cube;
    Tiny2DState tiny2D;
    float titleTime = 0.0f;
    Core::Window cubeWindow;   // second window, F1
    Core::Window tiny2DWindow; // third window, F2

    static void OnTiny2DEvent(const Core::Event& event, void* userData)
    {
        if (event.type == Core::EventType_MouseScrolled)
        {
            Tiny2DState* state = (Tiny2DState*)userData;
            if (state->useFlyCamera)
                CameraAddScroll(state->flyCamera, event.mouseScrolled.y);
            else
                CameraAddScroll(state->orbitCamera, event.mouseScrolled.y);
        }
    }

    void OpenCubeWindow()
    {
        Core::WindowDesc desc;
        desc.title = "Cube";
        desc.width = 640;
        desc.height = 360;
        desc.swapChainDesc.vsync = false; // the main window already waits for vsync

        Core::InitWindow(cubeWindow, desc);
    }

    void OpenTiny2DWindow()
    {
        Core::WindowDesc desc;
        desc.title = "Tiny2D";
        desc.width = 800;
        desc.height = 450;
        desc.swapChainDesc.vsync = false;

        Core::InitWindow(tiny2DWindow, desc);
        tiny2DWindow.eventCallback = OnTiny2DEvent;
        tiny2DWindow.eventUserData = &tiny2D;
    }

    void OnAttach() override
    {
        device = Core::GPU::GetDevice();
        commandList = RHI::CreateCommandList(device);

        InitTriangle(triangle, device);
        InitCube(cube, device, commandList);
        InitTiny2D(tiny2D, device, 800, 450);
    }

    void OnDetach() override
    {
        Core::DestroyWindow(cubeWindow);
        Core::DestroyWindow(tiny2DWindow);
        DestroyTiny2D(tiny2D);
    }

    // F1 opens / closes Cube, F2 opens / closes Tiny2D, F3 locks cursor, F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        bool cubeFocused = cubeWindow.handle && Core::IsWindowFocused(cubeWindow);
        bool tiny2DFocused = tiny2DWindow.handle && Core::IsWindowFocused(tiny2DWindow);

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
        {
            if (cubeFocused)
            {
                Core::DestroyWindow(cubeWindow);
                cubeFocused = false;
            }
            else if (tiny2DFocused)
            {
                Core::DestroyWindow(tiny2DWindow);
                tiny2DFocused = false;
            }
            else
            {
                Core::Application::Shutdown();
            }
        }

        if (Core::Input::IsKeyPressed(Core::Key_F1))
        {
            if (cubeWindow.handle)
                Core::DestroyWindow(cubeWindow);
            else
                OpenCubeWindow();
        }

        if (Core::Input::IsKeyPressed(Core::Key_F2))
        {
            if (tiny2DWindow.handle)
                Core::DestroyWindow(tiny2DWindow);
            else
                OpenTiny2DWindow();
        }

        if (cubeWindow.closeRequested && cubeWindow.handle)
            Core::DestroyWindow(cubeWindow);

        if (tiny2DWindow.closeRequested && tiny2DWindow.handle)
            Core::DestroyWindow(tiny2DWindow);

        cubeFocused = cubeWindow.handle && Core::IsWindowFocused(cubeWindow);
        tiny2DFocused = tiny2DWindow.handle && Core::IsWindowFocused(tiny2DWindow);

        if (Core::Input::IsKeyPressed(Core::Key_F3))
        {
            bool locked = Core::Input::GetCursorMode() == Core::Cursor::Mode_Disabled;
            Core::Input::SetCursorMode(locked ? Core::Cursor::Mode_Normal : Core::Cursor::Mode_Disabled);
        }

        if (Core::Input::IsKeyPressed(Core::Key_F11))
            Core::ToggleWindowFullScreen(cubeFocused ? cubeWindow : (tiny2DFocused ? tiny2DWindow : window));

        double time = Core::Application::GetTime();
        if (time - titleTime >= 0.1)
        {
            titleTime = (float)time;
            const Core::Stats& stats = Core::Application::GetStats();
            const Math::float2 mouse = Core::Input::GetMousePosition();
            const int space = Core::Input::IsKeyDown(Core::Key_Space);
            const char* input = cubeFocused ? "cube" : (tiny2DFocused ? "tiny2D" : "main");
            ArenaScope scratch(ScratchBegin());
            StringView title = PushFormat(scratch, "engine triangle - %u fps - input: %s, mouse %.0f %.0f, space %d", stats.FPS, input, mouse.x, mouse.y, space);
            Core::SetWindowTitle(window, title);
        }

        if (window.framebuffer)
            DrawTriangle(triangle, device, commandList, window.framebuffer, RHI::Color(0.08f, 0.08f, 0.12f, 1.f));

        if (cubeWindow.framebuffer)
            DrawCube(cube, device, commandList, cubeWindow.framebuffer, RHI::Color(0.12f, 0.2f, 0.12f, 1.f), (float)time);

        if (tiny2DWindow.framebuffer)
            DrawTiny2D(tiny2D, device, commandList, tiny2DWindow, ts, (float)time);
    }
};

Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    Core::ApplicationDesc desc;
    desc.windowDesc.title = "Triangle";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    TriangleLayer* layer = new TriangleLayer();
    Core::Application::PushLayer(layer);
    return app;
}
