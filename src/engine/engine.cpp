#include <engine/engine.h>

#ifdef ENABLE_IMAGE_API
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8
#include "stb_image.h"
#include "stb_image_write.h"
#endif

#if defined(PLATFORM_WINDOWS)

#include <windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

#endif
#if defined(PLATFORM_LINUX)
#  include <unistd.h>
#  include <time.h>
#endif

#if defined(PLATFORM_WINDOWS) && FORCE_DISCRETE_GPU
extern "C"
{
    // Declaring this symbol makes the OS run the app on the discrete GPU on NVIDIA Optimus laptops by default
    __declspec(dllexport) DWORD NvOptimusEnablement = 1;
    // Same as above, for laptops with AMD GPUs
    __declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace Core {

    //////////////////////////////////////////////////////////////////////////
    // Log
    //////////////////////////////////////////////////////////////////////////

#if LOG_LEVEL > 0

    static void* s_File = nullptr;
    static Mutex s_Mutex;
    static char s_ClientName[64] = {};

#ifdef PLATFORM_WINDOWS
    constexpr const char* c_NewLine = "\r\n";
#else
    constexpr const char* c_NewLine = "\n";
#endif

    static void Write(const char* name, int level, const char* s)
    {
        static const char* levels[] = { "trace", "info", "warning", "error", "critical" };
        static const char* colors[] = { "\033[37m", "\033[32m", "\033[33m\033[1m", "\033[31m\033[1m", "\033[1m\033[41m" };

#ifdef PLATFORM_WINDOWS
        ArenaScope scratch(ScratchBegin());

        SYSTEMTIME now;
        GetLocalTime(&now);
        StringView time = PushFormat(scratch, "%02u:%02u:%02u", now.wHour, now.wMinute, now.wSecond);
#else
        ArenaScope scratch(ScratchBegin());

        time_t seconds = ::time(nullptr);
        tm now = {};
        localtime_r(&seconds, &now);
        StringView time = PushFormat(scratch, "%02d:%02d:%02d", now.tm_hour, now.tm_min, now.tm_sec);
#endif

        StringView console = PushFormat(scratch, "%s[%s] %s: %s\033[0m%s", colors[level], time.data, name, s, c_NewLine);
        StringView line = PushFormat(scratch, "[%s] [%s] %s: %s%s", time.data, levels[level], name, s, c_NewLine);

        LockGuard lock(s_Mutex);

        void* output = FileSystem::StandardOutput();
        if (output)
            FileSystem::WriteToFile(output, console.data, console.size);

        if (s_File)
            FileSystem::WriteToFile(s_File, line.data, line.size);
    }

    void Log::Init(StringView client)
    {
#ifdef PLATFORM_WINDOWS
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode;
        if (GetConsoleMode(h, &mode))
            SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
        s_File = FileSystem::OpenForWrite(client);
        const StringView stem = PathStem(client);
        const size_t capacity = sizeof(s_ClientName) - 1;
        const size_t length = stem.size < capacity ? stem.size : capacity;
        memcpy(s_ClientName, stem.data, length);
        s_ClientName[length] = 0;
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

    static void RemoveLayer(LayerStack& stack, Layer* layer)
    {
        for (size_t i = 0; i < stack.layers.count; i++)
        {
            if (stack.layers[i] != layer)
                continue;

            ArenaArrayRemove(stack.layers, i);
            if (i < stack.layerInsertIndex)
                stack.layerInsertIndex--;
            return;
        }
    }

    static void ClearLayers(LayerStack& stack)
    {
        // read the first one every time, OnDetach may pop other layers
        while (stack.layers.count)
        {
            Layer* layer = stack.layers[0];
            layer->OnDetach();
            RemoveLayer(stack, layer);
            delete layer;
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

        void PushLayer(Layer* layer)
        {
            ASSERT(layer);

            LayerStack& stack = GetAppContext().layerStack;
            ArenaArrayInsert(stack.layers, stack.layerInsertIndex, layer);
            stack.layerInsertIndex++;
            layer->OnAttach();
        }

        void PushOverlay(Layer* overlay)
        {
            ASSERT(overlay);

            LayerStack& stack = GetAppContext().layerStack;
            ArenaArrayInsert(stack.layers, stack.layers.count, overlay);
            overlay->OnAttach();
        }

        void PopLayer(Layer* layer)
        {
            ASSERT(layer);

            LayerStack& stack = GetAppContext().layerStack;
            for (size_t i = 0; i < stack.layerInsertIndex; i++)
            {
                if (stack.layers[i] == layer)
                {
                    layer->OnDetach();
                    RemoveLayer(stack, layer);
                    return;
                }
            }
        }

        void PopOverlay(Layer* overlay)
        {
            ASSERT(overlay);

            LayerStack& stack = GetAppContext().layerStack;
            for (size_t i = stack.layerInsertIndex; i < stack.layers.count; i++)
            {
                if (stack.layers[i] == overlay)
                {
                    overlay->OnDetach();
                    RemoveLayer(stack, overlay);
                    return;
                }
            }
        }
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
    void OnEvent(const Event& event, void* userData)
    {
        CORE_PROFILE_FUNCTION();

        if (event.type == EventType_WindowClose)
        {
            Application::Shutdown();
            return;
        }

        auto& c = GetAppContext();
        for (size_t i = c.layerStack.layers.count; i > 0; i--)
        {
            if (c.layerStack.layers[i - 1]->OnEvent(event))
                break;
        }
    }
#endif // ENABLE_WINDOW_EVENTS

    void RunApplication(ApplicationContext& context)
    {
        CORE_PROFILE_FUNCTION();

#ifdef PLATFORM_WINDOWS
        struct TimePeriod 
        { 
            TimePeriod() { timeBeginPeriod(1); } 
            ~TimePeriod() { timeEndPeriod(1); }

        } timePeriod;
#endif
        
        double nextFrameTime = Application::GetTime();

        while (context.running)
        {
            CORE_PROFILE_FRAME();
            CORE_PROFILE_SCOPE("Core Loop");

            ArenaClear(context.frameArena);
            Profiler::BeginFrame();

            double time = Application::GetTime();
            Timestep timestep = (float)time - context.lastFrameTime;
            context.lastFrameTime = (float)time;
            context.frameTimestamp = timestep;

            context.blockingEventsUntilNextFrame = false;
            bool headlessDevice = context.applicationDesc.deviceDesc.headlessDevice;
            bool minimized = context.windows.count != 0;
            bool focused = context.windows.count == 0;
            for (Window* window : context.windows)
            {
                if (!IsWindowMinimized(*window))
                    minimized = false;
                if (IsWindowFocused(*window))
                    focused = true;
            }
            bool paused = (context.applicationDesc.pauseOnMinimize && minimized) || (context.applicationDesc.pauseOnFocusLoss && !focused);

            {
                CORE_PROFILE_SCOPE("Frame Work");
                BUILTIN_PROFILE_CPU("Frame Work");

                {
                    CORE_PROFILE_SCOPE_NC("ExecuteMainThreadQueue", 0xAA0000);

                    // jobs queued while these run wait for the next frame
                    size_t count = 0;
                    {
                        LockGuard lock(context.mainThreadQueueMutex);
                        const size_t queued = context.mainThreadQueue.count;
                        count = queued < context.mainThreadMaxJobsPerFrame ? queued : context.mainThreadMaxJobsPerFrame;
                    }

                    for (size_t i = 0; i < count; i++)
                    {
                        Jops::MainThreadJob job;
                        {
                            LockGuard lock(context.mainThreadQueueMutex);
                            if (!QueuePop(context.mainThreadQueue, job))
                                break;
                        }
                        // without the lock, so the job can submit more
                        job.function(job.userData);
                    }
                }

                if (!paused)
                {
                    for (Window* window : context.windows)
                    {
                        SwapChain* sc = window->swapChain;
                        if (!sc || IsWindowMinimized(*window))
                            continue;

                        UpdateSwapChainSize(*sc);
                        if (BeginFrame(*sc))
                            window->framebuffer = GetCurrentFramebuffer(*sc);
                    }

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnBegin");
                        BUILTIN_PROFILE_CPU("OnBegin");

                        for (size_t i = 0; i < context.layerStack.layers.count; i++)
                            context.layerStack.layers[i]->OnBegin(timestep);
                    }

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnUpdate");
                        BUILTIN_PROFILE_CPU("OnUpdate");

                        for (size_t i = 0; i < context.layerStack.layers.count; i++)
                            context.layerStack.layers[i]->OnUpdate(timestep);
                    }

                    {
                        CORE_PROFILE_SCOPE("LayerStack OnEnd");
                        BUILTIN_PROFILE_CPU("OnEnd");

                        for (size_t i = 0; i < context.layerStack.layers.count; i++)
                            context.layerStack.layers[i]->OnEnd(timestep);
                    }

                    {
                        BUILTIN_PROFILE_CPU("Present");

                        // Present and resizing change the back buffers
                        for (Window* window : context.windows)
                        {
                            if (!window->framebuffer)
                                continue;

                            window->framebuffer = nullptr;
                            Present(*window->swapChain);
                        }
                    }
                }
                else
                {
                    OS::SleepSeconds(0.01);
                }

                if (!headlessDevice)
                    UpdateWindowEvents(context.mainWindow);
            }

            if (!paused && context.applicationDesc.frameRateLimit > 0)
            {
                CORE_PROFILE_SCOPE_NC("Frame Sleep", 0x00FF00);
                BUILTIN_PROFILE_CPU("Frame Sleep");

                double targetDt = 1.0 / (double)context.applicationDesc.frameRateLimit;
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

    bool Random::Bool() { return PCG32Next(&GetGenerator()) >> 31; }
    int Random::Int() { return (int)PCG32Next(&GetGenerator()); }

    int Random::Int(int min, int max)
    {
        uint32 offset = Uint(0, (uint32)max - (uint32)min);
        return (int)((uint32)min + offset);
    }

    uint32 Random::Uint() { return PCG32Next(&GetGenerator()); }

    uint32 Random::Uint(uint32 min, uint32 max)
    {
        uint32 bound = max - min + 1; // 0 for the full range
        PCG32& generator = GetGenerator();
        return bound ? min + PCG32Next(&generator, bound) : PCG32Next(&generator);
    }

    uint64 Random::Uint64()
    {
        PCG32& generator = GetGenerator();
        uint64 high = PCG32Next(&generator);
        uint64 low = PCG32Next(&generator);
        return (high << 32) | low;
    }

    float Random::Float() { return (PCG32Next(&GetGenerator()) >> 8) * 0x1p-24f; }
    float Random::Float(float min, float max) { return min + Float() * (max - min); }

    double Random::Double() { return (Uint64() >> 11) * 0x1p-53; }
    double Random::Double(double min, double max) { return min + Double() * (max - min); }

    static PCG32 SeededGenerator()
    {
        uint64 seeds[2] = {};
        OS::FillRandom(seeds, sizeof(seeds));
        return PCG32(seeds[0], seeds[1]);
    }

#ifdef NO_CRT
    // thread_local needs the C runtime, so each thread's generator lives in a fiber local slot
    static void WINAPI FreeGenerator(void* generator) { MemFree(generator); }
    static const DWORD s_GeneratorSlot = FlsAlloc(FreeGenerator);

    PCG32& Random::GetGenerator()
    {
        PCG32* generator = (PCG32*)FlsGetValue(s_GeneratorSlot);
        if (!generator)
        {
            void* memory = MemAlloc(sizeof(PCG32));
            const PCG32 seeded = SeededGenerator();
            generator = new (PlacementTag(), memory) PCG32(seeded);
            FlsSetValue(s_GeneratorSlot, generator);
        }

        return *generator;
    }
#else
    PCG32& Random::GetGenerator()
    {
        static thread_local PCG32 generator = SeededGenerator();
        return generator;
    }
#endif

    Random64::Random64() { OS::FillRandom(&id, sizeof(id)); }

    void Reset(Timer& timer) { timer.start = Application::GetTime(); }
    float ElapsedSeconds(const Timer& timer) { return float(Application::GetTime() - timer.start); }
    float ElapsedMilliseconds(const Timer& timer) { return float((Application::GetTime() - timer.start) * 1e3); }
    float ElapsedMicroseconds(const Timer& timer) { return float((Application::GetTime() - timer.start) * 1e6); }
    float ElapsedNanoseconds(const Timer& timer) { return float((Application::GetTime() - timer.start) * 1e9); }

    ApplicationContext::ApplicationContext(const ApplicationDesc& desc)
        : applicationDesc(desc)
#ifdef ENABLE_JOPES
        , executor(desc.workersNumber)
#endif // ENABLE_JOPES
    {
        CORE_PROFILE_FUNCTION();

        ArenaDesc permanentDesc;
        permanentDesc.name = "permanent";
        permanentArena = ArenaAlloc(permanentDesc);

        ArenaDesc jobDesc;
        jobDesc.name = "job";
        jobArena = ArenaAlloc(jobDesc);

        ArenaDesc frameDesc;
        frameDesc.name = "frame";
        frameArena = ArenaAlloc(frameDesc);

        // pointers only, a small range is plenty
        ArenaArrayInit(windows, "windows", 64 * 1024, 4096);
        ArenaArrayInit(layerStack.layers, "layers", 64 * 1024, 4096);

        // the caller's strings only have to live until here
        applicationDesc.workingDirectory = PushString(permanentArena, desc.workingDirectory);
        applicationDesc.logFile = PushString(permanentArena, desc.logFile);
        applicationDesc.windowDesc.title = PushString(permanentArena, desc.windowDesc.title);

#if LOG_LEVEL > 0
        Log::Init(applicationDesc.logFile);
#endif

        LOG_INFO("Creat Application [%s]", applicationDesc.windowDesc.title.data);

        s_Instance = this;
        
        ArenaArrayInit(cpuProfilerRecords, "cpuProfiler");
#ifdef ENABLE_GPU_PROFILER
        ArenaArrayInit(gpuProfilerRecords, "gpuProfiler");
#endif // ENABLE_GPU_PROFILER

        auto commandLineArgs = applicationDesc.commandLineArgs;
        if (commandLineArgs.count > 1)
        {
            LOG_INFO("CommandLineArgs : ");
            for (int i = 0; i < commandLineArgs.count; i++)
            {
                LOG_INFO("- [%d] : %s", i, commandLineArgs[i]);
            }
        }

        if (!StrEmpty(applicationDesc.workingDirectory))
            FileSystem::SetWorkingDirectory(applicationDesc.workingDirectory);

        if (!applicationDesc.deviceDesc.headlessDevice)
        {
            InitWindow(mainWindow, applicationDesc.windowDesc);
#ifdef ENABLE_WINDOW_EVENTS
            mainWindow.eventCallback = OnEvent;
#endif // ENABLE_WINDOW_EVENTS
        }

        if (applicationDesc.createDefaultDevice)
            GPU::TryCreateDefaultDevice();

        if (!applicationDesc.deviceDesc.headlessDevice)
        {
            mainWindow.swapChain = GPU::CreateSwapChain(*GPU::GetDeviceManager(), mainWindow.desc.swapChainDesc, mainWindow.handle);
        }
    }

    // The teardown order matters: each step may still use what the later steps destroy
    ApplicationContext::~ApplicationContext()
    {
        CORE_PROFILE_FUNCTION();

#ifdef ENABLE_GPU_PROFILER
        // GPU queries must be released while their device is alive
        for (Profiler::GPURecord& record : gpuProfilerRecords)
        {
            for (RHI::TimerQuery* query : record.tq)
                if (query)
                    RHI::Release(query);
        }
        ArenaArrayRelease(gpuProfilerRecords);
#endif // ENABLE_GPU_PROFILER

        // queued and running jobs may execute code from a module, running jobs can still queue more
        auto dropJobs = [this]()
        {
#ifdef ENABLE_JOPES
            executor.wait_for_all();
#endif // ENABLE_JOPES
            LockGuard lock(mainThreadQueueMutex);
            mainThreadQueue = {};
            ArenaClear(jobArena);
        };
        dropJobs();

        // modules shut down last loaded first
        ArenaScope scratch(ScratchBegin());
        Slice<Pair<uint32, Modules::ModuleHandle>> unloadOrder = PushSlice<Pair<uint32, Modules::ModuleHandle>>(scratch, modules.count);
        unloadOrder.count = 0;
        MapEach(modules, [&unloadOrder](Modules::ModuleHandle handle, Modules::ModuleData* moduleData)
        {
            size_t index = unloadOrder.count++;
            while (index > 0 && unloadOrder.data[index - 1].first <= moduleData->loadOrder)
            {
                unloadOrder.data[index] = unloadOrder.data[index - 1];
                index--;
            }

            unloadOrder.data[index] = Pair<uint32, Modules::ModuleHandle>(moduleData->loadOrder, handle);
        });

        // shut down every module, so each one can pop and delete its own layers
        for (auto& [loadOrder, handle] : unloadOrder)
        {
            Modules::ModuleData** found = MapFind(modules, handle);
            if (found)
            {
                Modules::ShutdownModule(**found);
            }
        }

        // layers still on the stack may come from a module, so delete them while the libraries are loaded
        ClearLayers(layerStack);

        // shutdown and detach may have queued more work
        dropJobs();

        for (auto& [loadOrder, handle] : unloadOrder)
        {
            Modules::ModuleData** found = MapFind(modules, handle);
            if (found)
            {
                Modules::ModuleData* moduleData = *found;
                MapRemove(modules, handle);
                delete moduleData;
            }
        }

        // modules loaded by a shutdown callback
        MapEach(modules, [](Modules::ModuleHandle, Modules::ModuleData* moduleData) { delete moduleData; });
        modules = {};

        // the swap chain must be destroyed before its device
        DestroyWindow(mainWindow);

        for (GPU::DeviceManager* manager : managers)
        {
            if (manager)
            {
                RHI::Device* device = GPU::GetDevice(*manager);
                RHI::WaitForIdle(device);
                GPU::DestroyDevice(*manager);
                delete manager;
            }
        }

        ArenaArrayRelease(cpuProfilerRecords);
        ArenaArrayRelease(layerStack.layers);
        ArenaArrayRelease(windows);
        ArenaRelease(frameArena);
        ArenaRelease(jobArena);
        ArenaRelease(permanentArena);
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
       
        void SetMainThreadMaxJobsPerFrame(uint32 max) { GetAppContext().mainThreadMaxJobsPerFrame = max; }

        void SubmitToMainThread(JobFunction function, void* userData)
        {
            auto& c = GetAppContext();
            LockGuard lock(c.mainThreadQueueMutex);
            ASSERT(function);
            Jops::MainThreadJob job = { function, userData };
            QueuePush(c.jobArena, c.mainThreadQueue, job);
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // SwapChain
    //////////////////////////////////////////////////////////////////////////

    void ReleaseSwapChainFramebuffers(SwapChain& sc)
    {
        CORE_PROFILE_FUNCTION();

        ArrayResize(sc.swapChainFramebuffers, 0); // releases the handles
    }

    void CreateSwapChainFramebuffers(SwapChain& sc)
    {
        CORE_PROFILE_FUNCTION();

        uint32 backBufferCount = GetBackBufferCount(sc);
        ArrayResize(sc.swapChainFramebuffers, backBufferCount);
        for (uint32 index = 0; index < backBufferCount; index++)
        {
            RHI::Texture* texture = GetBackBuffer(sc, index);
            RHI::FramebufferAttachment attachment;
            attachment.texture = texture;

            RHI::FramebufferDesc framebufferDesc;
            ArrayPush(framebufferDesc.colorAttachments, attachment);
            sc.swapChainFramebuffers[index] = RHI::CreateFramebuffer(sc.nvrhiDevice, framebufferDesc);
        }
    }

    void UpdateSwapChainSize(SwapChain& sc)
    {
        CORE_PROFILE_FUNCTION();

        int height, width;
        GetWindowClientSize(sc.windowHandle, width, height);
        if (width == 0 || height == 0)
            return;

        if (int(sc.desc.backBufferWidth) != width || int(sc.desc.backBufferHeight) != height || (sc.desc.vsync != sc.isVSync && RHI::GetGraphicsAPI(sc.nvrhiDevice) == RHI::GraphicsAPI_VULKAN))
        {
            sc.isVSync = sc.desc.vsync;

            ResizeSwapChain(sc, width, height);
        }
    }

    RHI::Framebuffer* GetCurrentFramebuffer(const SwapChain& sc)
    {
        return GetFramebuffer(sc, GetCurrentBackBufferIndex(sc));
    }

    RHI::Framebuffer* GetFramebuffer(const SwapChain& sc, uint32 index)
    {
        if (index < sc.swapChainFramebuffers.size)
            return sc.swapChainFramebuffers[index];

        return nullptr;
    }

    //////////////////////////////////////////////////////////////////////////
    // RHI
    //////////////////////////////////////////////////////////////////////////
    
    namespace GPU {

        DeviceManager* CreateDeviceManager(const DeviceDesc& desc)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();
            auto& managers = c.managers;

            if (managers.size == ArrayMaxSize(managers))
            {
                LOG_ERROR("Too many device managers");
                return nullptr;
            }

            DeviceManager* dm = new DeviceManager();
            dm->desc = desc;

            const char* apiName = RHI::Utils::GraphicsAPIToString(desc.api);
            LOG_INFO("Trying to create backend API: %s", apiName);

            if (CreateDevice(*dm))
            {
                RHI::GraphicsAPI backend = RHI::GetGraphicsAPI(GetDevice(*dm));
                LOG_INFO("[Backend API] : %s", RHI::Utils::GraphicsAPIToString(backend));

                ArrayPush(managers, dm);
                return dm;
            }

            DestroyDevice(*dm);
            delete dm;
            LOG_ERROR("Failed to create backend API: %s", apiName);
            return nullptr;
        }

        DeviceManager* GetDeviceManager(uint32 index)
        {
            auto& managers = GetAppContext().managers;

            if (index < managers.size)
                return managers[index];

            return nullptr;
        }

        RHI::DeviceHandle GetDevice(uint32 index)
        {
            auto& managers = GetAppContext().managers;

            if (index < managers.size)
                return GetDevice(*managers[index]);

            return {};
        }

        void TryCreateDefaultDevice()
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();
            DeviceManager* dm = CreateDeviceManager(c.applicationDesc.deviceDesc);

            if (!dm)
            {
                LOG_CRITICAL("No graphics backend could be initialized!");
                OS::Exit(1);
            }
        }

        // Based on https://github.com/johmani/ShaderMake/blob/main/include/ShaderMake/ShaderBlob.h
        struct ShaderBlobEntry
        {
            uint32 permutationSize;
            uint32 dataSize;
        };

        static const char* s_ShaderBlobSignature = "NVSP";
        static constexpr size_t c_ShaderBlobSignatureSize = 4;

        static bool FindPermutationInBlob(const void* blob, size_t blobSize, Slice<ShaderMacro> defines, const void** pBinary, size_t* pSize)
        {
            if (!blob || blobSize < c_ShaderBlobSignatureSize)
                return false;

            if (!pBinary || !pSize)
                return false;

            if (memcmp(blob, s_ShaderBlobSignature, c_ShaderBlobSignatureSize) != 0)
            {
                if (defines.count == 0)
                {
                    *pBinary = blob;
                    *pSize = blobSize;
                    return true;
                }
                return false;
            }

            blob = static_cast<const char*>(blob) + c_ShaderBlobSignatureSize;
            blobSize -= c_ShaderBlobSignatureSize;

            ArenaScope scratch(ScratchBegin());
            StringView permutation = "";
            for (size_t i = 0; i < defines.count; i++)
            {
                const char* separator = i + 1 < defines.count ? " " : "";
                permutation = PushFormat(scratch, "%.*s%s=%s%s", int(permutation.size), permutation.data, defines[i].name, defines[i].definition, separator);
            }

            while (blobSize > sizeof(ShaderBlobEntry))
            {
                const ShaderBlobEntry* header = static_cast<const ShaderBlobEntry*>(blob);

                if (header->dataSize == 0)
                    return false;

                if (blobSize < sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize)
                    return false;

                const char* entryPermutation = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry);

                if ((header->permutationSize == permutation.size) && ((permutation.size == 0) || (memcmp(entryPermutation, permutation.data, permutation.size) == 0)))
                {
                    const char* binary = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry) + header->permutationSize;
                    *pBinary = binary;
                    *pSize = header->dataSize;
                    return true;
                }

                size_t offset = sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize;
                blob = static_cast<const char*>(blob) + offset;
                blobSize -= offset;
            }

            return false;
        }

        // the keys point into the blob
        static Slice<StringView> EnumeratePermutationsInBlob(Arena* arena, const void* blob, size_t blobSize)
        {
            if (!blob || blobSize < c_ShaderBlobSignatureSize)
                return {};

            if (memcmp(blob, s_ShaderBlobSignature, c_ShaderBlobSignatureSize) != 0)
                return {};

            blob = static_cast<const char*>(blob) + c_ShaderBlobSignatureSize;
            blobSize -= c_ShaderBlobSignatureSize;

            ArenaScope scratch(ScratchBegin(arena));
            ChunkList<StringView> permutations = {};

            while (blobSize > sizeof(ShaderBlobEntry))
            {
                const ShaderBlobEntry* header = static_cast<const ShaderBlobEntry*>(blob);

                if (header->dataSize == 0)
                    break;

                if (blobSize < sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize)
                    break;

                const char* key = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry);
                const StringView permutation = header->permutationSize > 0 ? StringView(key, header->permutationSize) : StringView("<default>");
                ChunkListPush(scratch, permutations, permutation);

                size_t offset = sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize;
                blob = static_cast<const char*>(blob) + offset;
                blobSize -= offset;
            }

            return PushSliceFromList(arena, permutations);
        }

        static StringView FormatShaderNotFoundMessage(Arena* arena, const void* blob, size_t blobSize, Slice<ShaderMacro> defines)
        {
            ArenaScope scratch(ScratchBegin(arena));
            ArenaArray<char> message;
            ArenaArrayInit(message, "shaderMessage");

            auto Append = [&message](StringView text) { ArenaArrayAppend(message, text.data, text.size); };

            Append("Couldn't find the required shader permutation in the blob, or the blob is corrupted.\n");
            Append("Required permutation key: \n");

            if (defines.count)
            {
                for (size_t i = 0; i < defines.count; i++)
                {
                    Append(defines[i].name);
                    Append("=");
                    Append(defines[i].definition);
                    Append(";");
                }
            }
            else
                Append("<default>");

            Append("\n");

            const Slice<StringView> permutations = EnumeratePermutationsInBlob(scratch, blob, blobSize);

            if (permutations.count)
            {
                Append("Permutations available in the blob:\n");
                for (StringView key : permutations)
                {
                    Append(key);
                    Append("\n");
                }
            }
            else
                Append("No permutations found in the blob.");

            const StringView result = PushString(arena, StringView(message.data, message.count));
            ArenaArrayRelease(message);
            return result;
        }

        RHI::ShaderHandle CreateStaticShader(RHI::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines, const RHI::ShaderDesc& desc)
        {
            CORE_PROFILE_FUNCTION();

            RHI::ShaderHandle shader;

            Buffer buffer;
            switch (RHI::GetGraphicsAPI(device))
            {
            case RHI::GraphicsAPI_D3D11:  buffer = staticShader.dxbc;  break;
            case RHI::GraphicsAPI_D3D12:  buffer = staticShader.dxil;  break;
            case RHI::GraphicsAPI_VULKAN: buffer = staticShader.spirv; break;
            }

            const void* permutationBytecode = buffer.data;
            size_t permutationSize = buffer.size;

            if (!FindPermutationInBlob(buffer.data, buffer.size, defines, &permutationBytecode, &permutationSize))
            {
                ArenaScope scratch(ScratchBegin());
                const StringView message = FormatShaderNotFoundMessage(scratch, buffer.data, buffer.size, defines);
                LOG_ERROR("CreateStaticShader : %.*s", int(message.size), message.data);
            }

            shader = RHI::CreateShader(device, desc, permutationBytecode, permutationSize);

            return shader;
        }

        RHI::ShaderLibraryHandle CreateShaderLibrary(RHI::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines)
        {
            CORE_PROFILE_FUNCTION();

            RHI::ShaderLibraryHandle shader;

            Buffer buffer;
            switch (RHI::GetGraphicsAPI(device))
            {
            case RHI::GraphicsAPI_D3D11:  buffer = staticShader.dxbc;  break;
            case RHI::GraphicsAPI_D3D12:  buffer = staticShader.dxil;  break;
            case RHI::GraphicsAPI_VULKAN: buffer = staticShader.spirv; break;
            }

            const void* permutationBytecode = buffer.data;
            size_t permutationSize = buffer.size;

            if (!FindPermutationInBlob(buffer.data, buffer.size, defines, &permutationBytecode, &permutationSize))
            {
                ArenaScope scratch(ScratchBegin());
                const StringView message = FormatShaderNotFoundMessage(scratch, buffer.data, buffer.size, defines);
                LOG_ERROR("CreateStaticShader : %.*s", int(message.size), message.data);
            }

            shader = RHI::CreateShaderLibrary(device, permutationBytecode, permutationSize);

            return shader;
        }

        void LogDeviceMessage(RHI::MessageSeverity severity, const char* messageText, void* userData)
        {
            switch (severity)
            {
            case RHI::MessageSeverity_Info:    LOG_INFO("[DeviceManager] : %s", messageText); break;
            case RHI::MessageSeverity_Warning: LOG_WARN("[DeviceManager] : %s", messageText); break;
            case RHI::MessageSeverity_Error:   LOG_ERROR("[DeviceManager] : %s", messageText); break;
            case RHI::MessageSeverity_Fatal:   LOG_CRITICAL("[DeviceManager] : %s", messageText); break;
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // Modules
    //////////////////////////////////////////////////////////////////////////

    namespace Modules {

        SharedLib LoadLib(StringView filePath, bool decorations)
        {
            ArenaScope scratch(ScratchBegin());
            const char* extension = decorations ? c_SharedLibExtension : "";
            StringView finalPath = PushFormat(scratch, "%.*s%s", (int)filePath.size, filePath.data, extension);

            SharedLib lib;
            lib.handle = OpenLib(finalPath);
            if (!lib.handle)
            {
                StringView error = GetLibError(scratch);
                LOG_ERROR("SharedLib : Could not load library %.*s : %s", (int)finalPath.size, finalPath.data, error.data);
            }
            return lib;
        }

        void UnloadLib(SharedLib& lib)
        {
            if (lib.handle)
            {
                CloseLib(lib.handle);
                lib.handle = nullptr;
            }
        }

        bool IsLibLoaded(const SharedLib& lib)
        {
            return lib.handle != nullptr;
        }

        bool HasSymbol(const SharedLib& lib, StringView symbol) noexcept
        {
            return lib.handle && !StrEmpty(symbol) && GetSymbolAddress(lib.handle, symbol) != nullptr;
        }

        void* GetSymbol(const SharedLib& lib, StringView symbolName)
        {
            ASSERT(lib.handle, "Modules::GetSymbol failed : The dynamic library handle is null");

            auto symbol = GetSymbolAddress(lib.handle, symbolName);

            if (!symbol)
            {
                ArenaScope scratch(ScratchBegin());
                StringView error = GetLibError(scratch);
                LOG_ERROR("GetSymbol : Could not get symbol %.*s : %s", (int)symbolName.size, symbolName.data, error.data);
            }

            return symbol;
        }

        bool LoadModule(StringView filePath)
        {
            CORE_PROFILE_FUNCTION();

            if (!FileSystem::Exists(filePath))
            {
                LOG_ERROR("LoadModule failed: File %.*s does not exist.", (int)filePath.size, filePath.data);
                return false;
            }

            auto& c = GetAppContext();

            ModuleHandle handle = HashValue(filePath);
            if (MapFind(c.modules, handle))
            {
                LOG_WARN("Module %.*s has already been loaded.", (int)filePath.size, filePath.data);
                return false;
            }

            ModuleData* newModule = new ModuleData(filePath);

            if (IsLibLoaded(newModule->lib))
            {
                auto func = GetFunction<void()>(newModule->lib, "OnModuleLoaded");
                if (func)
                {
                    func();

                    // OnModuleLoaded may have loaded this file again
                    if (MapFind(c.modules, handle))
                        delete newModule;
                    else
                        MapSet(c.permanentArena, c.modules, handle, newModule);
                    return true;
                }
            }

            LOG_ERROR("LoadModule failed: OnModuleLoaded function not found in module %s.", newModule->name.data);
            delete newModule;
            return false;
        }

        bool IsModuleLoaded(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            return MapFind(c.modules, handle) != nullptr;
        }

        void ShutdownModule(ModuleData& moduleData)
        {
            if (moduleData.shutDown)
                return;
            moduleData.shutDown = true;

            moduleData.shuttingDown = true;
            if (auto func = GetFunction<void()>(moduleData.lib, "OnModuleShutdown"))
                func();
            else
                LOG_WARN("Module %s does not define an OnModuleShutdown function.", moduleData.name.data);
            moduleData.shuttingDown = false;
        }

        bool UnloadModule(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            ModuleData** found = MapFind(c.modules, handle);
            if (!found)
            {
                LOG_ERROR("UnloadModule failed: Module with handle %llu not found.", (unsigned long long)handle);
                return false;
            }

            ModuleData* moduleData = *found;

            // its code is running, so it can not be unloaded now
            if (moduleData->shuttingDown)
            {
                LOG_ERROR("UnloadModule failed: Module %s is shutting down.", moduleData->name.data);
                return false;
            }

            ShutdownModule(*moduleData);

            // shutdown may have changed the map, so the node is looked up again
            MapRemove(c.modules, handle);
            delete moduleData;

            return true;
        }

        ModuleData* GetModuleData(ModuleHandle handle)
        {
            CORE_PROFILE_FUNCTION();

            auto& c = GetAppContext();

            ModuleData** found = MapFind(c.modules, handle);
            if (found)
                return *found;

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

    void UpdateWindowEvents(Window& window)
    {
        CORE_PROFILE_FUNCTION();

#ifdef ENABLE_WINDOW_EVENTS
        if (window.desc.setJoystickCallback && window.eventCallback)
        {
            for (int idIndex = Joystick_0; idIndex < Joystick_Count; idIndex++)
            {
                Joystick id = (Joystick)idIndex;
                GamepadState state;
                if (!GetGamepadState(id, state))
                    continue;

                for (int buttonIndex = GamepadButton_A; buttonIndex < GamepadButton_Count; buttonIndex++)
                {
                    GamepadButton button = (GamepadButton)buttonIndex;
                    bool down = state.buttons[button];

                    bool pressed = down && !window.inputData.gamepadEventButtonDownPrevFrame[id][button];
                    window.inputData.gamepadEventButtonDownPrevFrame[id][button] = down;
                    if (pressed)
                    {
                        Event event = { EventType_GamepadButtonPressed };
                        event.gamepadButtonPressed = { id, button };
                        window.eventCallback(event, window.eventUserData);
                    }

                    bool released = !down && !window.inputData.gamepadEventButtonUpPrevFrame[id][button];
                    window.inputData.gamepadEventButtonUpPrevFrame[id][button] = !down;
                    if (released)
                    {
                        Event event = { EventType_GamepadButtonReleased };
                        event.gamepadButtonReleased = { id, button };
                        window.eventCallback(event, window.eventUserData);
                    }
                }

                auto sendAxis = [&window, id](GamepadAxis axis, Math::float2 value) {

                    value = ApplyDeadZone(value, window.inputData.deadZone);
                    if (Math::length(value) > 0)
                    {
                        Event event = { EventType_GamepadAxisMoved };
                        event.gamepadAxisMoved = { id, axis, value.x, value.y };
                        window.eventCallback(event, window.eventUserData);
                    }
                    };

                sendAxis(GamepadAxis_Left, state.leftStick);
                sendAxis(GamepadAxis_Right, state.rightStick);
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

    bool Input::IsKeyUp(const Key key) { return !IsKeyDown(key); }

    bool Input::IsKeyPressed(const Key key)
    {
        auto& w = *GetAppContext().inputWindow;
        bool down = IsKeyDown(key);
        bool pressed = down && !w.inputData.keyDownPrevFrame[key];
        w.inputData.keyDownPrevFrame[key] = down;

        return pressed;
    }

    bool Input::IsKeyReleased(const Key key)
    {
        auto& w = *GetAppContext().inputWindow;
        bool up = !IsKeyDown(key);
        bool released = up && !w.inputData.keyUpPrevFrame[key];
        w.inputData.keyUpPrevFrame[key] = up;

        return released;
    }

    bool Input::IsMouseButtonUp(const MouseKey button) { return !IsMouseButtonDown(button); }

    bool Input::IsMouseButtonPressed(const MouseKey button)
    {
        auto& w = *GetAppContext().inputWindow;
        bool down = IsMouseButtonDown(button);
        bool pressed = down && !w.inputData.mouseButtonDownPrevFrame[button];
        w.inputData.mouseButtonDownPrevFrame[button] = down;

        return pressed;
    }

    bool Input::IsMouseButtonReleased(const MouseKey button)
    {
        auto& w = *GetAppContext().inputWindow;
        bool up = !IsMouseButtonDown(button);
        bool released = up && !w.inputData.mouseButtonUpPrevFrame[button];
        w.inputData.mouseButtonUpPrevFrame[button] = up;

        return released;
    }

    float Input::GetMouseX() { return GetMousePosition().x; }
    float Input::GetMouseY() { return GetMousePosition().y; }

    bool Input::IsGamepadButtonDown(Joystick id, GamepadButton button)
    {
        GamepadState state;
        return GetGamepadState(id, state) && state.buttons[button];
    }

    bool Input::IsGamepadButtonUp(Joystick id, GamepadButton button)
    {
        GamepadState state;
        return GetGamepadState(id, state) && !state.buttons[button];
    }

    bool Input::IsGamepadButtonPressed(Joystick id, GamepadButton button)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return false;

        auto& w = GetAppContext().mainWindow;
        bool down = state.buttons[button];
        bool pressed = down && !w.inputData.gamepadButtonDownPrevFrame[id][button];
        w.inputData.gamepadButtonDownPrevFrame[id][button] = down;

        return pressed;
    }

    bool Input::IsGamepadButtonReleased(Joystick id, GamepadButton button)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return false;

        auto& w = GetAppContext().mainWindow;
        bool up = !state.buttons[button];
        bool released = up && !w.inputData.gamepadButtonUpPrevFrame[id][button];
        w.inputData.gamepadButtonUpPrevFrame[id][button] = up;

        return released;
    }

    Math::float2 Input::GetGamepadLeftAxis(Joystick id)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return {};

        auto& c = GetAppContext();
        return ApplyDeadZone(state.leftStick, c.mainWindow.inputData.deadZone);
    }

    Math::float2 Input::GetGamepadRightAxis(Joystick id)
    {
        GamepadState state;
        if (!GetGamepadState(id, state))
            return {};

        auto& c = GetAppContext();
        return ApplyDeadZone(state.rightStick, c.mainWindow.inputData.deadZone);
    }

    void Input::SetDeadZone(float value)
    {
        auto& w = GetAppContext().mainWindow;
        w.inputData.deadZone = value;
    }

    Cursor::Mode Input::GetCursorMode()
    {
        auto& w = *GetAppContext().inputWindow;
        return w.inputData.cursor.mode;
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

#ifdef ENABLE_IMAGE_API

    Image::Image(StringView filename, int desiredChannels, bool flipVertically)
    {
        ArenaScope scratch(ScratchBegin());
        const StringView file = PushString(scratch, filename);
        const bool isHDR = StrEndsWith(filename, ".hdr");

        stbi_set_flip_vertically_on_load(flipVertically);

        if (isHDR)
        {
            if (width != height * 2)
            {
                LOG_ERROR("%s is not an equirectangular image!", file.data);
                return;
            }

            data = (uint8*)stbi_loadf(file.data, &width, &height, &channels, 0);
        }
        else
        {
            data = stbi_load(file.data, &width, &height, &channels, desiredChannels);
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

    Image::Image(int pWidth, int pHeight, int pChannels, uint8* pData)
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

    bool GetImageInfo(StringView filePath, int& outWidth, int& outHeight, int& outChannels)
    {
        ArenaScope scratch(ScratchBegin());
        return stbi_info(PushString(scratch, filePath).data, &outWidth, &outHeight, &outChannels);
    }

    bool SaveAsPNG(StringView filePath, int width, int height, int channels, const void* data, int strideInBytes)
    {
        if (!data) return false;
        ArenaScope scratch(ScratchBegin());
        return stbi_write_png(PushString(scratch, filePath).data, width, height, channels, data, strideInBytes);
    }

    bool SaveAsJPG(StringView filePath, int width, int height, int channels, const void* data, int quality)
    {
        if (!data) return false;
        ArenaScope scratch(ScratchBegin());
        return stbi_write_jpg(PushString(scratch, filePath).data, width, height, channels, data, quality);
    }

    bool SaveAsBMP(StringView filePath, int width, int height, int channels, const void* data)
    {
        if (!data) return false;
        ArenaScope scratch(ScratchBegin());
        return stbi_write_bmp(PushString(scratch, filePath).data, width, height, channels, data);
    }

    bool IsValidImage(const Image& image)
    {
        return image.data != nullptr;
    }

    void SetImageData(Image& image, uint8* data)
    {
        if (image.data)
        {
            stbi_image_free(image.data);
        }
        image.data = data;
    }

    uint8* ExtractImageData(Image& image)
    {
        uint8* extracted = image.data;
        image.data = nullptr;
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

            if (index == (int)ctx.cpuProfilerRecords.count)
                ArenaArrayInsert(ctx.cpuProfilerRecords, ctx.cpuProfilerRecords.count, CPURecord{});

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

#ifdef ENABLE_GPU_PROFILER
        static int BeginGPURecord(RHI::Device* device, RHI::CommandList* commandList, StringView name)
        {
            auto& ctx = GetAppContext();

            const int index = (int)ctx.gpuProfilerIndex;

            if (index == (int)ctx.gpuProfilerRecords.count)
                ArenaArrayInsert(ctx.gpuProfilerRecords, ctx.gpuProfilerRecords.count, GPURecord{});

            auto& record = ctx.gpuProfilerRecords[index];
            ctx.gpuProfilerIndex++;
            record.name = name;

            if (!record.tq[0])
            {
                for (int i = 0; i < 2; i++)
                    record.tq[i] = RHI::CreateTimerQuery(device).Detach();
            }

            RHI::BeginTimerQuery(commandList, record.tq[record.tqIndex]);

            record.depth = ctx.gpuProfilerDepth;
            ctx.gpuProfilerDepth++;
            return index;
        }
#endif // ENABLE_GPU_PROFILER

#ifdef ENABLE_GPU_PROFILER
        static void EndGPURecord(RHI::Device* device, RHI::CommandList* commandList, int index)
        {
            auto& ctx = GetAppContext();

            auto& record = ctx.gpuProfilerRecords[index];
            RHI::EndTimerQuery(commandList, record.tq[record.tqIndex]);

            uint32 prevIndex = 1 - record.tqIndex;
            if (RHI::PollTimerQuery(device, record.tq[prevIndex]))
            {
                record.delta = RHI::GetTimerQueryTime(device, record.tq[prevIndex]) * 1000.0f;
                RHI::ResetTimerQuery(device, record.tq[prevIndex]);
            }
            record.tqIndex = prevIndex;
            record.lastWrite = (float)Application::GetTime();

            ctx.gpuProfilerDepth--;
        }
#endif // ENABLE_GPU_PROFILER

        CPUScope::CPUScope(StringView pName)
            : name(pName)
            , start((float)Application::GetTime())
        {
            index = BeginCPURecord(name);
        }

        CPUScope::~CPUScope() { EndCPURecord(index, start); }

#ifdef ENABLE_GPU_PROFILER
        GPUScope::GPUScope(RHI::Device* pDevice, RHI::CommandList* pCommandList, StringView pName)
            : device(pDevice)
            , commandList(pCommandList)
            , name(pName)
        {
            index = BeginGPURecord(device, commandList, name);
        }

        GPUScope::~GPUScope() { EndGPURecord(device, commandList, index); }
#endif // ENABLE_GPU_PROFILER

        void BeginFrame()
        {
            auto& ctx = GetAppContext();

            ctx.cpuProfilerRecordCount = ctx.cpuProfilerIndex;
            ctx.cpuProfilerIndex = 0;
            ctx.cpuProfilerDepth = 0;
            
#ifdef ENABLE_GPU_PROFILER
            ctx.gpuProfilerRecordCount = ctx.gpuProfilerIndex;
            ctx.gpuProfilerIndex = 0;
            ctx.gpuProfilerDepth = 0;
#endif // ENABLE_GPU_PROFILER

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

#ifdef ENABLE_GPU_PROFILER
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
#endif // ENABLE_GPU_PROFILER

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
            ApplicationContext& context = GetAppContext();
            StackPush(context.permanentArena, context.cpuProfilerStack, marker);
        }

        void CPUEnd()
        {
            CPUMarker marker;
            if (!StackPop(GetAppContext().cpuProfilerStack, marker))
            {
                ASSERT(false, "CPUEnd without CPUBegin");
                return;
            }
            EndCPURecord(marker.index, marker.start);
        }

#ifdef ENABLE_GPU_PROFILER
        void GPUBegin(RHI::Device* pDevice, RHI::CommandList* pCommandList, StringView pName)
        {
            GPUMarker marker;
            marker.device = pDevice;
            marker.commandList = pCommandList;
            marker.index = BeginGPURecord(pDevice, pCommandList, pName);
            ApplicationContext& context = GetAppContext();
            StackPush(context.permanentArena, context.gpuProfilerStack, marker);
        }
#endif // ENABLE_GPU_PROFILER

#ifdef ENABLE_GPU_PROFILER
        void GPUEnd()
        {
            GPUMarker marker;
            if (!StackPop(GetAppContext().gpuProfilerStack, marker))
            {
                ASSERT(false, "GPUEnd without GPUBegin");
                return;
            }
            EndGPURecord(marker.device, marker.commandList, marker.index);
        }
#endif // ENABLE_GPU_PROFILER
    }

    namespace FileSystem {

        // stops links that point back into their own tree
        constexpr uint32 c_MaxDirectoryDepth = 128;

        static void AppendText(ArenaArray<char>& out, StringView text)
        {
            ArenaArrayAppend(out, text.data, text.size);
        }

        static bool DeleteTree(StringView path)
        {
            PathType type = GetPathType(path);
            if (type == PathType_Directory)
            {
                ArenaScope scratch(ScratchBegin());
                Slice<StringView> names;
                if (!ListDirectory(scratch, path, names))
                    return false;

                for (StringView name : names)
                {
                    StringView child = PushPathJoin(scratch, path, name);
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
                ArenaScope scratch(ScratchBegin());
                Slice<StringView> names;
                if (depth >= c_MaxDirectoryDepth || !MakeDirectory(to) || !ListDirectory(scratch, from, names))
                    return false;

                for (StringView name : names)
                {
                    StringView source = PushPathJoin(scratch, from, name);
                    StringView destination = PushPathJoin(scratch, to, name);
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
            if (StrEmpty(path))
                return false;

            if (IsDirectory(path))
                return true;

            StringView parent = PathParent(path);
            if (!StrEmpty(parent) && parent.size < path.size && !CreateDirectories(parent))
                return false;

            return MakeDirectory(path);
        }

        bool Delete(StringView path)
        {
            if (GetPathType(path) == PathType_None)
            {
                LOG_ERROR("File or directory %.*s does not exist", (int)path.size, path.data);
                return false;
            }

            if (!DeleteTree(path))
            {
                LOG_ERROR("Failed to delete %.*s, error %u", (int)path.size, path.data, LastError());
                return false;
            }

            return true;
        }

        bool Copy(StringView from, StringView to, CopyMode mode)
        {
            bool fromDirectory = IsDirectory(from);
            bool intoItself = fromDirectory && StrStartsWith(to, from) && (to.size == from.size || IsPathSeparator(to[from.size]));
            if (intoItself || !Exists(from))
            {
                LOG_ERROR("Cannot copy %.*s to %.*s", (int)from.size, from.data, (int)to.size, to.data);
                return false;
            }

            ArenaScope scratch(ScratchBegin());
            StringView destination = !fromDirectory && IsDirectory(to) ? PushPathJoin(scratch, to, PathFileName(from)) : PushString(scratch, to);

            if (!CopyTree(from, destination, mode, 0))
            {
                LOG_ERROR("Failed to copy %.*s to %s, error %u", (int)from.size, from.data, destination.data, LastError());
                return false;
            }

            return true;
        }

        bool ReadBinaryFile(Arena* arena, StringView path, Slice<uint8>& data)
        {
            data = {};

            void* file = OpenForRead(path);
            if (!file)
            {
                LOG_ERROR("Unable to open input file %.*s", (int)path.size, path.data);
                return false;
            }

            ArenaTemp rewind = ArenaTempBegin(arena);
            uint64 size = 0;
            bool result = GetOpenFileSize(file, size);
            if (result)
            {
                // one zero byte past the end
                data = Slice<uint8>(PushArray<uint8>(arena, (size_t)size + 1), (size_t)size);
                result = ReadFromFile(file, data.data, data.count);
            }
            CloseFile(file);

            if (!result)
            {
                LOG_ERROR("Failed to read file %.*s, error %u", (int)path.size, path.data, LastError());
                ArenaTempEnd(rewind);
                data = {};
            }

            return result;
        }

        bool ReadBinaryFile(StringView path, Buffer buffer)
        {
            void* file = OpenForRead(path);
            if (!file)
            {
                LOG_ERROR("Unable to open input file %.*s", (int)path.size, path.data);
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

        bool ReadTextFile(Arena* arena, StringView path, StringView& text)
        {
            text = StringView("");

            Slice<uint8> data;
            if (!ReadBinaryFile(arena, path, data))
                return false;

            size_t size = data.count;
#ifdef PLATFORM_WINDOWS
            // line endings become "\n"
            size = 0;
            for (size_t i = 0; i < data.count; i++)
            {
                if (data[i] == '\r' && i + 1 < data.count && data[i + 1] == '\n')
                    continue;
                data[size++] = data[i];
            }
            data.data[size] = 0;
#endif
            text = StringView((const char*)data.data, size);
            return true;
        }

        bool WriteBinaryFile(StringView path, const void* data, size_t size)
        {
            void* file = OpenForWrite(path);
            if (!file)
            {
                LOG_ERROR("Could not open output file: %.*s", (int)path.size, path.data);
                return false;
            }

            bool result = WriteToFile(file, data, size);
            CloseFile(file);

            if (!result)
                LOG_ERROR("Failed to write file %.*s, error %u", (int)path.size, path.data, LastError());

            return result;
        }

        bool ConvertBinaryToHeader(StringView inputPath, StringView outputPath, StringView arrayName)
        {
            ArenaScope scratch(ScratchBegin());
            Slice<uint8> data;
            if (!ReadBinaryFile(scratch, inputPath, data))
                return false;

            ArenaArray<char> out;
            ArenaArrayInit(out, "binaryHeader", data.count * 8 + arrayName.size * 4 + 4096); // at most 8 chars per byte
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

            for (size_t i = 0; i < data.count; i++)
            {
                ArenaTemp byte = ArenaTempBegin(scratch);
                AppendText(out, PushFormat(scratch, "0x%02x", data[i]));
                ArenaTempEnd(byte);

                if (i != data.count - 1)
                    AppendText(out, ", ");

                if ((i + 1) % 12 == 0) // 12 bytes per line
                    AppendText(out, c_NewLine);
            }

            Line("", "", "");
            Line("};", "", "");
            Line("", "", "");
            Line("#endif //", arrayName, "_H");

            const bool written = WriteBinaryFile(outputPath, out.data, out.count);
            ArenaArrayRelease(out);
            return written;
        }

        bool GenerateFileWithReplacements(StringView input, StringView output, std::initializer_list<Pair<StringView, StringView>> replacements)
        {
            ArenaScope scratch(ScratchBegin());
            Slice<uint8> data;
            if (!ReadBinaryFile(scratch, input, data))
                return false;

            StringView content((const char*)data.data, data.count);

            for (const Pair<StringView, StringView>& replacement : replacements)
            {
                StringView oldText = replacement.first;
                StringView newText = replacement.second;
                if (StrEmpty(oldText))
                    continue;

                size_t matches = 0;
                for (size_t found = StrFind(content, oldText); found != StringView::c_Npos; found = StrFind(content, oldText, found + oldText.size))
                    matches++;

                if (!matches)
                    continue;

                const size_t size = content.size - matches * oldText.size + matches * newText.size;
                char* replaced = PushArray<char>(scratch, size);
                char* cursor = replaced;
                size_t pos = 0;
                for (size_t found = StrFind(content, oldText); found != StringView::c_Npos; found = StrFind(content, oldText, pos))
                {
                    memcpy(cursor, content.data + pos, found - pos);
                    cursor += found - pos;
                    memcpy(cursor, newText.data, newText.size);
                    cursor += newText.size;
                    pos = found + oldText.size;
                }
                memcpy(cursor, content.data + pos, content.size - pos);
                content = StringView(replaced, size);
            }

            return WriteBinaryFile(output, content.data, content.size);
        }
    }
}
