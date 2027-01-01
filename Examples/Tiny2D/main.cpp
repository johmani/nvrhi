#define ENABLE_WINDOW_EVENTS
#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

#define TINY2D_IMPLEMENTATION
#include "Tiny2D/Tiny2D.h"

#define CAMERA_IMPLEMENTATION
#include "Camera.h"

struct Tiny2DLayer : Core::Layer
{
    RHI::DeviceHandle device;
    RHI::CommandListHandle commandList;
    Tiny2D::ViewHandle view = nullptr;
    OrbitCamera orbitCamera;
    FlyCamera flyCamera;
    bool useFlyCamera = false;

    void OnAttach() override
    {
        device = Core::GPU::GetDevice();
        commandList = RHI::CreateCommandList(device);
        Tiny2D::Init(device);

        const Core::Window& window = Core::Application::GetWindow();
        const float aspect = window.desc.height > 0 ? (float)window.desc.width / (float)window.desc.height : 16.0f / 9.0f;

        orbitCamera = OrbitCamera(45.0f, aspect, 0.1f, 100.0f);
        orbitCamera.transform.rotation = Math::normalize(
            Math::angleAxis(0.785f, Math::float3(0.0f, 1.0f, 0.0f)) *
            Math::angleAxis(-0.45f, Math::float3(1.0f, 0.0f, 0.0f)));
        CameraFocus(orbitCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);

        flyCamera = FlyCamera(45.0f, aspect, 0.1f, 100.0f, 10.0f);
        flyCamera.transform = orbitCamera.transform;
        CameraUpdateView(flyCamera);
    }

    void OnDetach() override
    {
        Tiny2D::DestroyView(view);
        Tiny2D::Shutdown();
    }

#ifdef ENABLE_WINDOW_EVENTS
    bool OnEvent(const Core::Event& event) override
    {
        if (event.type == Core::EventType_MouseScrolled)
        {
            if (useFlyCamera)
                CameraAddScroll(flyCamera, event.mouseScrolled.y);
            else
                CameraAddScroll(orbitCamera, event.mouseScrolled.y);
            return true;
        }
        return false;
    }
#endif

    void DrawScene(float time)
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

    // Tab switches Orbit/Fly camera, F focuses origin, F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
            Core::Application::Shutdown();

        if (Core::Input::IsKeyPressed(Core::Key_F11))
            Core::ToggleWindowFullScreen(window);

        if (Core::Input::IsKeyPressed(Core::Key_Tab))
        {
            if (useFlyCamera)
            {
                orbitCamera.transform = flyCamera.transform;
                CameraUpdateView(orbitCamera);
            }
            else
            {
                flyCamera.transform = orbitCamera.transform;
                CameraUpdateView(flyCamera);
            }
            useFlyCamera = !useFlyCamera;
            Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
            orbitCamera.dragging = false;
            flyCamera.dragging = false;
        }

        if (Core::Input::IsKeyPressed(Core::Key_F))
        {
            if (useFlyCamera)
                CameraFocus(flyCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);
            else
                CameraFocus(orbitCamera, { 0.0f, 0.5f, 0.0f }, 12.0f);
        }

        RHI::Framebuffer* target = window.framebuffer;
        if (!target)
            return;

        const RHI::FramebufferDesc& targetDesc = RHI::GetDesc(target);
        RHI::Texture* backBuffer = targetDesc.colorAttachments[0].texture;
        const RHI::TextureDesc& backBufferDesc = RHI::GetDesc(backBuffer);

        if (useFlyCamera)
        {
            CameraSetViewportSize(flyCamera, backBufferDesc.width, backBufferDesc.height);
            CameraUpdate(flyCamera, window, ts);
        }
        else
        {
            CameraSetViewportSize(orbitCamera, backBufferDesc.width, backBufferDesc.height);
            CameraUpdate(orbitCamera, window, ts);
        }

        const float time = (float)Core::Application::GetTime();

        Tiny2D::ViewDesc viewDesc;
        viewDesc.viewProj = useFlyCamera ? flyCamera.view.viewProjection : orbitCamera.view.viewProjection;
        viewDesc.viewSize = { (int)backBufferDesc.width, (int)backBufferDesc.height };
        viewDesc.renderTargetColorFormat = backBufferDesc.format;

        RHI::Open(commandList);
        Tiny2D::BeginScene(view, commandList, viewDesc);
        DrawScene(time);
        Tiny2D::EndScene();
        RHI::Texture* color = Tiny2D::GetColorTarget(view);
        RHI::CopyTexture(commandList, backBuffer, RHI::TextureSlice(), color, RHI::TextureSlice());
        RHI::Close(commandList);
        RHI::ExecuteCommandList(device, commandList.Get());
    }
};

Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    Core::ApplicationDesc desc;
    desc.windowDesc.title = "engine Tiny2D";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    Tiny2DLayer* layer = new Tiny2DLayer();
    Core::Application::PushLayer(layer);
    return app;
}
