#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

struct EmptyLayer : Core::Layer
{
    RHI::DeviceHandle device;
    RHI::CommandListHandle commandList;

    void OnAttach() override
    {
        device = Core::GPU::GetDevice();
        commandList = RHI::CreateCommandList(device);
    }

    void OnDetach() override
    {
    }

    void OnUpdate(Core::Timestep ts) override
    {
        (void)ts;

        if (Core::Input::IsKeyPressed(Core::Key_Escape))
            Core::Application::Shutdown();

        Core::Window& window = Core::Application::GetWindow();
        if (!window.framebuffer)
            return;

        RHI::Open(commandList);
        RHI::Utils::ClearColorAttachment(commandList, window.framebuffer, 0, RHI::Color(0.08f, 0.08f, 0.12f, 1.f));
        RHI::Close(commandList);
        RHI::ExecuteCommandList(device, commandList);
    }
};

Core::ApplicationContext* Core::CreateApplication(Core::ApplicationCommandLineArgs args)
{
    Core::ApplicationDesc desc;
    desc.windowDesc.title = "Empty";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    EmptyLayer* layer = new EmptyLayer();
    Core::Application::PushLayer(layer);
    return app;
}
