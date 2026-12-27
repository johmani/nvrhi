
#define NOMINMAX

#include "Core/Core.h"

#include <ShaderMake/ShaderBlob.h>

#include <math.h>
#include <stdlib.h>
#include <string> // ShaderMake messages

#ifdef CORE_ENABLE_FILE_DIALOG_API
#include <nfd.hpp>
#endif

#ifdef CORE_ENABLE_IMAGE_API
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"
#endif

#ifdef CORE_ENABLE_ZIP_API
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAME
#include <miniz.c>
#endif

#if defined(CORE_PLATFORM_WINDOWS)



#include <windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

#endif
#if defined(CORE_PLATFORM_LINUX)
#  include <unistd.h>
#  include <time.h>
#endif

#if defined(CORE_PLATFORM_WINDOWS) && CORE_FORCE_DISCRETE_GPU
extern "C"
{
    // Declaring this symbol makes the OS run the app on the discrete GPU on NVIDIA Optimus laptops by default
    __declspec(dllexport) DWORD NvOptimusEnablement = 1;
    // Same as above, for laptops with AMD GPUs
    __declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace Math
{
    float abs(float v) { return fabsf(v); }
    float sin(float v) { return sinf(v); }
    float cos(float v) { return cosf(v); }
    float atan2(float y, float x) { return atan2f(y, x); }

    float length(float2 v) { return sqrtf(v.x * v.x + v.y * v.y); }

    float length(float3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }

    float2 normalize(float2 v)
    {
        float len = length(v);
        return len > 0.0f ? float2{ v.x / len, v.y / len } : float2{};
    }

    float3 normalize(float3 v)
    {
        float len = length(v);
        return len > 0.0f ? float3{ v.x / len, v.y / len, v.z / len } : float3{};
    }
}

namespace Core {

    //////////////////////////////////////////////////////////////////////////
    // Log
    //////////////////////////////////////////////////////////////////////////

#if CORE_LOG_LEVEL > 0

    static void* s_File = nullptr;
    static Mutex s_Mutex;
    static String s_ClientName;

#ifdef CORE_PLATFORM_WINDOWS
    constexpr const char* c_NewLine = "\r\n";
#else
    constexpr const char* c_NewLine = "\n";
#endif

    static void Write(const String& name, int level, const char* s)
    {
        static const char* levels[] = { "trace", "info", "warning", "error", "critical" };
        static const char* colors[] = { "\033[37m", "\033[32m", "\033[33m\033[1m", "\033[31m\033[1m", "\033[1m\033[41m" };

#ifdef CORE_PLATFORM_WINDOWS
        SYSTEMTIME now;
        GetLocalTime(&now);
        String time = formatString("%02u:%02u:%02u", now.wHour, now.wMinute, now.wSecond);
#else
        time_t seconds = ::time(nullptr);
        tm now = {};
        localtime_r(&seconds, &now);
        String time = formatString("%02d:%02d:%02d", now.tm_hour, now.tm_min, now.tm_sec);
#endif

        String console = formatString("%s[%s] %s: %s\033[0m%s", colors[level], time.c_str(), name.c_str(), s, c_NewLine);
        String line = formatString("[%s] [%s] %s: %s%s", time.c_str(), levels[level], name.c_str(), s, c_NewLine);

        LockGuard lock(s_Mutex);

        void* output = FileSystem::StandardOutput();
        if (output)
            FileSystem::WriteToFile(output, console.c_str(), console.size());

        if (s_File)
            FileSystem::WriteToFile(s_File, line.c_str(), line.size());
    }

    void Log::Init(StringView client)
    {
#ifdef CORE_PLATFORM_WINDOWS
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode;
        if (GetConsoleMode(h, &mode))
            SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
        s_File = FileSystem::OpenForWrite(client);
        s_ClientName = String(pathStem(client));
    }

    void Log::Shutdown()
    {
        if (s_File)
            FileSystem::CloseFile(s_File);
        s_File = nullptr;
    }

    void Log::Trace(const char* s) { Write(s_ClientName, 0, s); }
    void Log::Info(const char* s) { Write(s_ClientName, 1, s); }
    void Log::Warn(const char* s) { Write(s_ClientName, 2, s); }
    void Log::Error(const char* s) { Write(s_ClientName, 3, s); }
    void Log::Critical(const char* s) { Write(s_ClientName, 4, s); }

#endif

    //////////////////////////////////////////////////////////////////////////
    // Layer Stack
    //////////////////////////////////////////////////////////////////////////

    void LayerStack::Clear()
    {
        for (Layer* layer : layers)
        {
            layer->OnDetach();
            delete layer;
        }

        layers.clear();
        layerInsertIndex = 0;
    }

    void LayerStack::PushLayer(Layer* layer)
    {
        CORE_ASSERT(layer);

        layers.insert(layerInsertIndex, layer);
        layerInsertIndex++;
        layer->OnAttach();
    }

    void LayerStack::PushOverlay(Layer* overlay)
    {
        CORE_ASSERT(overlay);

        layers.push_back(overlay);
        overlay->OnAttach();
    }

    void LayerStack::PopLayer(Layer* layer)
    {
        CORE_ASSERT(layer);

        for (uint32 i = 0; i < layerInsertIndex; i++)
        {
            if (layers[i] == layer)
            {
                layer->OnDetach();
                layers.erase(i);
                layerInsertIndex--;
                return;
            }
        }
    }

    void LayerStack::PopOverlay(Layer* overlay)
    {
        CORE_ASSERT(overlay);

        for (size_t i = layerInsertIndex; i < layers.size(); i++)
        {
            if (layers[i] == overlay)
            {
                overlay->OnDetach();
                layers.erase(i);
                return;
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // Application
    //////////////////////////////////////////////////////////////////////////

    ApplicationContext& GetAppContext() { return *ApplicationContext::s_Instance; }

    namespace Application {

        void Restart() 
        { 
            auto& ctx = GetAppContext();
            ctx.running = false;
        }
        
        void RestartProcess()
        {
            auto& ctx = GetAppContext();
            ctx.running = false;
            ApplicationContext::s_ApplicationRunning = false;
        }
        
        void Shutdown() 
        { 
            auto& ctx = GetAppContext();
            ctx.running = false;  
            ApplicationContext::s_ApplicationRunning = false; 
            ApplicationContext::s_IsProcessRunning = false; 
        }
        
        bool IsApplicationRunning()
        {
            return ApplicationContext::s_ApplicationRunning;
        }

        bool IsProcessRunning()
        {
            return ApplicationContext::s_IsProcessRunning;
        }

        void PushLayer(Layer* overlay) { GetAppContext().layerStack.PushLayer(overlay); }
        void PushOverlay(Layer* layer) { GetAppContext().layerStack.PushOverlay(layer); }
        void PopLayer(Layer* layer) { GetAppContext().layerStack.PopLayer(layer); }
        void PopOverlay(Layer* overlay) { GetAppContext().layerStack.PopOverlay(overlay); }
        const Stats& GetStats() { return GetAppContext().appStats; }
        const ApplicationDesc& GetApplicationDesc() { return GetAppContext().applicationDesc; }
        float GetAverageFrameTimeSeconds() { return GetAppContext().averageFrameTime; }
        float GetLastFrameTime() { return  GetAppContext().lastFrameTime; }
        float GetTimestamp() { return GetAppContext().frameTimestamp; }
        void  SetFrameTimeUpdateInterval(float seconds) { GetAppContext().averageTimeUpdateInterval = seconds; }
        void SetFrameRateLimit(int hz) { GetAppContext().applicationDesc.frameRateLimit = hz; }
        Window& GetWindow() { return  GetAppContext().mainWindow; }
    }

#ifdef ENABLE_WINDOW_EVENTS
    void OnEvent(Event& e, void* userData)
    {
        CORE_PROFILE_FUNCTION();

        auto& c = GetAppContext();

        DispatchEvent<WindowCloseEvent>(e, [](WindowCloseEvent& e) {

            Application::Shutdown();
            return true;
            });

        for (size_t i = c.layerStack.layers.size(); i > 0; i--)
        {
            if (e.handled)
                break;
            c.layerStack.layers[i - 1]->OnEvent(e);
        }
    }
#endif // ENABLE_WINDOW_EVENTS

    void ApplicationContext::Run()
    {
        CORE_PROFILE_FUNCTION();

#ifdef CORE_PLATFORM_WINDOWS
        struct TimePeriod 
        { 
            TimePeriod() { timeBeginPeriod(1); } 
            ~TimePeriod() { timeEndPeriod(1); }

        } timePeriod;
#endif
        
        double nextFrameTime = Application::GetTime();

        while (running)
        {
            CORE_PROFILE_FRAME();
            CORE_PROFILE_SCOPE("Core Loop");

            Profiler::BeginFrame();

            double time = Application::GetTime();
            Timestep timestep = (float)time - lastFrameTime;
            lastFrameTime = (float)time;
            frameTimestamp = timestep;

            blockingEventsUntilNextFrame = false;
            bool headlessDevice = applicationDesc.deviceDesc.headlessDevice;
            bool shouldPause = (applicationDesc.pauseOnMinimize && mainWindow.IsMinimized()) || (applicationDesc.pauseOnFocusLoss && !mainWindow.IsFocused());

            {
                CORE_PROFILE_SCOPE("Frame Work");
                BUILTIN_PROFILE_CPU("Frame Work");

                {
                    CORE_PROFILE_SCOPE_NC("ExecuteMainThreadQueue", 0xAA0000);

                    // jobs queued while these run wait for the next frame
                    size_t count = 0;
                    {
                        LockGuard lock(mainThreadQueueMutex);
                        const size_t queued = mainThreadQueue.size();
                        count = queued < mainThreadMaxJobsPerFrame ? queued : mainThreadMaxJobsPerFrame;
                    }

                    for (size_t i = 0; i < count; i++)
                    {
                        Jops::MainThreadJob job;
                        {
                            LockGuard lock(mainThreadQueueMutex);
                            job = mainThreadQueue.front();
                            mainThreadQueue.pop();
                        }
                        // without the lock, so the job can submit more
                        job.function(job.userData);
                    }
                }

                if (!shouldPause)
                {
                    nvrhi::Framebuffer* framebuffer = nullptr;
                    if (!headlessDevice)
                    {
                        auto sc = GetAppContext().mainWindow.swapChain;

                        if (sc)
                        {
                            sc->UpdateSize();
                            if (sc->BeginFrame())
                            {
                                framebuffer = sc->GetCurrentFramebuffer();
                            }
                        }
                    }

                    FrameInfo info = { timestep, framebuffer };

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnBegin");
                        BUILTIN_PROFILE_CPU("OnBegin");

                        for (Layer* layer : layerStack)
                            layer->OnBegin(info);
                    }

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnUpdate");
                        BUILTIN_PROFILE_CPU("OnUpdate");

                        for (Layer* layer : layerStack)
                            layer->OnUpdate(info);
                    }

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnEnd");
                        BUILTIN_PROFILE_CPU("OnEnd");

                        for (Layer* layer : layerStack)
                            layer->OnEnd(info);
                    }

                    if (!headlessDevice)
                    {
                        BUILTIN_PROFILE_CPU("Present");

                        auto sc = GetAppContext().mainWindow.swapChain;
                        if (sc)
                        {
                            sc->Present();
                        }
                    }
                }
                else
                {
                    OS::SleepSeconds(0.01);
                }

                if (!headlessDevice)
                    mainWindow.UpdateEvent();
            }

            if (!shouldPause && applicationDesc.frameRateLimit > 0)
            {
                CORE_PROFILE_SCOPE_NC("Frame Sleep", 0x00FF00);
                BUILTIN_PROFILE_CPU("Frame Sleep");

                double targetDt = 1.0 / (double)applicationDesc.frameRateLimit;
                nextFrameTime += targetDt;

                double now = Application::GetTime();
                if (nextFrameTime < now - targetDt)
                    nextFrameTime = now;

                double remaining = nextFrameTime - Application::GetTime();
                OS::SleepSeconds(remaining);
            }

            Profiler::EndFrame();

            CORE_PROFILE_FRAME();
        }
    }

    bool Random::Bool() { return GetGenerator().Next() >> 31; }
    int Random::Int() { return (int)GetGenerator().Next(); }

    int Random::Int(int min, int max)
    {
        uint32_t offset = Uint(0, (uint32_t)max - (uint32_t)min);
        return (int)((uint32_t)min + offset);
    }

    uint32_t Random::Uint() { return GetGenerator().Next(); }

    uint32_t Random::Uint(uint32_t min, uint32_t max)
    {
        uint32_t bound = max - min + 1; // 0 for the full range
        PCG32& generator = GetGenerator();
        return bound ? min + generator.Next(bound) : generator.Next();
    }

    uint64_t Random::Uint64()
    {
        PCG32& generator = GetGenerator();
        uint64_t high = generator.Next();
        uint64_t low = generator.Next();
        return (high << 32) | low;
    }

    float Random::Float() { return (GetGenerator().Next() >> 8) * 0x1p-24f; }
    float Random::Float(float min, float max) { return min + Float() * (max - min); }

    double Random::Double() { return (Uint64() >> 11) * 0x1p-53; }
    double Random::Double(double min, double max) { return min + Double() * (max - min); }

    PCG32& Random::GetGenerator()
    {
        static thread_local PCG32 generator = []
        {
            uint64_t seeds[2] = {};
            OS::FillRandom(seeds, sizeof(seeds));
            return PCG32(seeds[0], seeds[1]);
        }();

        return generator;
    }

    Random64::Random64() { OS::FillRandom(&id, sizeof(id)); }

    void Timer::Reset() { start = Application::GetTime(); }
    float Timer::ElapsedSeconds() const { return float(Application::GetTime() - start); }
    float Timer::ElapsedMilliseconds() const { return float((Application::GetTime() - start) * 1e3); }
    float Timer::ElapsedMicroseconds() const { return float((Application::GetTime() - start) * 1e6); }
    float Timer::ElapsedNanoseconds() const { return float((Application::GetTime() - start) * 1e9); }

    ApplicationContext::ApplicationContext(const ApplicationDesc& desc)
        : applicationDesc(desc)
#ifdef ENABLE_JOPES
        , executor(desc.workersNumber)
#endif // ENABLE_JOPES
    {
        CORE_PROFILE_FUNCTION();

#if CORE_LOG_LEVEL > 0
        Log::Init(desc.logFile);
#endif

        LOG_INFO("Creat Application [%s]", applicationDesc.windowDesc.title.c_str());

        s_Instance = this;
        
        cpuProfilerRecords.resize(100);
        gpuProfilerRecords.resize(100);

        auto commandLineArgs = applicationDesc.commandLineArgs;
        if (commandLineArgs.count > 1)
        {
            LOG_INFO("CommandLineArgs : ");
            for (int i = 0; i < commandLineArgs.count; i++)
            {
                LOG_INFO("- [%d] : %s", i, commandLineArgs[i]);
            }
        }

        if (!applicationDesc.workingDirectory.empty())
            FileSystem::SetWorkingDirectory(applicationDesc.workingDirectory);

        if (!applicationDesc.deviceDesc.headlessDevice)
        {
            mainWindow.Init(applicationDesc.windowDesc);
#ifdef ENABLE_WINDOW_EVENTS
            mainWindow.eventCallback = OnEvent;
#endif // ENABLE_WINDOW_EVENTS
        }

        if (applicationDesc.createDefaultDevice)
            RHI::TryCreateDefaultDevice();

        if (!applicationDesc.deviceDesc.headlessDevice)
        {
            mainWindow.swapChain = RHI::GetDeviceManager()->CreateSwapChain(mainWindow.desc.swapChainDesc, mainWindow.handle);
        }
    }

    // The teardown order matters: each step may still use what the later steps destroy
    ApplicationContext::~ApplicationContext()
    {
        CORE_PROFILE_FUNCTION();

        // GPU queries must be released while their device is alive
        gpuProfilerRecords.clear();

        // queued and running jobs may execute code from a module, running jobs can still queue more
        auto dropJobs = [this]()
        {
#ifdef ENABLE_JOPES
            executor.wait_for_all();
#endif // ENABLE_JOPES
            mainThreadQueue.clear();
        };
        dropJobs();

        // modules shut down last loaded first
        Array<Pair<uint32, Modules::ModuleHandle>> unloadOrder;
        unloadOrder.reserve(modules.size());
        for (auto& [handle, moduleData] : modules)
        {
            size_t index = 0;
            while (index < unloadOrder.size() && unloadOrder[index].first > moduleData->loadOrder)
                index++;

            Pair<uint32, Modules::ModuleHandle> entry(moduleData->loadOrder, handle);
            unloadOrder.insert(index, entry);
        }

        // shut down every module, so each one can pop and delete its own layers
        for (auto& [loadOrder, handle] : unloadOrder)
        {
            auto it = modules.find(handle);
            if (it != modules.end())
            {
                Modules::ShutdownModule(*it->second);
            }
        }

        // layers still on the stack may come from a module, so delete them while the libraries are loaded
        layerStack.Clear();

        // shutdown and detach may have queued more work
        dropJobs();

        for (auto& [loadOrder, handle] : unloadOrder)
        {
            auto it = modules.find(handle);
            if (it != modules.end())
            {
                Modules::ModuleData* moduleData = it->second;
                modules.erase(handle);
                delete moduleData;
            }
        }

        // modules loaded by a shutdown callback
        for (auto& [handle, moduleData] : modules)
            delete moduleData;
        modules.clear();

        // the swap chain must be destroyed before its device
        mainWindow.Destroy();

        for (RHI::DeviceManager* manager : managers)
        {
            if (manager)
            {
                nvrhi::Device* device = manager->GetDevice();
                nvrhi::waitForIdle(device);
                delete manager;
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // Jops
    //////////////////////////////////////////////////////////////////////////

    namespace Jops {

#ifdef ENABLE_JOPES
        std::future<void> SubmitTask(const std::function<void()>& function) { return GetAppContext().executor.async(function); }
        
        Future RunTaskflow(Taskflow& taskflow) { return GetAppContext().executor.run(taskflow); }
        
        void WaitForAll() { GetAppContext().executor.wait_for_all(); }
#endif // ENABLE_JOPES
       
        void SetMainThreadMaxJobsPerFrame(uint32_t max) { GetAppContext().mainThreadMaxJobsPerFrame = max; }

        void SubmitToMainThread(JobFunction function, void* userData)
        {
            auto& c = GetAppContext();
            LockGuard lock(c.mainThreadQueueMutex);
            CORE_ASSERT(function);
            c.mainThreadQueue.push({ function, userData });
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // SwapChain
    //////////////////////////////////////////////////////////////////////////

    void SwapChain::ResetBackBuffers()
    {
        CORE_PROFILE_FUNCTION();

        swapChainFramebuffers.clear();
    }

    void SwapChain::ResizeBackBuffers()
    {
        CORE_PROFILE_FUNCTION();

        uint32_t backBufferCount = GetBackBufferCount();
        swapChainFramebuffers.resize(backBufferCount);
        for (uint32_t index = 0; index < backBufferCount; index++)
        {
            nvrhi::Texture* texture = GetBackBuffer(index);
            nvrhi::FramebufferAttachment attachment;
            attachment.texture = texture;

            nvrhi::FramebufferDesc framebufferDesc;
            framebufferDesc.colorAttachments.push_back(attachment);
            swapChainFramebuffers[index] = nvrhi::createFramebuffer(nvrhiDevice, framebufferDesc);
        }
    }

    void SwapChain::UpdateSize()
    {
        CORE_PROFILE_FUNCTION();

        int height, width;
        GetWindowClientSize(windowHandle, width, height);
        if (width == 0 || height == 0)
            return;

        if (int(desc.backBufferWidth) != width || int(desc.backBufferHeight) != height || (desc.vsync != isVSync && nvrhi::getGraphicsAPI(nvrhiDevice) == nvrhi::GraphicsAPI::VULKAN))
        {
            isVSync = desc.vsync;

            ResizeSwapChain(width, height);
        }
    }

    nvrhi::Framebuffer* SwapChain::GetCurrentFramebuffer()
    {
        return GetFramebuffer(GetCurrentBackBufferIndex());
    }

    nvrhi::Framebuffer* SwapChain::GetFramebuffer(uint32_t index)
    {
        if (index < swapChainFramebuffers.size())
            return swapChainFramebuffers[index];

        return nullptr;
    }

    //////////////////////////////////////////////////////////////////////////
    // RHI
    //////////////////////////////////////////////////////////////////////////
    
    namespace RHI {

        DeviceManager* CreateDeviceManager(const DeviceDesc& desc)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();
            auto& managers = c.managers;

            DeviceManager* dm = nullptr;

            for (size_t i = 0; i < desc.api.size(); i++)
            {
                auto api = desc.api[i];

                if (api == nvrhi::GraphicsAPI(-1))
                    continue;

                const char* apiName = nvrhi::utils::GraphicsAPIToString(api);
                LOG_INFO("Trying to create backend API: %s", apiName);

                switch (api)
                {
#if NVRHI_HAS_D3D11
                case nvrhi::GraphicsAPI::D3D11:  dm = CreateD3D11(); break;
#endif
#if NVRHI_HAS_D3D12
                case nvrhi::GraphicsAPI::D3D12:  dm = CreateD3D12(); break;
#endif
#if NVRHI_HAS_VULKAN
                case nvrhi::GraphicsAPI::VULKAN: dm = CreateVULKAN(); break;
#endif
                }

                if (dm)
                {
                    if (dm->CreateDevice(desc))
                    {
                        managers.push_back(dm);
                        break;
                    }

                    delete dm;
                }

                const char* failedName = nvrhi::utils::GraphicsAPIToString(api);
                LOG_ERROR("Failed to create backend API: %s", failedName);
            }

            return dm;
        }

        DeviceManager* GetDeviceManager(uint32_t index)
        {
            auto& managers = GetAppContext().managers;

            if (index < managers.size() && managers.size() >= 1)
                return managers[index];

            return nullptr;
        }

        nvrhi::DeviceHandle GetDevice(uint32_t index)
        {
            auto& managers = GetAppContext().managers;

            if (index < managers.size() && managers.size() >= 1)
                return managers[index]->GetDevice();

            return {};
        }

        void TryCreateDefaultDevice()
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            auto deviceDesc = c.applicationDesc.deviceDesc;
            size_t apiCount = deviceDesc.api.size();

            if (deviceDesc.api[0] == nvrhi::GraphicsAPI(-1))
            {
#ifdef CORE_PLATFORM_WINDOWS
                deviceDesc.api = {
            #if NVRHI_HAS_D3D11
                    nvrhi::GraphicsAPI::D3D11,
            #endif
            #if NVRHI_HAS_D3D12
                    nvrhi::GraphicsAPI::D3D12,
            #endif
            #if NVRHI_HAS_VULKAN
                    nvrhi::GraphicsAPI::VULKAN
            #endif
                };
#else
                deviceDesc.api = { nvrhi::GraphicsAPI::VULKAN };
#endif
                apiCount = deviceDesc.api.size();
            }

            DeviceManager* dm = CreateDeviceManager(deviceDesc);

            if (!dm)
            {
                LOG_CRITICAL("No graphics backend could be initialized!");
                exit(1);
            }
        }

        nvrhi::ShaderHandle CreateStaticShader(nvrhi::Device* device, StaticShader staticShader, const Array<ShaderMacro>* pDefines, const nvrhi::ShaderDesc& desc)
        {
            CORE_PROFILE_FUNCTION();

            nvrhi::ShaderHandle shader;

            Buffer buffer;
            switch (nvrhi::getGraphicsAPI(device))
            {
            case nvrhi::GraphicsAPI::D3D11:  buffer = staticShader.dxbc;  break;
            case nvrhi::GraphicsAPI::D3D12:  buffer = staticShader.dxil;  break;
            case nvrhi::GraphicsAPI::VULKAN: buffer = staticShader.spirv; break;
            }

            const void* permutationBytecode = buffer.data;
            size_t permutationSize = buffer.size;

            if (pDefines)
            {
                Array<ShaderMake::ShaderConstant> constants;
                constants.reserve(pDefines->size());
                for (const ShaderMacro& define : *pDefines)
                    constants.push_back({ define.name, define.definition });

                if (!ShaderMake::FindPermutationInBlob(buffer.data, buffer.size, constants.data(), uint32_t(constants.size()), &permutationBytecode, &permutationSize))
                {
                    const std::string message = ShaderMake::FormatShaderNotFoundMessage(buffer.data, buffer.size, constants.data(), uint32_t(constants.size()));
                    LOG_ERROR("CreateStaticShader : %s", message.c_str());
                }
            }

            shader = nvrhi::createShader(device, desc, permutationBytecode, permutationSize);

            return shader;
        }

        nvrhi::ShaderLibraryHandle CreateShaderLibrary(nvrhi::Device* device, StaticShader staticShader, const Array<ShaderMacro>* pDefines)
        {
            CORE_PROFILE_FUNCTION();

            nvrhi::ShaderLibraryHandle shader;

            Buffer buffer;
            switch (nvrhi::getGraphicsAPI(device))
            {
            case nvrhi::GraphicsAPI::D3D11:  buffer = staticShader.dxbc;  break;
            case nvrhi::GraphicsAPI::D3D12:  buffer = staticShader.dxil;  break;
            case nvrhi::GraphicsAPI::VULKAN: buffer = staticShader.spirv; break;
            }

            const void* permutationBytecode = buffer.data;
            size_t permutationSize = buffer.size;

            if (pDefines)
            {
                Array<ShaderMake::ShaderConstant> constants;
                constants.reserve(pDefines->size());
                for (const ShaderMacro& define : *pDefines)
                    constants.push_back({ define.name, define.definition });

                if (!ShaderMake::FindPermutationInBlob(buffer.data, buffer.size, constants.data(), uint32_t(constants.size()), &permutationBytecode, &permutationSize))
                {
                    const std::string message = ShaderMake::FormatShaderNotFoundMessage(buffer.data, buffer.size, constants.data(), uint32_t(constants.size()));
                    LOG_ERROR("CreateStaticShader : %s", message.c_str());
                }
            }

            shader = nvrhi::createShaderLibrary(device, permutationBytecode, permutationSize);

            return shader;
        }

        bool DeviceManager::CreateInstance(const DeviceInstanceDesc& pDesc)
        {
            CORE_PROFILE_FUNCTION();

            if (instanceCreated)
                return true;

            static_cast<DeviceInstanceDesc&>(desc) = pDesc;

            instanceCreated = CreateInstanceInternal();
            return instanceCreated;
        }

        bool DeviceManager::CreateDevice(const DeviceDesc& pDesc)
        {
            CORE_PROFILE_FUNCTION();

            desc = pDesc;

            if (!CreateInstance(desc))
                return false;

            if (!CreateDevice())
                return false;

            nvrhi::GraphicsAPI backend = nvrhi::getGraphicsAPI(GetDevice());
            const char* apiName = nvrhi::utils::GraphicsAPIToString(backend);
            LOG_INFO("[Backend API] : %s", apiName);

            return true;
        }

        void LogDeviceMessage(nvrhi::MessageSeverity severity, const char* messageText, void* userData)
        {
            switch (severity)
            {
            case nvrhi::MessageSeverity::Info:    LOG_INFO("[DeviceManager] : %s", messageText); break;
            case nvrhi::MessageSeverity::Warning: LOG_WARN("[DeviceManager] : %s", messageText); break;
            case nvrhi::MessageSeverity::Error:   LOG_ERROR("[DeviceManager] : %s", messageText); break;
            case nvrhi::MessageSeverity::Fatal:   LOG_CRITICAL("[DeviceManager] : %s", messageText); break;
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // Modules
    //////////////////////////////////////////////////////////////////////////

    namespace Modules {

        bool LoadModule(StringView filePath)
        {
            CORE_PROFILE_FUNCTION();

            if (!FileSystem::Exists(filePath))
            {
                LOG_ERROR("LoadModule failed: File %.*s does not exist.", (int)filePath.size(), filePath.data());
                return false;
            }

            auto& c = GetAppContext();

            ModuleHandle handle = hashValue(filePath);
            if (c.modules.find(handle) != c.modules.end())
            {
                LOG_WARN("Module %.*s has already been loaded.", (int)filePath.size(), filePath.data());
                return false;
            }

            ModuleData* newModule = new ModuleData(filePath);

            if (newModule->lib.IsLoaded())
            {
                auto func = newModule->lib.GetFunction<void()>("OnModuleLoaded");
                if (func)
                {
                    func();

                    // OnModuleLoaded may have loaded this file again
                    if (c.modules.find(handle) != c.modules.end())
                        delete newModule;
                    else
                        c.modules[handle] = newModule;
                    return true;
                }
            }

            LOG_ERROR("LoadModule failed: OnModuleLoaded function not found in module %s.", newModule->name.c_str());
            delete newModule;
            return false;
        }

        bool IsModuleLoaded(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            if (c.modules.find(handle) != c.modules.end())
                return true;

            return false;
        }

        void ShutdownModule(ModuleData& moduleData)
        {
            if (moduleData.shutDown)
                return;
            moduleData.shutDown = true;

            moduleData.shuttingDown = true;
            if (auto func = moduleData.lib.GetFunction<void()>("OnModuleShutdown"))
                func();
            else
                LOG_WARN("Module %s does not define an OnModuleShutdown function.", moduleData.name.c_str());
            moduleData.shuttingDown = false;
        }

        bool UnloadModule(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            auto it = c.modules.find(handle);
            if (it == c.modules.end())
            {
                LOG_ERROR("UnloadModule failed: Module with handle %llu not found.", (unsigned long long)handle);
                return false;
            }

            ModuleData* moduleData = it->second;

            // its code is running, so it can not be unloaded now
            if (moduleData->shuttingDown)
            {
                LOG_ERROR("UnloadModule failed: Module %s is shutting down.", moduleData->name.c_str());
                return false;
            }

            ShutdownModule(*moduleData);

            // shutdown may have changed the map, so the iterator is not reused
            c.modules.erase(handle);
            delete moduleData;

            return true;
        }

        ModuleData* GetModuleData(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            auto it = c.modules.find(handle);
            if (it != c.modules.end())
                return it->second;

            LOG_ERROR("Module with handle %llu not found.", (unsigned long long)handle);
            return nullptr;
        }
    }

       
    //////////////////////////////////////////////////////////////////////////
    // Window
    //////////////////////////////////////////////////////////////////////////

    static Math::float2 ApplyDeadZone(Math::float2 v, float deadZone)
    {
        v *= Math::max(Math::length(v) - deadZone, 0.0f) / (1.f - deadZone);
        return Math::clamp(v, Math::float2(-1.0f), Math::float2(1.0f));
    }

    void Window::UpdateEvent()
    {
        CORE_PROFILE_FUNCTION();

#ifdef ENABLE_WINDOW_EVENTS
        if (desc.setJoystickCallback)
        {
            for (JoystickCode id = Joystick::Joystick0; id < Joystick::Count; id++)
            {
                GamepadState state;
                if (!GetGamepadState(id, state))
                    continue;

                for (GamepadCode button = GamepadButton::A; button < GamepadButton::Count; button++)
                {
                    bool down = state.buttons[button];

                    bool pressed = down && !inputData.gamepadEventButtonDownPrevFrame[id][button];
                    inputData.gamepadEventButtonDownPrevFrame[id][button] = down;
                    if (pressed)
                    {
                        GamepadButtonPressedEvent event(id, button);
                        eventCallback(event, eventUserData);
                    }

                    bool released = !down && !inputData.gamepadEventButtonUpPrevFrame[id][button];
                    inputData.gamepadEventButtonUpPrevFrame[id][button] = !down;
                    if (released)
                    {
                        GamepadButtonReleasedEvent event(id, button);
                        eventCallback(event, eventUserData);
                    }
                }

                auto sendAxis = [this, id](GamepadAxisCode axis, Math::float2 value) {

                    value = ApplyDeadZone(value, inputData.deadZoon);
                    if (Math::length(value) > 0)
                    {
                        GamepadAxisMovedEvent event(id, axis, value.x, value.y);
                        eventCallback(event, eventUserData);
                    }
                    };

                sendAxis(GamepadAxis::Left, state.leftStick);
                sendAxis(GamepadAxis::Right, state.rightStick);
            }
        }
#endif // ENABLE_WINDOW_EVENTS

        {
            CORE_PROFILE_SCOPE("PollWindowEvents");
            BUILTIN_PROFILE_CPU("Poll Events");

            PollWindowEvents();
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // Input
    //////////////////////////////////////////////////////////////////////////

    bool Input::IsKeyUp(const KeyCode key) { return !IsKeyDown(key); }

    bool Input::IsKeyPressed(const KeyCode key)
    {
        auto& w = GetAppContext().mainWindow;
        bool down = IsKeyDown(key);
        bool pressed = down && !w.inputData.keyDownPrevFrame[key];
        w.inputData.keyDownPrevFrame[key] = down;

        return pressed;
    }

    bool Input::IsKeyReleased(const KeyCode key)
    {
        auto& w = GetAppContext().mainWindow;
        bool up = !IsKeyDown(key);
        bool released = up && !w.inputData.keyUpPrevFrame[key];
        w.inputData.keyUpPrevFrame[key] = up;

        return released;
    }

    bool Input::IsMouseButtonUp(const MouseCode button) { return !IsMouseButtonDown(button); }

    bool Input::IsMouseButtonPressed(const MouseCode button)
    {
        auto& w = GetAppContext().mainWindow;
        bool down = IsMouseButtonDown(button);
        bool pressed = down && !w.inputData.mouseButtonDownPrevFrame[button];
        w.inputData.mouseButtonDownPrevFrame[button] = down;

        return pressed;
    }

    bool Input::IsMouseButtonReleased(const MouseCode button)
    {
        auto& w = GetAppContext().mainWindow;
        bool up = !IsMouseButtonDown(button);
        bool released = up && !w.inputData.mouseButtonUpPrevFrame[button];
        w.inputData.mouseButtonUpPrevFrame[button] = up;

        return released;
    }

    float Input::GetMouseX() { return GetMousePosition().first; }
    float Input::GetMouseY() { return GetMousePosition().second; }

    bool Input::IsGamepadButtonDown(JoystickCode id, GamepadCode code)
    {
        GamepadState state;
        return GetGamepadState(id, state) && state.buttons[code];
    }

    bool Input::IsGamepadButtonUp(JoystickCode id, GamepadCode code)
    {
        GamepadState state;
        return GetGamepadState(id, state) && !state.buttons[code];
    }

    bool Input::IsGamepadButtonPressed(JoystickCode id, GamepadCode code)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return false;

        auto& w = GetAppContext().mainWindow;
        bool down = state.buttons[code];
        bool pressed = down && !w.inputData.gamepadButtonDownPrevFrame[id][code];
        w.inputData.gamepadButtonDownPrevFrame[id][code] = down;

        return pressed;
    }

    bool Input::IsGamepadButtonReleased(JoystickCode id, GamepadCode code)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return false;

        auto& w = GetAppContext().mainWindow;
        bool up = !state.buttons[code];
        bool released = up && !w.inputData.gamepadButtonUpPrevFrame[id][code];
        w.inputData.gamepadButtonUpPrevFrame[id][code] = up;

        return released;
    }

    Pair<float, float> Input::GetGamepadLeftAxis(JoystickCode code)
    {
        GamepadState state;
        if (!GetGamepadState(code, state))
            return { 0.0f, 0.0f };

        Math::float2 v = ApplyDeadZone(state.leftStick, GetAppContext().mainWindow.inputData.deadZoon);
        return { v.x, v.y };
    }

    Pair<float, float> Input::GetGamepadRightAxis(JoystickCode code)
    {
        GamepadState state;
        if (!GetGamepadState(code, state))
            return { 0.0f, 0.0f };

        Math::float2 v = ApplyDeadZone(state.rightStick, GetAppContext().mainWindow.inputData.deadZoon);
        return { v.x, v.y };
    }

    void Input::SetDeadZoon(float value)
    {
        auto& w = GetAppContext().mainWindow;
        w.inputData.deadZoon = value;
    }

    Cursor::Mode Input::GetCursorMode()
    {
        auto& w = GetAppContext().mainWindow;
        return w.inputData.cursor.CursorMode;
    }

    void Input::BlockEventsUntilNextFrame()
    {
        GetAppContext().blockingEventsUntilNextFrame = true;
    }

    bool Input::IsEventsBlocked()
    {
        return GetAppContext().blockingEventsUntilNextFrame;
    }

    //////////////////////////////////////////////////////////////////////////
    // Image
    //////////////////////////////////////////////////////////////////////////

#ifdef CORE_ENABLE_IMAGE_API

    Image::Image(const std::filesystem::path& filename, int desiredChannels, bool flipVertically)
    {
        bool isHDR = filename.extension() == ".hdr";

        stbi_set_flip_vertically_on_load(flipVertically);

        if (isHDR)
        {
            if (width != height * 2)
            {
                LOG_ERROR("%s is not an equirectangular image!", filename.string().c_str());
                return;
            }

            data = (uint8_t*)stbi_loadf(filename.string().c_str(), &width, &height, &channels, 0);
        }
        else
        {
            data = stbi_load(filename.string().c_str(), &width, &height, &channels, desiredChannels);
        }

        if (!data)
        {
            LOG_ERROR("Failed to load image: %s", stbi_failure_reason());
        }
    }

    Image::Image(Buffer buffer, int desiredChannels, bool flipVertically)
    {
        stbi_set_flip_vertically_on_load(flipVertically);
        data = stbi_load_from_memory(buffer.data, (int)buffer.size, &width, &height, &channels, desiredChannels);

        if (!data)
        {
            LOG_ERROR("Failed to load image: %s", stbi_failure_reason());
        }
    }

    Image::Image(int pWidth, int pHeight, int pChannels, uint8_t* pData)
        : width(pWidth)
        , height(pHeight)
        , channels(pChannels)
        , data(pData)
    {
    }

    Image::~Image()
    {
        if (data)
        {
            stbi_image_free(data);
        }
    }

    Image::Image(Image&& other) noexcept
        : data(other.data)
        , width(other.width)
        , height(other.height)
        , channels(other.channels)
    {
        other.data = nullptr;
    }

    Image& Image::operator=(Image&& other) noexcept
    {
        if (this != &other)
        {
            if (data)
            {
                stbi_image_free(data);
            }
            data = other.data;
            width = other.width;
            height = other.height;
            channels = other.channels;
            other.data = nullptr;
        }
        return *this;
    }

    bool Image::GetImageInfo(const std::filesystem::path& filePath, int& outWidth, int& outHeight, int& outChannels)
    {
        return stbi_info(filePath.string().c_str(), &outWidth, &outHeight, &outChannels);
    }

    bool Image::SaveAsPNG(const std::filesystem::path& filePath, int width, int height, int channels, const void* data, int strideInBytes)
    {
        if (!data) return false;
        return stbi_write_png(filePath.string().c_str(), width, height, channels, data, strideInBytes);
    }

    bool Image::SaveAsJPG(const std::filesystem::path& filePath, int width, int height, int channels, const void* data, int quality)
    {
        if (!data) return false;
        return stbi_write_jpg(filePath.string().c_str(), width, height, channels, data, quality);
    }

    bool Image::SaveAsBMP(const std::filesystem::path& filePath, int width, int height, int channels, const void* data)
    {
        if (!data) return false;
        return stbi_write_bmp(filePath.string().c_str(), width, height, channels, data);
    }

    void Image::SetData(uint8_t* pData)
    {
        if (data)
        {
            stbi_image_free(data);
        }
        data = pData;
    }

    uint8_t* Image::ExtractData()
    {
        uint8_t* extracted = data;
        data = nullptr;
        return extracted;
    }

#endif

    //////////////////////////////////////////////////////////////////////////
    // Profiler
    //////////////////////////////////////////////////////////////////////////

    namespace Profiler {
   
        static int BeginCPURecord(StringView name)
        {
            auto& ctx = GetAppContext();

            const int index = ctx.cpuProfilerIndex;

            if (index >= (int)ctx.cpuProfilerRecords.size())
                ctx.cpuProfilerRecords.resize(ctx.cpuProfilerRecords.size() * 2);

            auto& record = ctx.cpuProfilerRecords[index];
            ctx.cpuProfilerIndex++;
            record.name = name;
            record.depth = ctx.cpuProfilerDepth;

            ctx.cpuProfilerDepth++;
            return index;
        }

        static void EndCPURecord(int index, float start)
        {
            auto& ctx = GetAppContext();
            auto& record = ctx.cpuProfilerRecords[index];
            record.delta = (float)Application::GetTime() - start;
            record.lastWrite = (float)Application::GetTime();

            ctx.cpuProfilerDepth--;
        }

        static int BeginGPURecord(nvrhi::Device* device, nvrhi::CommandList* commandList, StringView name)
        {
            auto& ctx = GetAppContext();

            const int index = (int)ctx.gpuProfilerIndex;

            if (index >= (int)ctx.gpuProfilerRecords.size())
                ctx.gpuProfilerRecords.resize(ctx.gpuProfilerRecords.size() * 2);

            auto& record = ctx.gpuProfilerRecords[index];
            ctx.gpuProfilerIndex++;
            record.name = name;

            if (!record.tq[0])
            {
                for (int i = 0; i < 2; i++)
                    record.tq[i] = nvrhi::createTimerQuery(device);
            }

            nvrhi::beginTimerQuery(commandList, record.tq[record.tqIndex]);

            record.depth = ctx.gpuProfilerDepth;
            ctx.gpuProfilerDepth++;
            return index;
        }

        static void EndGPURecord(nvrhi::Device* device, nvrhi::CommandList* commandList, int index)
        {
            auto& ctx = GetAppContext();

            auto& record = ctx.gpuProfilerRecords[index];
            nvrhi::endTimerQuery(commandList, record.tq[record.tqIndex]);

            uint32_t prevIndex = 1 - record.tqIndex;
            if (nvrhi::pollTimerQuery(device, record.tq[prevIndex]))
            {
                record.delta = nvrhi::getTimerQueryTime(device, record.tq[prevIndex]) * 1000.0f;
                nvrhi::resetTimerQuery(device, record.tq[prevIndex]);
            }
            record.tqIndex = prevIndex;
            record.lastWrite = (float)Application::GetTime();

            ctx.gpuProfilerDepth--;
        }

        CPUScope::CPUScope(StringView pName)
            : name(pName)
            , start((float)Application::GetTime())
        {
            index = BeginCPURecord(name);
        }

        CPUScope::~CPUScope() { EndCPURecord(index, start); }

        GPUScope::GPUScope(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName)
            : device(pDevice)
            , commandList(pCommandList)
            , name(pName)
        {
            index = BeginGPURecord(device, commandList, name);
        }

        GPUScope::~GPUScope() { EndGPURecord(device, commandList, index); }

        void BeginFrame()
        {
            auto& ctx = GetAppContext();

            ctx.cpuProfilerRecordCount = ctx.cpuProfilerIndex;
            ctx.cpuProfilerIndex = 0;
            ctx.cpuProfilerDepth = 0;
            
            ctx.gpuProfilerRecordCount = ctx.gpuProfilerIndex;
            ctx.gpuProfilerIndex = 0;
            ctx.gpuProfilerDepth = 0;

            BUILTIN_PROFILE_CPU_BEGIN("Core Loop");
        }

        void EndFrame()
        {
            BUILTIN_PROFILE_CPU_END();

            auto& ctx = Core::GetAppContext();

            ctx.frameTimeSum += ctx.frameTimestamp;
            ctx.numberOfAccumulatedFrames += 1;

            for (size_t i = 0; i < ctx.cpuProfilerRecordCount; i++)
            {
                auto& p = ctx.cpuProfilerRecords[i];

                p.timeSum += p.delta;
                if (ctx.frameTimeSum > ctx.averageTimeUpdateInterval && ctx.numberOfAccumulatedFrames > 0)
                {
                    p.time = (p.timeSum / ctx.numberOfAccumulatedFrames) * 1000;
                    p.timeSum = 0.0f;
                }
            }

            for (size_t i = 0; i < ctx.gpuProfilerRecordCount; i++)
            {
                auto& p = ctx.gpuProfilerRecords[i];

                p.timeSum += p.delta;
                if (ctx.frameTimeSum > ctx.averageTimeUpdateInterval && ctx.numberOfAccumulatedFrames > 0)
                {
                    p.time = p.timeSum / ctx.numberOfAccumulatedFrames;
                    p.timeSum = 0.0f;
                }
            }

            if (ctx.frameTimeSum > ctx.averageTimeUpdateInterval && ctx.numberOfAccumulatedFrames > 0)
            {
                ctx.averageFrameTime = (ctx.frameTimeSum / ctx.numberOfAccumulatedFrames);
                ctx.appStats.CPUMainTime = ctx.averageFrameTime * 1000;
                ctx.appStats.FPS = (ctx.averageFrameTime > 0.0f) ? int(1.0f / ctx.averageFrameTime) : 0;

                ctx.numberOfAccumulatedFrames = 0;
                ctx.frameTimeSum = 0.0f;
            }
        }

        void CPUBegin(StringView pName)
        {
            CPUMarker marker;
            marker.start = (float)Application::GetTime();
            marker.index = BeginCPURecord(pName);
            GetAppContext().cpuProfilerStack.push(marker);
        }

        void CPUEnd()
        {
            auto& stack = GetAppContext().cpuProfilerStack;
            const CPUMarker marker = stack.top();
            stack.pop();
            EndCPURecord(marker.index, marker.start);
        }

        void GPUBegin(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName)
        {
            GPUMarker marker;
            marker.device = pDevice;
            marker.commandList = pCommandList;
            marker.index = BeginGPURecord(pDevice, pCommandList, pName);
            GetAppContext().gpuProfilerStack.push(marker);
        }

        void GPUEnd()
        {
            auto& stack = GetAppContext().gpuProfilerStack;
            const GPUMarker marker = stack.top();
            stack.pop();
            EndGPURecord(marker.device, marker.commandList, marker.index);
        }
    }

    namespace FileSystem {

        // stops links that point back into their own tree
        constexpr uint32 c_MaxDirectoryDepth = 128;

        static void AppendText(Array<char>& out, StringView text)
        {
            for (char c : text)
                out.push_back(c);
        }

        static bool DeleteTree(StringView path)
        {
            PathType type = GetPathType(path);
            if (type == PathType_Directory)
            {
                Array<String> names;
                if (!ListDirectory(path, names))
                    return false;

                for (const String& name : names)
                {
                    String child = pathJoin(path, name);
                    if (!DeleteTree(child))
                        return false;
                }
            }

            return RemovePath(path);
        }

        static bool CopyTree(StringView from, StringView to, CopyMode mode, uint32 depth)
        {
            if (IsDirectory(from))
            {
                Array<String> names;
                if (depth >= c_MaxDirectoryDepth || !MakeDirectory(to) || !ListDirectory(from, names))
                    return false;

                for (const String& name : names)
                {
                    String source = pathJoin(from, name);
                    String destination = pathJoin(to, name);
                    if (!CopyTree(source, destination, mode, depth + 1))
                        return false;
                }

                return true;
            }

            if (mode == CopyMode_Skip && Exists(to))
                return true;

            return CopySingleFile(from, to, mode == CopyMode_Overwrite);
        }

        bool CreateDirectories(StringView path)
        {
            if (path.empty())
                return false;

            if (IsDirectory(path))
                return true;

            StringView parent = pathParent(path);
            if (!parent.empty() && parent.size() < path.size() && !CreateDirectories(parent))
                return false;

            return MakeDirectory(path);
        }

        bool Delete(StringView path)
        {
            if (GetPathType(path) == PathType_None)
            {
                LOG_ERROR("File or directory %.*s does not exist", (int)path.size(), path.data());
                return false;
            }

            if (!DeleteTree(path))
            {
                LOG_ERROR("Failed to delete %.*s, error %u", (int)path.size(), path.data(), LastError());
                return false;
            }

            return true;
        }

        bool Copy(StringView from, StringView to, CopyMode mode)
        {
            bool fromDirectory = IsDirectory(from);
            bool intoItself = fromDirectory && to.starts_with(from) && (to.size() == from.size() || isPathSeparator(to[from.size()]));
            if (intoItself || !Exists(from))
            {
                LOG_ERROR("Cannot copy %.*s to %.*s", (int)from.size(), from.data(), (int)to.size(), to.data());
                return false;
            }

            String destination(to);
            if (!fromDirectory && IsDirectory(to))
                destination = pathJoin(to, pathFileName(from));

            if (!CopyTree(from, destination, mode, 0))
            {
                LOG_ERROR("Failed to copy %.*s to %s, error %u", (int)from.size(), from.data(), destination.c_str(), LastError());
                return false;
            }

            return true;
        }

        bool ReadBinaryFile(StringView path, Array<uint8>& data)
        {
            data.clear();

            void* file = OpenForRead(path);
            if (!file)
            {
                LOG_ERROR("Unable to open input file %.*s", (int)path.size(), path.data());
                return false;
            }

            uint64 size = 0;
            bool result = GetOpenFileSize(file, size);
            if (result)
            {
                data.resize((size_t)size);
                result = ReadFromFile(file, data.data(), data.size());
            }
            CloseFile(file);

            if (!result)
            {
                LOG_ERROR("Failed to read file %.*s, error %u", (int)path.size(), path.data(), LastError());
                data.clear();
            }

            return result;
        }

        bool ReadBinaryFile(StringView path, Buffer buffer)
        {
            void* file = OpenForRead(path);
            if (!file)
            {
                LOG_ERROR("Unable to open input file %.*s", (int)path.size(), path.data());
                return false;
            }

            uint64 size = 0;
            bool result = GetOpenFileSize(file, size);
            if (result && buffer.size < size)
            {
                LOG_ERROR("Provided buffer is too small. Required size: %llu", (unsigned long long)size);
                result = false;
            }
            else if (result)
            {
                result = ReadFromFile(file, buffer.data, (size_t)size);
            }
            CloseFile(file);

            return result;
        }

        bool ReadTextFile(StringView path, String& text)
        {
            text = String();

            Array<uint8> data;
            if (!ReadBinaryFile(path, data))
                return false;

            size_t size = data.size();
#ifdef CORE_PLATFORM_WINDOWS
            // line endings become "\n"
            size = 0;
            for (size_t i = 0; i < data.size(); i++)
            {
                if (data[i] == '\r' && i + 1 < data.size() && data[i + 1] == '\n')
                    continue;
                data[size++] = data[i];
            }
#endif
            text = String((const char*)data.data(), size);
            return true;
        }

        bool WriteBinaryFile(StringView path, const void* data, size_t size)
        {
            void* file = OpenForWrite(path);
            if (!file)
            {
                LOG_ERROR("Could not open output file: %.*s", (int)path.size(), path.data());
                return false;
            }

            bool result = WriteToFile(file, data, size);
            CloseFile(file);

            if (!result)
                LOG_ERROR("Failed to write file %.*s, error %u", (int)path.size(), path.data(), LastError());

            return result;
        }

        bool ConvertBinaryToHeader(StringView inputPath, StringView outputPath, StringView arrayName)
        {
            Array<uint8> data;
            if (!ReadBinaryFile(inputPath, data))
                return false;

            Array<char> out;
            auto Line = [&out](StringView first, StringView second, StringView third)
            {
                AppendText(out, first);
                AppendText(out, second);
                AppendText(out, third);
                AppendText(out, c_NewLine);
            };

            Line("#ifndef ", arrayName, "_H");
            Line("#define ", arrayName, "_H");
            Line("", "", "");
            Line("unsigned char ", arrayName, "[] = {");

            for (size_t i = 0; i < data.size(); i++)
            {
                String value = formatString("0x%02x", data[i]);
                AppendText(out, value);

                if (i != data.size() - 1)
                    AppendText(out, ", ");

                if ((i + 1) % 12 == 0) // 12 bytes per line
                    AppendText(out, c_NewLine);
            }

            Line("", "", "");
            Line("};", "", "");
            Line("", "", "");
            Line("#endif //", arrayName, "_H");

            return WriteBinaryFile(outputPath, out.data(), out.size());
        }

        bool GenerateFileWithReplacements(StringView input, StringView output, std::initializer_list<Pair<StringView, StringView>> replacements)
        {
            Array<uint8> data;
            if (!ReadBinaryFile(input, data))
                return false;

            Array<char> content;
            StringView source((const char*)data.data(), data.size());
            AppendText(content, source);

            for (const Pair<StringView, StringView>& replacement : replacements)
            {
                StringView oldText = replacement.first;
                if (oldText.empty())
                    continue;

                Array<char> replaced;
                StringView view(content.data(), content.size());
                size_t pos = 0;
                for (size_t found = view.find(oldText); found != StringView::npos; found = view.find(oldText, pos))
                {
                    AppendText(replaced, view.substr(pos, found - pos));
                    AppendText(replaced, replacement.second);
                    pos = found + oldText.size();
                }
                AppendText(replaced, view.substr(pos));
                content = move(replaced);
            }

            return WriteBinaryFile(output, content.data(), content.size());
        }

#ifdef CORE_ENABLE_ZIP_API
        bool ExtractZip(const std::filesystem::path& zipPath, const std::filesystem::path& outputDir)
        {
            mz_zip_archive zip;
            memset(&zip, 0, sizeof(zip));

            auto pathStr = zipPath.string();
            if (!mz_zip_reader_init_file(&zip, pathStr.c_str(), 0))
                return false;

            int fileCount = (int)mz_zip_reader_get_num_files(&zip);
            for (int i = 0; i < fileCount; i++)
            {
                mz_zip_archive_file_stat file_stat;
                if (!mz_zip_reader_file_stat(&zip, i, &file_stat))
                    continue;

                std::filesystem::path destPath = outputDir / file_stat.m_filename;

                if (file_stat.m_is_directory)
                {
                    std::filesystem::create_directories(destPath);
                }
                else
                {
                    std::filesystem::create_directories(destPath.parent_path());
                    mz_zip_reader_extract_to_file(&zip, i, destPath.string().c_str(), 0);
                }
            }

            mz_zip_reader_end(&zip);
            return true;
        }
#endif
    }

#ifdef CORE_ENABLE_FILE_DIALOG_API
    namespace FileDialog {

        static nfdwindowhandle_t GetNDFWindowHandle()
        {
#ifdef CORE_PLATFORM_WINDOWS
            return { NFD_WINDOW_HANDLE_TYPE_WINDOWS, Core::Application::GetWindow().GetNativeHandle() };
#elif CORE_PLATFORM_LINUX
            return { NFD_WINDOW_HANDLE_TYPE_X11, Core::Application::GetWindow().GetNativeHandle() };
#endif 
        }

        std::filesystem::path OpenFile(std::initializer_list<std::pair<std::string_view, std::string_view>> filters)
        {
            std::array<nfdfilteritem_t, 32> nfdFilters;
            CORE_ASSERT(filters.size() < nfdFilters.size());

            uint32_t filterCount = 0;
            for (const auto& filter : filters)
                nfdFilters[filterCount++] = { filter.first.data(), filter.second.data() };

            NFD::Guard nfdGuard;
            NFD::UniquePath outPath;

            nfdresult_t result = NFD::OpenDialog(outPath, nfdFilters.data(), filterCount, nullptr, GetNDFWindowHandle());
            if (result == NFD_OKAY)        return outPath.get();
            else if (result == NFD_CANCEL) return {};
            else LOG_ERROR("Error: %s", NFD::GetError());
            return {};
        }

        std::filesystem::path SaveFile(std::initializer_list<std::pair<std::string_view, std::string_view>> filters)
        {
            std::array<nfdfilteritem_t, 32> nfdFilters;
            CORE_ASSERT(filters.size() < nfdFilters.size());

            uint32_t filterCount = 0;
            for (const auto& filter : filters)
                nfdFilters[filterCount++] = { filter.first.data(), filter.second.data() };

            NFD::Guard nfdGuard;
            NFD::UniquePath outPath;

            nfdresult_t result = NFD::SaveDialog(outPath, nfdFilters.data(), filterCount, nullptr, nullptr, GetNDFWindowHandle());
            if (result == NFD_OKAY)        return outPath.get();
            else if (result == NFD_CANCEL) return {};

            LOG_ERROR("Error: %s", NFD::GetError());

            return {};
        }

        std::filesystem::path SelectFolder()
        {
            NFD::Guard nfdGuard;
            NFD::UniquePath outPath;

            nfdresult_t result = NFD::PickFolder(outPath, nullptr, GetNDFWindowHandle());
            if (result == NFD_OKAY)        return outPath.get();
            else if (result == NFD_CANCEL) return {};

            LOG_ERROR("Error: %s", NFD::GetError());

            return {};
        }
    }
#endif
}
