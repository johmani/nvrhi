#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#define ENABLE_WINDOW_EVENTS
#include "engine.h"

#include "Embeded/dxbc/triangle_vs.bin.h"
#include "Embeded/dxbc/triangle_ps.bin.h"

struct TriangleLayer : Core::Layer
{
    nvrhi::DeviceHandle device;
    nvrhi::CommandListHandle commandList;
    nvrhi::ShaderHandle vertexShader;
    nvrhi::ShaderHandle pixelShader;
    nvrhi::GraphicsPipelineHandle pipeline;
    float titleTime = 0.0f;

    void OnAttach() override
    {
        device = Core::RHI::GetDevice();
        commandList = nvrhi::createCommandList(device);

        nvrhi::ShaderDesc vertexDesc;
        vertexDesc.shaderType = nvrhi::ShaderType::Vertex;
        vertexDesc.debugName = "vs";
        vertexShader = nvrhi::createShader(device, vertexDesc, g_triangle_vs_dxbc, sizeof(g_triangle_vs_dxbc));

        nvrhi::ShaderDesc pixelDesc;
        pixelDesc.shaderType = nvrhi::ShaderType::Pixel;
        pixelDesc.debugName = "ps";
        pixelShader = nvrhi::createShader(device, pixelDesc, g_triangle_ps_dxbc, sizeof(g_triangle_ps_dxbc));
    }

    // Logs every event. WindowClose is handled by the engine and never gets here
    bool OnEvent(const Core::Event& event) override
    {
        switch (event.type)
        {
        case Core::EventType_WindowResize:
            LOG_INFO("WindowResize: %u x %u", event.windowResize.width, event.windowResize.height);
            break;
        case Core::EventType_WindowDrop:
            for (int i = 0; i < event.windowDrop.count; i++)
                LOG_INFO("WindowDrop: %s", event.windowDrop.paths[i]);
            break;
        case Core::EventType_WindowContentScale:
            LOG_INFO("WindowContentScale: %f, %f", event.windowContentScale.x, event.windowContentScale.y);
            break;
        case Core::EventType_WindowMaximize:
            LOG_INFO("WindowMaximize: %d", event.windowMaximize.maximized);
            break;
        case Core::EventType_WindowMinimized:
            LOG_INFO("WindowMinimized: %d", event.windowMinimized.minimized);
            break;
        case Core::EventType_WindowFocus:
            LOG_INFO("WindowFocus: %d", event.windowFocus.focused);
            break;
        case Core::EventType_WindowThemeChange:
            LOG_INFO("WindowThemeChange: light %d, accent %u", event.windowThemeChange.light, event.windowThemeChange.accent);
            break;
        case Core::EventType_KeyPressed:
            LOG_INFO("KeyPressed: %u, repeat %d", event.keyPressed.code, event.keyPressed.repeat);
            break;
        case Core::EventType_KeyReleased:
            LOG_INFO("KeyReleased: %u", event.keyReleased.code);
            break;
        case Core::EventType_KeyTyped:
            LOG_INFO("KeyTyped: %u", event.keyTyped.codePoint);
            break;
        case Core::EventType_MouseMoved:
            LOG_INFO("MouseMoved: %f, %f", event.mouseMoved.x, event.mouseMoved.y);
            break;
        case Core::EventType_MouseEnter:
            LOG_INFO("MouseEnter: %d", event.mouseEnter.entered);
            break;
        case Core::EventType_MouseScrolled:
            LOG_INFO("MouseScrolled: %f, %f", event.mouseScrolled.x, event.mouseScrolled.y);
            break;
        case Core::EventType_MouseButtonPressed:
            LOG_INFO("MouseButtonPressed: %u", event.mouseButtonPressed.button);
            break;
        case Core::EventType_MouseButtonReleased:
            LOG_INFO("MouseButtonReleased: %u", event.mouseButtonReleased.button);
            break;
        case Core::EventType_GamepadButtonPressed:
            LOG_INFO("GamepadButtonPressed: gamepad %u, button %u", event.gamepadButtonPressed.id, event.gamepadButtonPressed.button);
            break;
        case Core::EventType_GamepadButtonReleased:
            LOG_INFO("GamepadButtonReleased: gamepad %u, button %u", event.gamepadButtonReleased.id, event.gamepadButtonReleased.button);
            break;
        case Core::EventType_GamepadAxisMoved:
            LOG_INFO("GamepadAxisMoved: gamepad %u, axis %u, %f, %f", event.gamepadAxisMoved.id, event.gamepadAxisMoved.axis, event.gamepadAxisMoved.x, event.gamepadAxisMoved.y);
            break;
        case Core::EventType_GamepadConnected:
            LOG_INFO("GamepadConnected: gamepad %u, connected %d", event.gamepadConnected.id, event.gamepadConnected.connected);
            break;
        default:
            LOG_WARN("unhandled event type %d", event.type);
            break;
        }

        return false;
    }

    // F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
            Core::Application::Shutdown();

        if (Core::Input::IsKeyPressed(Core::Key_F11))
            Core::ToggleWindowFullScreen(window);

        double time = Core::Application::GetTime();
        if (time - titleTime >= 0.5)
        {
            titleTime = (float)time;
            const Core::Stats& stats = Core::Application::GetStats();
            const String title = formatString("engine triangle - %u fps", stats.FPS);
            Core::SetWindowTitle(window, title);
        }

        nvrhi::Framebuffer* target = window.framebuffer;
        if (!target)
            return;

        const nvrhi::FramebufferInfoEx& framebufferInfo = nvrhi::getFramebufferInfo(target);
        if (!pipeline)
        {
            nvrhi::GraphicsPipelineDesc pipelineDesc = {
                .VS = vertexShader,
                .PS = pixelShader,
                .renderState = {
                    .depthStencilState = {
                        .depthTestEnable = false,
                        .depthWriteEnable = false
                    },
                    .rasterState = {
                        .cullMode = nvrhi::RasterCullMode::None
                    },
                }
            };
            pipeline = nvrhi::createGraphicsPipeline(device, pipelineDesc, framebufferInfo);
        }

        nvrhi::GraphicsState state = {
            .pipeline = pipeline,
            .framebuffer = target,
            .viewport = {
                .viewports = { nvrhi::Viewport((float)framebufferInfo.width, (float)framebufferInfo.height) },
                .scissorRects = { nvrhi::Rect(framebufferInfo.width, framebufferInfo.height) }
            }
        };

        nvrhi::DrawArguments drawArguments = {
            .vertexCount = 3,
        };

        const nvrhi::FramebufferDesc& framebufferDesc = nvrhi::getDesc(target);
        nvrhi::Texture* backBuffer = framebufferDesc.colorAttachments[0].texture;

        nvrhi::open(commandList);
        nvrhi::clearTextureFloat(commandList, backBuffer, nvrhi::AllSubresources, nvrhi::Color(0.08f, 0.08f, 0.12f, 1.f));
        nvrhi::setGraphicsState(commandList, state);
        nvrhi::draw(commandList, drawArguments);
        nvrhi::close(commandList);
        nvrhi::executeCommandList(device, commandList.Get());
    }
};

Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    // shows the event log, call it before the log is opened
    AllocConsole();

    Core::ApplicationDesc desc;
    desc.windowDesc.title = "engine triangle";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.windowDesc.setJoystickCallback = true; // gamepad events are off by default
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    TriangleLayer* layer = new TriangleLayer();
    Core::Application::PushLayer(layer);
    return app;
}
