#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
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

    // F11 toggles full screen, Escape quits
    void OnUpdate(Core::Timestep ts) override
    {
        Core::Window& window = Core::Application::GetWindow();

        if (Core::Input::IsKeyPressed(Core::Key::Escape))
            Core::Application::Shutdown();

        if (Core::Input::IsKeyPressed(Core::Key::F11))
            window.ToggleScreenState();

        double time = Core::Application::GetTime();
        if (time - titleTime >= 0.5)
        {
            titleTime = (float)time;
            const Core::Stats& stats = Core::Application::GetStats();
            const String title = formatString("engine triangle - %u fps", stats.FPS);
            window.SetTitle(title);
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
    Core::ApplicationDesc desc;
    desc.windowDesc.title = "engine triangle";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    TriangleLayer* layer = new TriangleLayer();
    Core::Application::PushLayer(layer);
    return app;
}
