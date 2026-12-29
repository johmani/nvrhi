#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#define ENABLE_WINDOW_EVENTS
#include "engine.h"

#include "Embeded/dxbc/triangle_vs.bin.h"
#include "Embeded/dxbc/triangle_ps.bin.h"

// Main thread job test: A submits C while it runs, so the jobs must run as A, B, C
static int g_JobCount = 0;
static bool g_JobsInOrder = true;

static void RunJob(void* userData)
{
    int expected = g_JobCount++;
    g_JobsInOrder = g_JobsInOrder && (int)(size_t)userData == expected;

    if (expected == 0)
        Core::Jops::SubmitToMainThread(RunJob, (void*)(size_t)2);

    if (expected == 2)
        LOG_INFO("main thread jobs: %s", g_JobsInOrder ? "PASS" : "FAIL");
}

struct TriangleLayer : Core::Layer
{
    nvrhi::DeviceHandle device;
    nvrhi::CommandListHandle commandList;
    nvrhi::ShaderHandle vertexShader;
    nvrhi::ShaderHandle pixelShader;
    nvrhi::GraphicsPipelineHandle pipeline;
    float titleTime = 0.0f;
    Core::Window tool; // second window, F2

    static void OnToolEvent(const Core::Event& event, void*)
    {
        if (event.type == Core::EventType_WindowClose)
            LOG_INFO("tool: WindowClose");
        else if (event.type == Core::EventType_WindowFocus)
            LOG_INFO("tool: WindowFocus: %d", event.windowFocus.focused);
        else if (event.type == Core::EventType_KeyPressed)
            LOG_INFO("tool: KeyPressed: %u", event.keyPressed.code);
    }

    void OpenTool()
    {
        Core::WindowDesc desc;
        desc.title = "tool";
        desc.width = 640;
        desc.height = 360;
        desc.swapChainDesc.vsync = false; // the main window already waits for vsync

        Core::InitWindow(tool, desc);
        tool.eventCallback = OnToolEvent;

        // the same after every F2 reopen: a closed window gives its memory back
        Core::ApplicationContext& context = Core::GetAppContext();
        LOG_INFO("tool opened, permanent arena position: %llu", (unsigned long long)ArenaPos(context.permanentArena));
    }

    void OnDetach() override
    {
        Core::DestroyWindow(tool);
    }

    void OnAttach() override
    {
        device = Core::RHI::GetDevice();
        commandList = nvrhi::createCommandList(device);

        Core::Jops::SubmitToMainThread(RunJob, (void*)(size_t)0);
        Core::Jops::SubmitToMainThread(RunJob, (void*)(size_t)1);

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

    // F2 opens / closes the tool window, F3 locks the cursor, F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
            Core::Application::Shutdown();

        if (Core::Input::IsKeyPressed(Core::Key_F2))
        {
            if (tool.handle)
                Core::DestroyWindow(tool);
            else
                OpenTool();
        }

        if (tool.closeRequested && tool.handle)
            Core::DestroyWindow(tool);

        bool toolFocused = tool.handle && Core::IsWindowFocused(tool);

        if (Core::Input::IsKeyPressed(Core::Key_F3))
        {
            bool locked = Core::Input::GetCursorMode() == Core::Cursor::Mode_Disabled;
            Core::Input::SetCursorMode(locked ? Core::Cursor::Mode_Normal : Core::Cursor::Mode_Disabled);
        }

        if (Core::Input::IsKeyPressed(Core::Key_F11))
            Core::ToggleWindowFullScreen(toolFocused ? tool : window);

        double time = Core::Application::GetTime();
        if (time - titleTime >= 0.1)
        {
            titleTime = (float)time;
            const Core::Stats& stats = Core::Application::GetStats();
            const Math::float2 mouse = Core::Input::GetMousePosition();
            const int space = Core::Input::IsKeyDown(Core::Key_Space);
            const char* input = toolFocused ? "tool" : "main";
            ArenaScope scratch(ScratchBegin());
            StringView title = PushFormat(scratch, "engine triangle - %u fps - input: %s, mouse %.0f %.0f, space %d", stats.FPS, input, mouse.x, mouse.y, space);
            Core::SetWindowTitle(window, title);
        }

        if (window.framebuffer)
            Draw(window.framebuffer, nvrhi::Color(0.08f, 0.08f, 0.12f, 1.f));

        if (tool.framebuffer)
            Draw(tool.framebuffer, nvrhi::Color(0.12f, 0.2f, 0.12f, 1.f));
    }

    void Draw(nvrhi::Framebuffer* target, const nvrhi::Color& clearColor)
    {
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
        nvrhi::clearTextureFloat(commandList, backBuffer, nvrhi::AllSubresources, clearColor);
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
