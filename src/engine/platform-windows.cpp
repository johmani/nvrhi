#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <engine/engine.h>
#ifdef ENABLE_NVRHI_VALIDATION
#include "rhi/validation.h"
#endif // ENABLE_NVRHI_VALIDATION

#if defined(NVRHI_HAS_D3D11) | defined(NVRHI_HAS_D3D12)
    #include <dxgidebug.h>
    #pragma comment(lib, "DXGI.lib")
    #pragma comment(lib, "dxguid.lib")
#endif


#ifdef NVRHI_HAS_D3D11
    #include "rhi/d3d11.h"
    #include <dxgi1_3.h>
    #pragma comment(lib, "D3D11.lib")
#endif

#ifdef NVRHI_HAS_D3D12
    #include "rhi/d3d12.h"
    #include <dxgi1_5.h>
    #pragma comment(lib, "D3D12.lib")
#endif

#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

#include <shellscalingapi.h>
#pragma comment(lib, "shcore.lib")

#include <xinput.h>
#pragma comment(lib, "xinput.lib")

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")

#include <dwrite.h>
#pragma comment(lib, "Dwrite.lib")

#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

#include <wrl/client.h>
#include <bcrypt.h>
#include <shobjidl.h>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "bcrypt.lib")

#include <mmdeviceapi.h>
#pragma comment(lib, "ole32.lib")

#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

#pragma comment(lib, "version.lib")

//////////////////////////////////////////////////////////////////////////
// UTF-8 / UTF-16
//////////////////////////////////////////////////////////////////////////

// zero terminated
static wchar_t* PushWide(Arena* arena, StringView text)
{
    int length = StrEmpty(text) ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data, (int)text.size, nullptr, 0);
    wchar_t* out = PushArray<wchar_t>(arena, (size_t)length + 1);
    if (length)
        MultiByteToWideChar(CP_UTF8, 0, text.data, (int)text.size, out, length);
    return out;
}

static StringView PushUtf8(Arena* arena, const wchar_t* text, size_t size)
{
    int length = size ? WideCharToMultiByte(CP_UTF8, 0, text, (int)size, nullptr, 0, nullptr, nullptr) : 0;
    char* out = PushArray<char>(arena, (size_t)length + 1);
    if (length)
        WideCharToMultiByte(CP_UTF8, 0, text, (int)size, out, length, nullptr, nullptr);
    return StringView(out, (size_t)length);
}

//////////////////////////////////////////////////////////////////////////
// DXGI
//////////////////////////////////////////////////////////////////////////
#if NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12

static StringView GetAdapterName(Arena* arena, const DXGI_ADAPTER_DESC& aDesc)
{
    size_t length = WideLength(aDesc.Description, _countof(aDesc.Description));
    return PushUtf8(arena, aDesc.Description, length);
}

static bool EnumerateDXGIAdapters(IDXGIFactory* factory, Arena* arena, Slice<Core::GPU::AdapterInfo>& outAdapters)
{
    outAdapters = {};

    // count first, then push once
    uint32 count = 0;
    IDXGIAdapter* adapter = nullptr;
    while (SUCCEEDED(factory->EnumAdapters(count, &adapter)))
    {
        adapter->Release();
        count++;
    }

    Slice<Core::GPU::AdapterInfo> adapters = PushSlice<Core::GPU::AdapterInfo>(arena, count);

    for (uint32 i = 0; i < count; i++)
    {
        HRESULT hr = factory->EnumAdapters(i, &adapter);
        if (FAILED(hr))
            return false;

        DXGI_ADAPTER_DESC desc;
        hr = adapter->GetDesc(&desc);
        adapter->Release();
        if (FAILED(hr))
            return false;

        Core::GPU::AdapterInfo adapterInfo;
        adapterInfo.name = GetAdapterName(arena, desc);
        adapterInfo.vendorID = desc.VendorId;
        adapterInfo.deviceID = desc.DeviceId;
        adapterInfo.dedicatedVideoMemory = desc.DedicatedVideoMemory;

        static_assert(sizeof(adapterInfo.luid.bytes) == sizeof(desc.AdapterLuid));
        memcpy(adapterInfo.luid.bytes, &desc.AdapterLuid, sizeof(adapterInfo.luid.bytes));
        adapterInfo.luidValid = true;

        adapters[i] = adapterInfo;
    }

    outAdapters = adapters;
    return true;
}

#endif // NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12

//////////////////////////////////////////////////////////////////////////
// D3D11
//////////////////////////////////////////////////////////////////////////
#ifdef NVRHI_HAS_D3D11

struct DX11SwapChain
{
    Microsoft::WRL::ComPtr<IDXGISwapChain>  swapChain;
    DXGI_SWAP_CHAIN_DESC                    swapChainDesc{};
    RHI::TextureHandle                      rhiBackBuffer;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> D3D11BackBuffer;

    ~DX11SwapChain()
    {
        CORE_PROFILE_FUNCTION();

        rhiBackBuffer = nullptr;

        if (swapChain)
        {
            swapChain->SetFullscreenState(false, nullptr);
        }

        rhiBackBuffer = nullptr;
        D3D11BackBuffer = nullptr;

        swapChain = nullptr;
    }
};

static bool CreateDX11RenderTarget(Core::SwapChain& sc, DX11SwapChain& dx11, uint32 width, uint32 height);
static void ReleaseDX11RenderTarget(DX11SwapChain& dx11);

struct DX11DeviceManager
{
    Microsoft::WRL::ComPtr<IDXGIFactory1>       dxgiFactory;
    Microsoft::WRL::ComPtr<IDXGIAdapter>        dxgiAdapter;
    Microsoft::WRL::ComPtr<ID3D11Device>        device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> immediateContext;
    RHI::DeviceHandle                           nvrhiDevice;
    StringView                                  rendererString = ""; // in the application's permanent arena
};

static bool IsNvDeviceID(UINT id) { return id == 0x10DE; }


//////////////////////////////////////////////////////////////////////////
// DX11DeviceManager
//////////////////////////////////////////////////////////////////////////

void Core::GPU::DestroyDevice(DeviceManager& dm)
{
    CORE_PROFILE_FUNCTION();

    DX11DeviceManager& dx11 = *(DX11DeviceManager*)dm.backend;
    dx11.immediateContext = nullptr;
    dx11.nvrhiDevice = nullptr;
    if (dx11.device)
    {
        const ULONG references = dx11.device.Detach()->Release();
        if (references != 0)
        {
            RHI::MessageCallback callback = dm.desc.messageCallback;
            if (!callback.function)
                callback.function = Core::GPU::LogDeviceMessage;

            ArenaScope scratch(ScratchBegin());
            StringView message = PushFormat(scratch, "D3D11 device leaked, %u references left", (uint32)references);
            RHI::ReportMessage(callback, RHI::MessageSeverity_Error, message.data);
        }
    }

    if (dm.desc.enableDebugRuntime)
    {
        Microsoft::WRL::ComPtr<IDXGIDebug> pDebug;
        DXGIGetDebugInterface1(0, IID_PPV_ARGS(&pDebug));

        if (pDebug)
            pDebug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_DETAIL);
    }

    delete (DX11DeviceManager*)dm.backend;
    dm.backend = nullptr;
}

StringView Core::GPU::GetRendererString(const DeviceManager& dm)
{
    return ((DX11DeviceManager*)dm.backend)->rendererString;
}

RHI::Device* Core::GPU::GetDevice(const DeviceManager& dm)
{
    return ((DX11DeviceManager*)dm.backend)->nvrhiDevice;
}

Core::SwapChain* Core::GPU::CreateSwapChain(DeviceManager& dm, const Core::SwapChainDesc& swapChainDesc, void* windowHandle)
{
    CORE_PROFILE_FUNCTION();

    DX11DeviceManager& dx11 = *(DX11DeviceManager*)dm.backend;
    HWND hWnd = (HWND)windowHandle;

    RECT clientRect;
    GetClientRect(hWnd, &clientRect);
    UINT width = clientRect.right - clientRect.left;
    UINT height = clientRect.bottom - clientRect.top;

    Core::SwapChain* sc = new Core::SwapChain();
    DX11SwapChain* dx11SwapChain = new DX11SwapChain();
    ZeroMemory(&dx11SwapChain->swapChainDesc, sizeof(dx11SwapChain->swapChainDesc));

    sc->desc = swapChainDesc;
    sc->desc.backBufferWidth = width;
    sc->desc.backBufferHeight = height;
    sc->windowHandle = windowHandle;
    sc->nvrhiDevice = dx11.nvrhiDevice;
    sc->backend = dx11SwapChain;
    dx11SwapChain->swapChainDesc.BufferCount = swapChainDesc.swapChainBufferCount;
    dx11SwapChain->swapChainDesc.BufferDesc.Width = width;
    dx11SwapChain->swapChainDesc.BufferDesc.Height = height;
    dx11SwapChain->swapChainDesc.BufferDesc.RefreshRate.Numerator = swapChainDesc.refreshRate;
    dx11SwapChain->swapChainDesc.BufferDesc.RefreshRate.Denominator = 0;
    dx11SwapChain->swapChainDesc.BufferUsage = swapChainDesc.swapChainUsage;
    dx11SwapChain->swapChainDesc.OutputWindow = hWnd;
    dx11SwapChain->swapChainDesc.SampleDesc.Count = swapChainDesc.swapChainSampleCount;
    dx11SwapChain->swapChainDesc.SampleDesc.Quality = swapChainDesc.swapChainSampleQuality;
    dx11SwapChain->swapChainDesc.Windowed = TRUE; // full screen is a borderless window
    dx11SwapChain->swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    dx11SwapChain->swapChainDesc.Flags = swapChainDesc.allowModeSwitch ? DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH : 0;

    // Special processing for sRGB swap chain formats.
    // DXGI will not create a swap chain with an sRGB format, but its contents will be interpreted as sRGB.
    // So we need to use a non-sRGB format here, but store the true sRGB format for later framebuffer creation.
    switch (swapChainDesc.swapChainFormat)  // NOLINT(clang-diagnostic-switch-enum)
    {
    case RHI::Format_SRGBA8_UNORM:
        dx11SwapChain->swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        break;
    case RHI::Format_SBGRA8_UNORM:
        dx11SwapChain->swapChainDesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        break;
    default:
        dx11SwapChain->swapChainDesc.BufferDesc.Format = RHI::D3D11::convertFormat(swapChainDesc.swapChainFormat);
        break;
    }

    DXGI_SWAP_CHAIN_DESC1 desc1 = {};
    desc1.Width = width;
    desc1.Height = height;
    desc1.Format = dx11SwapChain->swapChainDesc.BufferDesc.Format;
    desc1.SampleDesc = dx11SwapChain->swapChainDesc.SampleDesc;
    desc1.BufferUsage = dx11SwapChain->swapChainDesc.BufferUsage;
    desc1.BufferCount = dx11SwapChain->swapChainDesc.BufferCount;
    desc1.Scaling = DXGI_SCALING_NONE;
    desc1.SwapEffect = dx11SwapChain->swapChainDesc.SwapEffect;
    desc1.Flags = dx11SwapChain->swapChainDesc.Flags;

    Microsoft::WRL::ComPtr<IDXGIFactory2> factory2;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain1;
    HRESULT hr = dx11.dxgiFactory.As(&factory2);
    if (SUCCEEDED(hr))
        hr = factory2->CreateSwapChainForHwnd(dx11.device.Get(), hWnd, &desc1, nullptr, nullptr, &swapChain1);
    dx11SwapChain->swapChain = swapChain1;

    if (FAILED(hr))
    {
        LOG_ERROR("Failed to create a swap chain, HRESULT = 0x%08lX", (unsigned long)hr);
        Core::DestroySwapChain(sc);
        return nullptr;
    }

    bool ret = CreateDX11RenderTarget(*sc, *dx11SwapChain, width, height);

    if (!ret)
    {
        Core::DestroySwapChain(sc);
        return nullptr;
    }

    Core::CreateSwapChainFramebuffers(*sc);

    return sc;
}

bool Core::GPU::EnumerateAdapters(Arena* arena, const DeviceInstanceDesc&, Slice<AdapterInfo>& outAdapters)
{
    CORE_PROFILE_FUNCTION();

    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        return false;

    return EnumerateDXGIAdapters(factory.Get(), arena, outAdapters);
}

bool Core::GPU::CreateDevice(DeviceManager& dm)
{
    CORE_PROFILE_SCOPE("Create D11 Device");

    DX11DeviceManager& dx11 = *new DX11DeviceManager();
    dm.backend = &dx11;

    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&dx11.dxgiFactory))))
    {
        LOG_ERROR("CreateDevice : CreateDXGIFactory1 : For more info, get log from debug D3D runtime: (1) Install DX SDK, and enable Debug D3D from DX Control Panel Utility. (2) Install and start DbgView. (3) Try running the program again.");
        return false;
    }

    int adapterIndex = dm.desc.adapterIndex;
    if (adapterIndex < 0)
        adapterIndex = 0;

    if (FAILED(dx11.dxgiFactory->EnumAdapters(adapterIndex, &dx11.dxgiAdapter)))
    {
        if (adapterIndex == 0)
        {
            LOG_ERROR("Cannot find any DXGI adapters in the system.");
        }
        else
        {
            LOG_ERROR("The specified DXGI adapter %d does not exist.", adapterIndex);
        }
        return false;
    }

    {
        DXGI_ADAPTER_DESC aDesc;
        dx11.dxgiAdapter->GetDesc(&aDesc);

        dx11.rendererString = GetAdapterName(Core::GetAppContext().permanentArena, aDesc);
        dm.isNvidia = IsNvDeviceID(aDesc.VendorId);
        LOG_INFO("Adapter %s", dx11.rendererString.data);
    }

    UINT createFlags = 0;
    if (dm.desc.enableDebugRuntime)
        createFlags |= D3D11_CREATE_DEVICE_DEBUG;

    {
        CORE_PROFILE_SCOPE("D3D11CreateDevice");

        D3D_FEATURE_LEVEL fl = (D3D_FEATURE_LEVEL)dm.desc.featureLevel;
        const HRESULT hr = D3D11CreateDevice(
            dx11.dxgiAdapter.Get(),   // pAdapter
            D3D_DRIVER_TYPE_UNKNOWN,  // DriverType
            nullptr,                  // Software
            createFlags,              // Flags
            &fl,                      // pFeatureLevels
            1,                        // FeatureLevels
            D3D11_SDK_VERSION,        // SDKVersion
            &dx11.device,             // ppDevice
            nullptr,                  // pFeatureLevel
            &dx11.immediateContext    // ppImmediateContext
        );

        if (FAILED(hr))
        {
            return false;
        }

        dm.desc.featureLevel = (uint32)fl;
    }

    RHI::D3D11::DeviceDesc deviceDesc;
    deviceDesc.messageCallback = dm.desc.messageCallback;
    if (!deviceDesc.messageCallback.function)
        deviceDesc.messageCallback.function = Core::GPU::LogDeviceMessage;
    deviceDesc.context = dx11.immediateContext.Get();

    dx11.nvrhiDevice = RHI::D3D11::createDevice(deviceDesc);

    if (dm.desc.enableNvrhiValidationLayer)
    {
#ifdef ENABLE_NVRHI_VALIDATION
        dx11.nvrhiDevice = RHI::validation::createValidationLayer(dx11.nvrhiDevice);
#else
        LOG_WARN("The NVRHI validation layer is not ported yet");
#endif // ENABLE_NVRHI_VALIDATION
    }

    return true;
}

//////////////////////////////////////////////////////////////////////////
// DX11SwapChain
//////////////////////////////////////////////////////////////////////////

void Core::DestroySwapChain(SwapChain* sc)
{
    CORE_PROFILE_FUNCTION();

    if (!sc)
        return;

    delete (DX11SwapChain*)sc->backend;
    sc->backend = nullptr;
    delete sc;
}

RHI::Texture* Core::GetCurrentBackBuffer(const SwapChain& sc)
{
    return ((DX11SwapChain*)sc.backend)->rhiBackBuffer;
}

RHI::Texture* Core::GetBackBuffer(const SwapChain& sc, uint32 index)
{
    return (index == 0) ? ((DX11SwapChain*)sc.backend)->rhiBackBuffer.Get() : nullptr;
}

uint32 Core::GetCurrentBackBufferIndex(const SwapChain&)
{
    return 0;
}

uint32 Core::GetBackBufferCount(const SwapChain&)
{
    return 1;
}

bool Core::Present(SwapChain& sc)
{
    CORE_PROFILE_FUNCTION();

    DX11SwapChain& dx11 = *(DX11SwapChain*)sc.backend;
    HRESULT result = dx11.swapChain->Present(sc.desc.vsync ? 1 : 0, 0);
    RHI::RunGarbageCollection(sc.nvrhiDevice);

    return SUCCEEDED(result);
}

void Core::ResizeSwapChain(SwapChain& sc, uint32 width, uint32 height)
{
    CORE_PROFILE_FUNCTION();

    DX11SwapChain& dx11 = *(DX11SwapChain*)sc.backend;
    ReleaseSwapChainFramebuffers(sc);
    ReleaseDX11RenderTarget(dx11);

    if (!dx11.swapChain)
        return;

    {
        CORE_PROFILE_SCOPE("swapChain->ResizeBuffers");

        const HRESULT hr = dx11.swapChain->ResizeBuffers(
            sc.desc.swapChainBufferCount,
            width,
            height,
            dx11.swapChainDesc.BufferDesc.Format,
            dx11.swapChainDesc.Flags
        );

        sc.desc.backBufferWidth = width;
        sc.desc.backBufferHeight = height;

        if (FAILED(hr))
        {
            LOG_CRITICAL("ResizeBuffers failed, %u, %u", width, height);
        }
    }

    const bool ret = CreateDX11RenderTarget(sc, dx11, width, height);
    if (!ret)
    {
        LOG_CRITICAL("CreateRenderTarget failed");
    }

    CreateSwapChainFramebuffers(sc);
}

bool Core::BeginFrame(SwapChain& sc)
{
    CORE_PROFILE_FUNCTION();

    DX11SwapChain& dx11 = *(DX11SwapChain*)sc.backend;
    DXGI_SWAP_CHAIN_DESC newSwapChainDesc;
    if (SUCCEEDED(dx11.swapChain->GetDesc(&newSwapChainDesc)))
    {
        if (dx11.swapChainDesc.Windowed != newSwapChainDesc.Windowed)
        {
            dx11.swapChainDesc = newSwapChainDesc;
            ResizeSwapChain(sc, sc.desc.backBufferWidth, sc.desc.backBufferHeight);
        }
    }

    return true;
}

static bool CreateDX11RenderTarget(Core::SwapChain& sc, DX11SwapChain& dx11, uint32 width, uint32 height)
{
    CORE_PROFILE_FUNCTION();

    ReleaseDX11RenderTarget(dx11);

    const HRESULT hr = dx11.swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&dx11.D3D11BackBuffer);  // NOLINT(clang-diagnostic-language-extension-token)
    if (FAILED(hr))
    {
        return false;
    }

    RHI::TextureDesc textureDesc;
    textureDesc.width = width;
    textureDesc.height = height;
    textureDesc.sampleCount = sc.desc.swapChainSampleCount;
    textureDesc.sampleQuality = sc.desc.swapChainSampleQuality;
    textureDesc.format = sc.desc.swapChainFormat;
    textureDesc.debugName = "SwapChainBuffer";
    textureDesc.isRenderTarget = true;
    textureDesc.isUAV = false;

    dx11.rhiBackBuffer = RHI::CreateHandleForNativeTexture(sc.nvrhiDevice, RHI::ObjectTypes::c_D3D11_Resource, static_cast<ID3D11Resource*>(dx11.D3D11BackBuffer.Get()), textureDesc);

    if (FAILED(hr))
    {
        return false;
    }

    return true;
}

static void ReleaseDX11RenderTarget(DX11SwapChain& dx11)
{
    dx11.rhiBackBuffer = nullptr;
    dx11.D3D11BackBuffer = nullptr;
}

#endif

//////////////////////////////////////////////////////////////////////////
// D3D12
//////////////////////////////////////////////////////////////////////////
#ifdef NVRHI_HAS_D3D12

struct DX12DeviceManager : public Core::GPU::DeviceManager
{
    RHI::RefCountPtr<IDXGIFactory2>      dxgiFactory2;
    RHI::RefCountPtr<ID3D12Device>       device;
    RHI::RefCountPtr<ID3D12CommandQueue> graphicsQueue;
    RHI::RefCountPtr<ID3D12CommandQueue> computeQueue;
    RHI::RefCountPtr<ID3D12CommandQueue> copyQueue;
    RHI::RefCountPtr<IDXGIAdapter>       dxgiAdapter;
    RHI::DeviceHandle                    nvrhiDevice;
    StringView                             rendererString = "";

    ~DX12DeviceManager();
    Core::SwapChain* CreateSwapChain(const Core::SwapChainDesc& swapChainDesc, void* windowHandle) override;
    StringView GetRendererString() const override;
    RHI::IDevice* GetDevice() const override;
    void ReportLiveObjects() override;
    bool EnumerateAdapters(Arena* arena, Slice<Core::GPU::AdapterInfo>& outAdapters) override;
    bool CreateInstanceInternal() override;
    bool CreateDevice() override;
    
    static bool IsNvDeviceID(UINT id);
};

struct DX12SwapChain : public Core::SwapChain
{
    RHI::RefCountPtr<IDXGISwapChain3>             swapChain;
    DXGI_SWAP_CHAIN_DESC1                           swapChainDesc{};
    DXGI_SWAP_CHAIN_FULLSCREEN_DESC                 fullScreenDesc{};
    HWND                                            hWnd = nullptr;
    Array<RHI::RefCountPtr<ID3D12Resource>> swapChainBuffers;
    Array<RHI::TextureHandle>               rhiSwapChainBuffers;
    RHI::RefCountPtr<ID3D12Fence>	                frameFence;
    Array<HANDLE>                             frameFenceEvents;
    UINT64                                          frameCount = 1;
    bool                                            tearingSupported = false;
    DX12DeviceManager*                              dx12deviceManager = nullptr;

    ~DX12SwapChain();
    RHI::ITexture* GetCurrentBackBuffer() override { return rhiSwapChainBuffers[swapChain->GetCurrentBackBufferIndex()]; }
    uint32 GetCurrentBackBufferIndex() override { return swapChain->GetCurrentBackBufferIndex(); }
    uint32 GetBackBufferCount() override { return swapChainDesc.BufferCount; }
    void ResizeSwapChain(uint32 width, uint32 height) override;
    RHI::ITexture* GetBackBuffer(uint32 index) override;
    bool BeginFrame() override;
    bool Present() override;
    bool CreateRenderTargets(uint32 width, uint32 height);
    void ReleaseRenderTargets();
};

//////////////////////////////////////////////////////////////////////////
// DX12DeviceManager
//////////////////////////////////////////////////////////////////////////

DX12DeviceManager::~DX12DeviceManager()
{
    CORE_PROFILE_FUNCTION();

    dxgiAdapter = nullptr;
    dxgiFactory2 = nullptr;

    if (desc.enableDebugRuntime)
    {
        ReportLiveObjects();
    }

    rendererString = "";
    nvrhiDevice = nullptr;
    graphicsQueue = nullptr;
    computeQueue = nullptr;
    copyQueue = nullptr;
    device = nullptr;
    instanceCreated = false;
}

Core::SwapChain* DX12DeviceManager::CreateSwapChain(const Core::SwapChainDesc& swapChainDesc, void* windowHandle)
{
    CORE_PROFILE_FUNCTION();

    HWND hWnd = (HWND)windowHandle;

    DX12SwapChain* dx12SwapChain = new DX12SwapChain();

    HRESULT hr = E_FAIL;

    RECT clientRect;
    GetClientRect(hWnd, &clientRect);
    UINT width = clientRect.right - clientRect.left;
    UINT height = clientRect.bottom - clientRect.top;

    dx12SwapChain->desc = swapChainDesc;
    dx12SwapChain->desc.backBufferWidth = width;
    dx12SwapChain->desc.backBufferHeight = height;
    dx12SwapChain->windowHandle = windowHandle;
    dx12SwapChain->nvrhiDevice = nvrhiDevice;
    dx12SwapChain->dx12deviceManager = this;
    dx12SwapChain->fullScreenDesc = {};
    dx12SwapChain->fullScreenDesc.RefreshRate.Numerator = swapChainDesc.refreshRate;
    dx12SwapChain->fullScreenDesc.RefreshRate.Denominator = 1;
    dx12SwapChain->fullScreenDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE;
    dx12SwapChain->fullScreenDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
    dx12SwapChain->fullScreenDesc.Windowed = TRUE; // full screen is a borderless window

    ZeroMemory(&dx12SwapChain->swapChainDesc, sizeof(dx12SwapChain->swapChainDesc));
    dx12SwapChain->swapChainDesc.Width = width;
    dx12SwapChain->swapChainDesc.Height = height;
    dx12SwapChain->swapChainDesc.SampleDesc.Count = swapChainDesc.swapChainSampleCount;
    dx12SwapChain->swapChainDesc.SampleDesc.Quality = 0;
    dx12SwapChain->swapChainDesc.BufferUsage = swapChainDesc.swapChainUsage;
    dx12SwapChain->swapChainDesc.BufferCount = swapChainDesc.swapChainBufferCount;
    dx12SwapChain->swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    dx12SwapChain->swapChainDesc.Flags = swapChainDesc.allowModeSwitch ? DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH : 0;

    // Special processing for sRGB swap chain formats.
    // DXGI will not create a swap chain with an sRGB format, but its contents will be interpreted as sRGB.
    // So we need to use a non-sRGB format here, but store the true sRGB format for later framebuffer creation.
    switch (swapChainDesc.swapChainFormat)  // NOLINT(clang-diagnostic-switch-enum)
    {
    case RHI::Format_SRGBA8_UNORM:
        dx12SwapChain->swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        break;
    case RHI::Format_SBGRA8_UNORM:
        dx12SwapChain->swapChainDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        break;
    default:
        dx12SwapChain->swapChainDesc.Format = RHI::d3d12::convertFormat(swapChainDesc.swapChainFormat);
        break;
    }

    RHI::RefCountPtr<IDXGIFactory5> pDxgiFactory5;
    if (SUCCEEDED(dxgiFactory2->QueryInterface(IID_PPV_ARGS(&pDxgiFactory5))))
    {
        BOOL supported = 0;
        if (SUCCEEDED(pDxgiFactory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &supported, sizeof(supported))))
            dx12SwapChain->tearingSupported = (supported != 0);
    }

    if (dx12SwapChain->tearingSupported)
    {
        dx12SwapChain->swapChainDesc.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    }

    RHI::RefCountPtr<IDXGISwapChain1> pSwapChain1;
    {
        CORE_PROFILE_SCOPE("dxgiFactory2->CreateSwapChainForHwnd");

        hr = dxgiFactory2->CreateSwapChainForHwnd(graphicsQueue, hWnd, &dx12SwapChain->swapChainDesc, &dx12SwapChain->fullScreenDesc, nullptr, &pSwapChain1);
        if ((HRESULT)hr < 0)
            return nullptr;
    }

    {
        CORE_PROFILE_SCOPE("pSwapChain1->QueryInterface");

        hr = pSwapChain1->QueryInterface(IID_PPV_ARGS(&dx12SwapChain->swapChain));
        if ((HRESULT)hr < 0)
            return nullptr;
    }

    if (!dx12SwapChain->CreateRenderTargets(width, height))
        return nullptr;

    {
        CORE_PROFILE_SCOPE("device->CreateFence");

        hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&dx12SwapChain->frameFence));
        if ((HRESULT)hr < 0)
            return nullptr;
    }

    for (UINT bufferIndex = 0; bufferIndex < dx12SwapChain->swapChainDesc.BufferCount; bufferIndex++)
    {
        dx12SwapChain->frameFenceEvents.PushBack(CreateEvent(nullptr, false, true, nullptr));
    }

    dx12SwapChain->ResizeBackBuffers();

    return dx12SwapChain;
}

StringView DX12DeviceManager::GetRendererString() const { return rendererString; }

RHI::IDevice* DX12DeviceManager::GetDevice() const { return nvrhiDevice; }

void DX12DeviceManager::ReportLiveObjects()
{
    CORE_PROFILE_FUNCTION();

    RHI::RefCountPtr<IDXGIDebug> pDebug;
    DXGIGetDebugInterface1(0, IID_PPV_ARGS(&pDebug));

    if (pDebug)
    {
        DXGI_DEBUG_RLO_FLAGS flags = (DXGI_DEBUG_RLO_FLAGS)(DXGI_DEBUG_RLO_IGNORE_INTERNAL | DXGI_DEBUG_RLO_SUMMARY | DXGI_DEBUG_RLO_DETAIL);
        HRESULT hr = pDebug->ReportLiveObjects(DXGI_DEBUG_ALL, flags);
        if (FAILED(hr))
        {
            LOG_ERROR("[DX12DeviceManager::ReportLiveObjects] failed, HRESULT = 0x%08lX", (unsigned long)hr);
        }
    }
}

bool DX12DeviceManager::EnumerateAdapters(Arena* arena, Slice<Core::GPU::AdapterInfo>& outAdapters)
{
    CORE_PROFILE_FUNCTION();

    if (!dxgiFactory2)
        return false;

    IDXGIFactory* factory = dxgiFactory2.Get();
    return EnumerateDXGIAdapters(factory, arena, outAdapters);
}

bool DX12DeviceManager::CreateInstanceInternal()
{
    CORE_PROFILE_FUNCTION();

    if (!dxgiFactory2)
    {
        HRESULT hres = CreateDXGIFactory2(desc.enableDebugRuntime ? DXGI_CREATE_FACTORY_DEBUG : 0, IID_PPV_ARGS(&dxgiFactory2));
        if (hres != S_OK)
        {
            LOG_ERROR("[CreateInstanceInternal][CreateDXGIFactory2] : For more info, get log from debug D3D runtime: (1) Install DX SDK, and enable Debug D3D from DX Control Panel Utility. (2) Install and start DbgView. (3) Try running the program again.\n");
            return false;
        }
    }

    return true;
}

bool DX12DeviceManager::CreateDevice()
{
    CORE_PROFILE_FUNCTION();

    if (desc.enableDebugRuntime)
    {
        RHI::RefCountPtr<ID3D12Debug> pDebug;
        HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&pDebug));

        if (SUCCEEDED(hr))
            pDebug->EnableDebugLayer();
        else
            LOG_WARN("Cannot enable DX12 debug runtime, ID3D12Debug is not available.");
    }

    if (desc.enableGPUValidation)
    {
        RHI::RefCountPtr<ID3D12Debug3> debugController3;
        HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&debugController3));

        if (SUCCEEDED(hr))
            debugController3->SetEnableGPUBasedValidation(true);
        else
            LOG_WARN("Cannot enable GPU-based validation, ID3D12Debug3 is not available.");
    }

    int adapterIndex = desc.adapterIndex;
    if (adapterIndex < 0)
        adapterIndex = 0;

    if (FAILED(dxgiFactory2->EnumAdapters(adapterIndex, &dxgiAdapter)))
    {
        if (adapterIndex == 0)
            LOG_ERROR("Cannot find any DXGI adapters in the system.");
        else
            LOG_ERROR("The specified DXGI adapter %d does not exist.", adapterIndex);

        return false;
    }

    {
        DXGI_ADAPTER_DESC aDesc;
        dxgiAdapter->GetDesc(&aDesc);

        rendererString = GetAdapterName(Core::GetAppContext().permanentArena, aDesc);
        isNvidia = IsNvDeviceID(aDesc.VendorId);

        LOG_INFO("Adapter %s", rendererString.data);
    }


    {
        CORE_PROFILE_SCOPE("D3D12CreateDevice");

        HRESULT hr = D3D12CreateDevice(
            dxgiAdapter,
            (D3D_FEATURE_LEVEL)desc.featureLevel,
            IID_PPV_ARGS(&device)
        );

        if (FAILED(hr))
        {
            LOG_ERROR("D3D12CreateDevice failed, error code = 0x%08lX", (unsigned long)hr);
            return false;
        }
    }

    if (desc.enableDebugRuntime)
    {
        CORE_PROFILE_SCOPE("enableDebugRuntime");

        RHI::RefCountPtr<ID3D12InfoQueue> pInfoQueue;
        device->QueryInterface(&pInfoQueue);

        if (pInfoQueue)
        {
#ifdef BUILD_DEBUG
            if (desc.enableWarningsAsErrors)
                pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, true);

            pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, true);
            pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, true);
#endif

            D3D12_MESSAGE_ID disableMessageIDs[] = {
                D3D12_MESSAGE_ID_CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE,
                D3D12_MESSAGE_ID_CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE,
                D3D12_MESSAGE_ID_COMMAND_LIST_STATIC_DESCRIPTOR_RESOURCE_DIMENSION_MISMATCH, // descriptor validation doesn't understand acceleration structures
            };

            D3D12_INFO_QUEUE_FILTER filter = {};
            filter.DenyList.pIDList = disableMessageIDs;
            filter.DenyList.NumIDs = sizeof(disableMessageIDs) / sizeof(disableMessageIDs[0]);
            pInfoQueue->AddStorageFilterEntries(&filter);
        }
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc;
    ZeroMemory(&queueDesc, sizeof(queueDesc));
    queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queueDesc.NodeMask = 1;
    HRESULT hr = device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&graphicsQueue));
    
    if ((HRESULT)hr < 0) 
        return false;

    graphicsQueue->SetName(L"Graphics Queue");

    if (desc.enableComputeQueue)
    {
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
        hr = device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&computeQueue));
        
        if ((HRESULT)hr < 0)
            return false;

        computeQueue->SetName(L"Compute Queue");
    }

    if (desc.enableCopyQueue)
    {
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_COPY;
        hr = device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&copyQueue));
        
        if ((HRESULT)hr < 0)
            return false;
        
        copyQueue->SetName(L"Copy Queue");
    }

    RHI::d3d12::DeviceDesc deviceDesc;
    deviceDesc.errorCB = &Core::GPU::DefaultMessageCallback::GetInstance();
    deviceDesc.pDevice = device;
    deviceDesc.pGraphicsCommandQueue = graphicsQueue;
    deviceDesc.pComputeCommandQueue = computeQueue;
    deviceDesc.pCopyCommandQueue = copyQueue;
    deviceDesc.logBufferLifetime = desc.logBufferLifetime;
    deviceDesc.enableHeapDirectlyIndexed = desc.enableHeapDirectlyIndexed;

    nvrhiDevice = RHI::d3d12::createDevice(deviceDesc);

    if (desc.enableNvrhiValidationLayer)
    {
        nvrhiDevice = RHI::validation::createValidationLayer(nvrhiDevice);
    }

    return true;
}

bool DX12DeviceManager::IsNvDeviceID(UINT id) { return id == 0x10DE; }

Core::GPU::DeviceManager* Core::GPU::CreateD3D12() { return new DX12DeviceManager(); }

//////////////////////////////////////////////////////////////////////////
// DX12SwapChain
//////////////////////////////////////////////////////////////////////////

DX12SwapChain::~DX12SwapChain()
{
    CORE_PROFILE_FUNCTION();

    rhiSwapChainBuffers.clear();
    ReleaseRenderTargets();
    nvrhiDevice = nullptr;

    for (auto fenceEvent : frameFenceEvents)
    {
        WaitForSingleObject(fenceEvent, INFINITE);
        CloseHandle(fenceEvent);
    }

    frameFenceEvents.clear();

    if (swapChain)
    {
        swapChain->SetFullscreenState(false, nullptr);
    }

    swapChainBuffers.clear();

    frameFence = nullptr;
    swapChain = nullptr;
}

void DX12SwapChain::ResizeSwapChain(uint32 width, uint32 height)
{
    CORE_PROFILE_FUNCTION();

    ResetBackBuffers();
    ReleaseRenderTargets();

    if (!nvrhiDevice)
        return;

    if (!swapChain)
        return;

    {
        CORE_PROFILE_SCOPE("swapChain->ResizeBuffers");

        const HRESULT hr = swapChain->ResizeBuffers(
            desc.swapChainBufferCount,
            width,
            height,
            swapChainDesc.Format,
            swapChainDesc.Flags
        );

        if (FAILED(hr))
        {
            LOG_ERROR("ResizeBuffers failed");
        }

        desc.backBufferWidth = width;
        desc.backBufferHeight = height;
    }

    bool ret = CreateRenderTargets(width, height);
    if (!ret)
    {
        LOG_ERROR("CreateRenderTarget failed");
    }

    ResizeBackBuffers();
}

RHI::ITexture* DX12SwapChain::GetBackBuffer(uint32 index)
{
    if (index < rhiSwapChainBuffers.size)
        return rhiSwapChainBuffers[index];
    return nullptr;
}

bool DX12SwapChain::BeginFrame()
{
    CORE_PROFILE_FUNCTION();

    DXGI_SWAP_CHAIN_DESC1 newSwapChainDesc;
    DXGI_SWAP_CHAIN_FULLSCREEN_DESC newFullScreenDesc;
    if (SUCCEEDED(swapChain->GetDesc1(&newSwapChainDesc)) && SUCCEEDED(swapChain->GetFullscreenDesc(&newFullScreenDesc)))
    {
        if (fullScreenDesc.Windowed != newFullScreenDesc.Windowed)
        {
            fullScreenDesc = newFullScreenDesc;
            swapChainDesc = newSwapChainDesc;

            ResizeSwapChain(newSwapChainDesc.Width, newSwapChainDesc.Height);
        }
    }

    auto bufferIndex = swapChain->GetCurrentBackBufferIndex();

    WaitForSingleObject(frameFenceEvents[bufferIndex], INFINITE);

    return true;
}

bool DX12SwapChain::Present()
{
    CORE_PROFILE_FUNCTION();

    auto bufferIndex = swapChain->GetCurrentBackBufferIndex();

    UINT presentFlags = 0;
    if (!desc.vsync && fullScreenDesc.Windowed && tearingSupported)
        presentFlags |= DXGI_PRESENT_ALLOW_TEARING;

    HRESULT result = swapChain->Present(desc.vsync ? 1 : 0, presentFlags);

    frameFence->SetEventOnCompletion(frameCount, frameFenceEvents[bufferIndex]);
    dx12deviceManager->graphicsQueue->Signal(frameFence, frameCount);
    frameCount++;

    nvrhiDevice->runGarbageCollection();

    return SUCCEEDED(result);
}

bool DX12SwapChain::CreateRenderTargets(uint32 width, uint32 height)
{
    CORE_PROFILE_FUNCTION();

    swapChainBuffers.Resize(swapChainDesc.BufferCount);
    rhiSwapChainBuffers.Resize(swapChainDesc.BufferCount);

    for (UINT n = 0; n < swapChainDesc.BufferCount; n++)
    {
        const HRESULT hr = swapChain->GetBuffer(n, IID_PPV_ARGS(&swapChainBuffers[n]));
        
        if ((HRESULT)hr < 0) 
            return false;

        RHI::TextureDesc textureDesc;
        textureDesc.width = width;
        textureDesc.height = height;
        textureDesc.sampleCount = desc.swapChainSampleCount;
        textureDesc.sampleQuality = desc.swapChainSampleQuality;
        textureDesc.format = desc.swapChainFormat;
        textureDesc.debugName = "SwapChainBuffer";
        textureDesc.isRenderTarget = true;
        textureDesc.isUAV = false;
        textureDesc.initialState = RHI::ResourceStates_Present;
        textureDesc.keepInitialState = true;

        rhiSwapChainBuffers[n] = nvrhiDevice->createHandleForNativeTexture(RHI::ObjectTypes::c_D3D12_Resource, RHI::Object(swapChainBuffers[n]), textureDesc);
    }

    return true;
}

void DX12SwapChain::ReleaseRenderTargets()
{
    CORE_PROFILE_FUNCTION();

    if (nvrhiDevice)
    {
        // Make sure that all frames have finished rendering
        nvrhiDevice->waitForIdle();

        // Release all in-flight references to the render targets
        nvrhiDevice->runGarbageCollection();
    }

    // Set the events so that WaitForSingleObject in OneFrame will not hang later
    for (auto e : frameFenceEvents)
        SetEvent(e);

    // Release the old buffers because ResizeBuffers requires that
    rhiSwapChainBuffers.clear();
    swapChainBuffers.clear();
}

#endif

//////////////////////////////////////////////////////////////////////////
// Audio
//////////////////////////////////////////////////////////////////////////

namespace Core::Audio
{
    struct NotificationClient final : IMMNotificationClient
    {
        IMMDeviceEnumerator* enumerator = nullptr;
        DeviceCallback onDefaultDeviceChanged = nullptr;
        void* userData = nullptr;

        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override
        {
            CORE_PROFILE_FUNCTION();

            if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient))
            {
                *object = static_cast<IMMNotificationClient*>(this);
                return S_OK;
            }

            *object = nullptr;
            return E_NOINTERFACE;
        }

        HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override
        {
            CORE_PROFILE_FUNCTION();

            if (flow == eRender && role == eConsole && onDefaultDeviceChanged)
                onDefaultDeviceChanged(userData);

            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

    } g_Client;

    bool RegisterDeviceCallback(DeviceCallback onDefaultDeviceChanged, void* userData)
    {
        CORE_PROFILE_FUNCTION();

        if (g_Client.enumerator)
            return true;

        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(result) && result != RPC_E_CHANGED_MODE)
            return false;

        result = CoCreateInstance(
            __uuidof(MMDeviceEnumerator),
            nullptr,
            CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator),
            reinterpret_cast<void**>(&g_Client.enumerator)
        );

        if (FAILED(result))
        {
            g_Client.enumerator = nullptr;
            return false;
        }

        g_Client.onDefaultDeviceChanged = onDefaultDeviceChanged;
        g_Client.userData = userData;

        result = g_Client.enumerator->RegisterEndpointNotificationCallback(&g_Client);
        if (FAILED(result))
        {
            g_Client.onDefaultDeviceChanged = nullptr;
            g_Client.enumerator->Release();
            g_Client.enumerator = nullptr;
            return false;
        }

        return true;
    }

    void UnregisterDeviceCallback()
    {
        CORE_PROFILE_FUNCTION();

        if (!g_Client.enumerator)
            return;

        g_Client.enumerator->UnregisterEndpointNotificationCallback(&g_Client);
        g_Client.enumerator->Release();
        g_Client.enumerator = nullptr;
        g_Client.onDefaultDeviceChanged = nullptr;
    }
}

//////////////////////////////////////////////////////////////////////////
// HTTP
//////////////////////////////////////////////////////////////////////////

struct HttpHandle
{
    HINTERNET handle = nullptr;

    explicit HttpHandle(HINTERNET handle) : handle(handle) {}
    HttpHandle(const HttpHandle&) = delete;
    HttpHandle& operator=(const HttpHandle&) = delete;
    ~HttpHandle() { if (handle) WinHttpCloseHandle(handle); }

    explicit operator bool() const { return handle != nullptr; }
};

Core::Http::HttpResult Core::Http::HttpGet(Arena* arena, StringView host, StringView path, StringView headers, StringView& body, uint64 maxSize, const volatile int32* cancel)
{
    body = StringView("");

    ArenaScope scratch(ScratchBegin(arena));
    const wchar_t* hostW = PushWide(scratch, host);
    const wchar_t* pathW = PushWide(scratch, path);
    const wchar_t* headersW = PushWide(scratch, headers);

    const bool cancelledBeforeStart = cancel && AtomicLoad(cancel);
    if (cancelledBeforeStart)
        return HttpResult_Cancelled;

    HINTERNET sessionHandle = WinHttpOpen(L"Core", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HttpHandle session(sessionHandle);
    if (!session)
        return HttpResult_ConnectFailed;

    WinHttpSetTimeouts(session.handle, 5000, 5000, 5000, 5000);

    HINTERNET connectionHandle = WinHttpConnect(session.handle, hostW, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HttpHandle connection(connectionHandle);
    if (!connection)
        return HttpResult_ConnectFailed;

    HINTERNET requestHandle = WinHttpOpenRequest(connection.handle, L"GET", pathW, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    HttpHandle request(requestHandle);
    if (!request)
        return HttpResult_ConnectFailed;

    const wchar_t* extraHeaders = StrEmpty(headers) ? WINHTTP_NO_ADDITIONAL_HEADERS : headersW;
    const DWORD extraHeadersLength = StrEmpty(headers) ? 0 : (DWORD)-1L;
    if (!WinHttpSendRequest(request.handle, extraHeaders, extraHeadersLength, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(request.handle, nullptr))
        return HttpResult_SendFailed;

    DWORD status = 0;
    DWORD size = sizeof(status);
    WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status != 200)
        return HttpResult_BadStatus;

    DWORD expected = 0;
    size = sizeof(expected);
    const bool hasLength = WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &expected, &size, WINHTTP_NO_HEADER_INDEX) != 0;

    if (hasLength)
    {
        if (expected > maxSize)
            return HttpResult_TooLarge;
    }

    ChunkList<StringView> received = {};
    size_t total = 0;

    char chunk[32768];
    DWORD read = 0;
    while (true)
    {
        // Checked once per chunk, so a cancelled download stops within one read
        const bool cancelledWhileReading = cancel && AtomicLoad(cancel);
        if (cancelledWhileReading)
        {
            return HttpResult_Cancelled;
        }

        if (!WinHttpReadData(request.handle, chunk, sizeof(chunk), &read))
            return HttpResult_ReadFailed;
        if (read == 0)
            break;
        if (total + read > maxSize)
            return HttpResult_TooLarge;

        ChunkListPush(scratch, received, PushString(scratch, StringView(chunk, read)));
        total += read;
    }

    char* data = PushArray<char>(arena, total + 1);
    size_t offset = 0;
    for (Chunk<StringView>* node = received.first; node; node = node->next)
    {
        for (size_t i = 0; i < node->count; i++)
        {
            memcpy(data + offset, node->data[i].data, node->data[i].size);
            offset += node->data[i].size;
        }
    }
    body = StringView(data, total);

    if (hasLength && body.size != expected)
        return HttpResult_Incomplete;

    return HttpResult_Ok;
}

//////////////////////////////////////////////////////////////////////////
// OS
//////////////////////////////////////////////////////////////////////////
#pragma region OS

using NativeHandleType = HINSTANCE;
using NativeSymbolType = FARPROC;

// false if the variable is not set
static bool ReadEnvironment(Arena* arena, const wchar_t* name, StringView& value)
{
    DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size)
        return false;

    ArenaScope scratch(ScratchBegin(arena));
    wchar_t* buffer = PushArray<wchar_t>(scratch, size);
    DWORD length = GetEnvironmentVariableW(name, buffer, size);
    value = PushUtf8(arena, buffer, length);
    return true;
}

void* Core::Modules::OpenLib(StringView path) noexcept
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);
    return LoadLibraryW(wide);
}

void* Core::Modules::GetSymbolAddress(void* handle, StringView name) noexcept
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin());
    StringView cName = PushString(scratch, name);
    return (NativeSymbolType)GetProcAddress((NativeHandleType)handle, cName.data);
}

void Core::Modules::CloseLib(void* handle) noexcept
{
    CORE_PROFILE_FUNCTION();

    FreeLibrary((NativeHandleType)handle);
}

StringView Core::Modules::GetLibError(Arena* arena) noexcept
{
    CORE_PROFILE_FUNCTION();

    constexpr const size_t bufferSize = 512;
    auto error_code = GetLastError();
    if (!error_code) return PushString(arena, "Unknown error (GetLastError failed)");
    char description[512];
    auto lang = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
    const DWORD length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, error_code, lang, description, bufferSize, nullptr);
    return PushString(arena, length == 0 ? "Unknown error (FormatMessage failed)" : description);
}


bool Core::FileSystem::Open(StringView path)
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);
    return (INT_PTR)::ShellExecuteW(nullptr, L"open", wide, nullptr, nullptr, SW_SHOWDEFAULT) > 32;
}

Core::FileSystem::PathType Core::FileSystem::GetPathType(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return PathType_None;

    if (attributes & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        // symlinks and junctions only, other reparse points (cloud files) are ordinary entries
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileW(wide, &data);
        if (find != INVALID_HANDLE_VALUE)
        {
            FindClose(find);
            if (IsReparseTagNameSurrogate(data.dwReserved0))
                return PathType_Link;
        }
    }

    return (attributes & FILE_ATTRIBUTE_DIRECTORY) ? PathType_Directory : PathType_File;
}

bool Core::FileSystem::Exists(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);
    return GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES;
}

bool Core::FileSystem::IsDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    DWORD attributes = GetFileAttributesW(wide);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool Core::FileSystem::ListDirectory(Arena* arena, StringView path, Slice<StringView>& names)
{
    names = {};

    ArenaScope scratch(ScratchBegin(arena));
    StringView pattern = PushPathJoin(scratch, path, "*");
    const wchar_t* wide = PushWide(scratch, pattern);

    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW(wide, &data);
    if (find == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND; // an empty drive root

    ChunkList<StringView> list = {};
    do
    {
        const wchar_t* name = data.cFileName;
        bool self = name[0] == L'.' && (name[1] == 0 || (name[1] == L'.' && name[2] == 0));
        if (!self)
            ChunkListPush(scratch, list, PushUtf8(arena, name, WideLength(name)));
    } while (FindNextFileW(find, &data));

    bool complete = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(find);
    names = PushSliceFromList(arena, list);
    return complete;
}

bool Core::FileSystem::MakeDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    if (CreateDirectoryW(wide, nullptr))
        return true;

    return GetLastError() == ERROR_ALREADY_EXISTS && IsDirectory(path);
}

bool Core::FileSystem::RemovePath(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return false;

    if (attributes & FILE_ATTRIBUTE_READONLY)
        SetFileAttributesW(wide, attributes & ~FILE_ATTRIBUTE_READONLY);

    BOOL removed = (attributes & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryW(wide) : DeleteFileW(wide);
    return removed != 0;
}

bool Core::FileSystem::CopySingleFile(StringView from, StringView to, bool overwrite)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wideFrom = PushWide(scratch, from);
    const wchar_t* wideTo = PushWide(scratch, to);
    return CopyFileW(wideFrom, wideTo, !overwrite) != 0;
}

bool Core::FileSystem::Rename(StringView oldPath, StringView newPath)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wideOld = PushWide(scratch, oldPath);
    const wchar_t* wideNew = PushWide(scratch, newPath);

    if (MoveFileExW(wideOld, wideNew, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
        return true;

    LOG_ERROR("Failed to rename %.*s to %.*s, error %u", (int)oldPath.size, oldPath.data, (int)newPath.size, newPath.data, LastError());
    return false;
}

bool Core::FileSystem::SetWorkingDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    if (SetCurrentDirectoryW(wide))
        return true;

    LOG_ERROR("Failed to set working directory %.*s, error %u", (int)path.size, path.data, LastError());
    return false;
}

void* Core::FileSystem::OpenForRead(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    HANDLE file = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    return file == INVALID_HANDLE_VALUE ? nullptr : file;
}

void* Core::FileSystem::OpenForWrite(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* wide = PushWide(scratch, path);

    HANDLE file = CreateFileW(wide, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    return file == INVALID_HANDLE_VALUE ? nullptr : file;
}

void* Core::FileSystem::StandardOutput()
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    return output == INVALID_HANDLE_VALUE ? nullptr : output;
}

bool Core::FileSystem::GetOpenFileSize(void* file, uint64& size)
{
    LARGE_INTEGER value;
    if (!GetFileSizeEx(file, &value))
        return false;

    size = (uint64)value.QuadPart;
    return true;
}

bool Core::FileSystem::ReadFromFile(void* file, void* data, size_t size)
{
    char* bytes = (char*)data;
    while (size)
    {
        DWORD chunk = size < (1u << 30) ? (DWORD)size : (1u << 30);
        DWORD done = 0;
        if (!ReadFile(file, bytes, chunk, &done, nullptr) || !done)
            return false;
        bytes += done;
        size -= done;
    }
    return true;
}

bool Core::FileSystem::WriteToFile(void* file, const void* data, size_t size)
{
    const char* bytes = (const char*)data;
    while (size)
    {
        DWORD chunk = size < (1u << 30) ? (DWORD)size : (1u << 30);
        DWORD done = 0;
        if (!WriteFile(file, bytes, chunk, &done, nullptr) || !done)
            return false;
        bytes += done;
        size -= done;
    }
    return true;
}

void Core::FileSystem::CloseFile(void* file)
{
    CloseHandle(file);
}

uint32 Core::FileSystem::LastError()
{
    return GetLastError();
}

StringView Core::FileSystem::GetAppDataPath(Arena* arena, StringView appName, AppDataType type)
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin(arena));
    StringView userProfile;
    if (!ReadEnvironment(scratch, L"USERPROFILE", userProfile))
        return StringView("");

    StringView appDataPath;
    switch (type)
    {
    case AppDataType_Roaming:
    {
        if (!ReadEnvironment(scratch, L"APPDATA", appDataPath))
            appDataPath = PushPathJoin(scratch, userProfile, "AppData/Roaming");
        break;
    }
    case AppDataType_Local:
    {
        if (!ReadEnvironment(scratch, L"LOCALAPPDATA", appDataPath))
            appDataPath = PushPathJoin(scratch, userProfile, "AppData/Local");
        break;
    }
    }
    appDataPath = PushPathJoin(arena, appDataPath, appName);

    CreateDirectories(appDataPath);

    return appDataPath;
}

StringView Core::FileSystem::ExecutablePath(Arena* arena)
{
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return PushUtf8(arena, path, length);
}

bool Core::FileSystem::IsValidExecutable(StringView data)
{
    constexpr size_t c_PeOffsetPosition = 0x3C;
    constexpr size_t c_DosHeaderSize = 64;

    if (data.size < c_DosHeaderSize)
        return false;

    const char* bytes = data.data;
    if (bytes[0] != 'M' || bytes[1] != 'Z')
        return false;

    uint32 peOffset = 0;
    memcpy(&peOffset, bytes + c_PeOffsetPosition, sizeof(peOffset));
    if (peOffset > data.size - 4)
        return false;

    return memcmp(bytes + peOffset, "PE\0\0", 4) == 0;
}

bool Core::FileSystem::GetExecutableVersion(Arena* arena, StringView file, StringView& version)
{
    ArenaScope scratch(ScratchBegin(arena));
    const wchar_t* path = PushWide(scratch, file);

    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(path, &ignored);
    if (size == 0)
        return false;

    void* data = PushArray<char>(scratch, size);
    if (!GetFileVersionInfoW(path, 0, size, data))
        return false;

    VS_FIXEDFILEINFO* info = nullptr;
    UINT length = 0;
    if (!VerQueryValueW(data, L"\\", reinterpret_cast<void**>(&info), &length))
        return false;

    if (length < sizeof(VS_FIXEDFILEINFO) || info->dwSignature != VS_FFI_SIGNATURE)
        return false;

    const WORD major = HIWORD(info->dwFileVersionMS);
    const WORD minor = LOWORD(info->dwFileVersionMS);
    const WORD patch = HIWORD(info->dwFileVersionLS);

    version = PushFormat(arena, "%u.%u.%u", major, minor, patch);

    return true;
}

Core::FileSystem::FileWatcher::~FileWatcher()
{
    StopWatcher(*this);
}

void Core::FileSystem::StartWatcher(FileWatcher& watcher, StringView pTarget, bool pWatchSubtree, FileWatcher::Callback pCallback, void* pUserData)
{
    CORE_PROFILE_FUNCTION();

    if (AtomicLoad(&watcher.running))
    {
        LOG_ERROR("FileWatcher : is already watching : %s", watcher.target.data);
        return;
    }

    StopWatcher(watcher); // releases a watcher whose thread exited on its own

    if (pTarget.size >= FileWatcher::c_TargetCapacity)
    {
        LOG_ERROR("FileWatcher : path is too long: %llu bytes", (unsigned long long)pTarget.size);
        return;
    }

    // pTarget may be the current target
    if (!StrEmpty(pTarget))
        memmove(watcher.targetBuffer, pTarget.data, pTarget.size);
    watcher.targetBuffer[pTarget.size] = 0;
    watcher.target = StringView(watcher.targetBuffer, pTarget.size);
    watcher.watchSubtree = pWatchSubtree;
    watcher.callback = pCallback;
    watcher.userData = pUserData;

    if (!Exists(watcher.target))
    {
        LOG_ERROR("FileWatcher : does not exist: %s", watcher.target.data);
        return;
    }

    const bool isDir = IsDirectory(watcher.target);
    ArenaScope scratch(ScratchBegin());
    const wchar_t* dirW = PushWide(scratch, isDir ? watcher.target : PathParent(watcher.target));

    HANDLE handle = CreateFileW(
        dirW,
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
        nullptr
    );

    if (handle == INVALID_HANDLE_VALUE)
    {
        LOG_ERROR("FileWatcher : Failed to open: %s, error: %lu", watcher.target.data, GetLastError());
        return;
    }

    watcher.dirHandle = handle;

    // manual reset: a stop signaled before the thread waits is not lost
    watcher.stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!watcher.stopEvent)
    {
        LOG_ERROR("FileWatcher : CreateEvent failed: %lu", GetLastError());
        CloseHandle(watcher.dirHandle);
        watcher.dirHandle = nullptr;
        return;
    }

    AtomicStore(&watcher.running, 1);
    ThreadStart(&watcher.thread, [](void* data) { WatchLoop(*(FileWatcher*)data); }, &watcher);
}

void Core::FileSystem::WatchLoop(FileWatcher& watcher)
{
    const bool isDir = IsDirectory(watcher.target);
    const StringView directory = isDir ? watcher.target : PathParent(watcher.target);

    OVERLAPPED overlapped = {};
    overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!overlapped.hEvent)
    {
        LOG_ERROR("FileWatcher : CreateEvent failed: %lu", GetLastError());
        AtomicStore(&watcher.running, 0);
        return;
    }

    alignas(DWORD) BYTE buffer[8192];
    const HANDLE events[] = { watcher.stopEvent, overlapped.hEvent };

    while (true)
    {
        BOOL success = ReadDirectoryChangesW(
            watcher.dirHandle,
            buffer,
            sizeof(buffer),
            watcher.watchSubtree,
            FILE_NOTIFY_CHANGE_FILE_NAME |
            FILE_NOTIFY_CHANGE_DIR_NAME |
            FILE_NOTIFY_CHANGE_ATTRIBUTES |
            //FILE_NOTIFY_CHANGE_SIZE |
            FILE_NOTIFY_CHANGE_LAST_WRITE,
            nullptr,
            &overlapped,
            nullptr
        );

        if (!success)
        {
            LOG_ERROR("FileWatcher : ReadDirectoryChangesW failed: %lu", GetLastError());
            break;
        }

        DWORD bytesReturned = 0;
        DWORD signaled = WaitForMultipleObjects(2, events, FALSE, INFINITE);

        if (signaled != WAIT_OBJECT_0 + 1)
        {
            // the read must finish before buffer and overlapped go out of scope
            CancelIoEx(watcher.dirHandle, &overlapped);
            GetOverlappedResult(watcher.dirHandle, &overlapped, &bytesReturned, TRUE);
            break;
        }

        DWORD error = ERROR_SUCCESS;
        if (!GetOverlappedResult(watcher.dirHandle, &overlapped, &bytesReturned, FALSE))
            error = GetLastError();

        // too many changes for the buffer: it holds nothing to read
        if (error == ERROR_NOTIFY_ENUM_DIR || (error == ERROR_SUCCESS && bytesReturned == 0))
        {
            LOG_WARN("FileWatcher : changes lost for: %s", watcher.target.data);
            watcher.callback(watcher.target, FileWatcherEvent_Overflow, watcher.userData);
            continue;
        }

        if (error != ERROR_SUCCESS)
        {
            LOG_ERROR("FileWatcher : ReadDirectoryChangesW failed: %lu", error);
            break;
        }

        FILE_NOTIFY_INFORMATION* fni = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer);

        do
        {
            ArenaScope scratch(ScratchBegin());
            StringView name = PushUtf8(scratch, fni->FileName, fni->FileNameLength / sizeof(WCHAR));

            StringView changedPath = PushPathJoin(scratch, directory, name);
            auto event = static_cast<FileWatcherEvent>(fni->Action);

            if ((isDir || PathFileName(changedPath) == PathFileName(watcher.target)))
                watcher.callback(changedPath, event, watcher.userData);

            if (fni->NextEntryOffset == 0) 
                break;
            
            fni = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(reinterpret_cast<BYTE*>(fni) + fni->NextEntryOffset);

        } while (true);
    }

    CloseHandle(overlapped.hEvent);
    AtomicStore(&watcher.running, 0);
}

void Core::FileSystem::StopWatcher(FileWatcher& watcher)
{
    CORE_PROFILE_FUNCTION();

    if (!watcher.thread.handle)
        return;

    SetEvent(watcher.stopEvent);
    ThreadJoin(&watcher.thread);

    CloseHandle(watcher.stopEvent);
    CloseHandle(watcher.dirHandle);

    watcher.callback = nullptr;
    watcher.userData = nullptr;
    watcher.watchSubtree = false;
    watcher.dirHandle = nullptr;
    watcher.stopEvent = nullptr;
}


Slice<StringView> Core::OS::GetCommandLineUtf8(Arena* arena)
{
    int count = 0;
    wchar_t* commandLine = GetCommandLineW();
    wchar_t** values = CommandLineToArgvW(commandLine, &count);
    if (!values)
        return {};

    Slice<StringView> arguments = PushSlice<StringView>(arena, (size_t)count);
    for (int i = 0; i < count; i++)
        arguments[i] = PushUtf8(arena, values[i], WideLength(values[i]));

    LocalFree(values);
    return arguments;
}

bool Core::OS::StartDetached(StringView executable)
{
    ArenaScope scratch(ScratchBegin());
    const wchar_t* path = PushWide(scratch, executable);
    const wchar_t* directory = PushWide(scratch, PathParent(executable));

    // CreateProcessW may modify the command line, so it gets its own buffer
    StringView quoted = PushFormat(scratch, "\"%.*s\"", (int)executable.size, executable.data);
    wchar_t* command = PushWide(scratch, quoted);

    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(path, command, nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, directory, &startup, &process))
        return false;

    // Without this Windows treats the new process as a background one and only flashes its taskbar button instead of showing the window
    AllowSetForegroundWindow(process.dwProcessId);

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

void Core::OS::SetEnvVar(const char* var, const char* value)
{
    CORE_PROFILE_FUNCTION();

    HKEY hKey;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Environment", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS)
    {
        if (RegSetValueExA(hKey, var, 0, REG_SZ, (const BYTE*)value, (DWORD)strlen(value) + 1) != ERROR_SUCCESS)
        {
            LOG_ERROR("Failed to set environment variable %s", var);
        }
        RegCloseKey(hKey);
    }
    else
    {
        LOG_ERROR("Failed to open registry key!");
    }
}

void Core::OS::RemoveEnvVar(const char* var)
{
    CORE_PROFILE_FUNCTION();

    HKEY hKey;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Environment", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS)
    {
        if (RegDeleteValueA(hKey, var) != ERROR_SUCCESS)
        {
            LOG_ERROR("Failed to remove environment variable %s", var);
        }
        RegCloseKey(hKey);
    }
    else
    {
        LOG_ERROR("Failed to open registry key!");
    }
}

void Core::OS::QueryTheme(bool& light, uint32& accent)
{
    CORE_PROFILE_FUNCTION();

    using ShouldAppsUseDarkModeFn = bool (WINAPI*)();
    static ShouldAppsUseDarkModeFn fn = (ShouldAppsUseDarkModeFn)GetProcAddress(LoadLibraryW(L"uxtheme.dll"), MAKEINTRESOURCEA(132));
    light = fn ? !fn() : true;

    DWORD argb = 0; BOOL opaque = FALSE;
    DwmGetColorizationColor(&argb, &opaque);

    accent = (argb & 0xFF00FF00) | ((argb >> 16) & 0xFF) | ((argb & 0xFF) << 16);
}

Core::OS::AccentPalette Core::OS::QueryAccentPalette()
{
    CORE_PROFILE_FUNCTION();

    // Default blue ramp, used when the registry value is unavailable.
    // Order: Light3, Light2, Light1, Accent, Dark1, Dark2, Dark3 (0xAABBGGRR)
    const uint32 defaultColors[] = {

        0xFFFFEB99, 0xFFFFC24C, 0xFFDD963A, 0xFFD47800, 0xFF9E5A00, 0xFF754200, 0xFF4D2A00,
    };

    constexpr int shadeCount = AccentShade_Count;
    static_assert(shadeCount == (int)_countof(defaultColors), "default palette must have one color per AccentShade");

    AccentPalette palette;
    for (int i = 0; i < shadeCount; i++)
        palette.colors[i] = defaultColors[i];

    // Undocumented value: 8 entries of R,G,B,A. The first 7 are the shades above.
    BYTE data[32] = {};
    static_assert(shadeCount * 4 <= sizeof(data), "AccentShade_Count exceeds the registry value");

    DWORD size = sizeof(data);
    LSTATUS rc = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
        L"AccentPalette",
        RRF_RT_REG_BINARY, nullptr, data, &size);

    if (rc != ERROR_SUCCESS || size < (DWORD)(shadeCount * 4))
        return palette;

    for (int i = 0; i < shadeCount; i++)
        palette.colors[i] = 0xFF000000u | data[i * 4 + 2] << 16 | data[i * 4 + 1] << 8 | data[i * 4 + 0];

    return palette;
}

StringView Core::OS::QuerySystemFontFamilyName(Arena* arena)
{
    NONCLIENTMETRICSW ncm = { sizeof(ncm) };
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        return StringView("");

    const size_t length = WideLength(ncm.lfMessageFont.lfFaceName, LF_FACESIZE);
    return PushUtf8(arena, ncm.lfMessageFont.lfFaceName, length);
}

Core::OS::FontInfo Core::OS::QueryFont(Arena* arena, StringView family, int weight, bool italic)
{
    CORE_PROFILE_FUNCTION();

    if (StrEmpty(family))
        return {};

    Core::OS::FontInfo info{};

    ArenaScope scratch(ScratchBegin(arena));
    const wchar_t* wfamily = PushWide(scratch, family);

    Microsoft::WRL::ComPtr<IDWriteFactory> factory;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(factory.GetAddressOf()))))
        return info;

    Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
    if (FAILED(factory->GetSystemFontCollection(&collection)) || !collection)
        return info;

    UINT32 index = 0;
    BOOL exists = FALSE;
    if (FAILED(collection->FindFamilyName(wfamily, &index, &exists)) || !exists)
        return info;

    Microsoft::WRL::ComPtr<IDWriteFontFamily> fontFamily;
    if (FAILED(collection->GetFontFamily(index, &fontFamily)) || !fontFamily)
        return info;

    Microsoft::WRL::ComPtr<IDWriteFont> font;
    if (FAILED(fontFamily->GetFirstMatchingFont(static_cast<DWRITE_FONT_WEIGHT>(weight), DWRITE_FONT_STRETCH_NORMAL, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, &font)) || !font)
        return info;

    Microsoft::WRL::ComPtr<IDWriteFontFace> face;
    if (FAILED(font->CreateFontFace(&face)) || !face)
        return info;

    DWRITE_FONT_METRICS metrics{};
    face->GetMetrics(&metrics);

    info.xHeight = metrics.xHeight;
    info.designUnitsPerEm = metrics.designUnitsPerEm;

    UINT32 fileCount = 0;
    if (FAILED(face->GetFiles(&fileCount, nullptr)) || fileCount == 0)
        return info;

    UINT32 fileToGet = 1;
    Microsoft::WRL::ComPtr<IDWriteFontFile> file;
    if (FAILED(face->GetFiles(&fileToGet, file.GetAddressOf())) || !file)
        return info;

    const void* refKey = nullptr;
    UINT32 refKeySize = 0;
    if (FAILED(file->GetReferenceKey(&refKey, &refKeySize)))
        return info;

    Microsoft::WRL::ComPtr<IDWriteFontFileLoader> loader;
    if (FAILED(file->GetLoader(&loader)) || !loader)
        return info;

    Microsoft::WRL::ComPtr<IDWriteLocalFontFileLoader> localLoader;
    if (FAILED(loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader), reinterpret_cast<void**>(localLoader.GetAddressOf()))) || !localLoader)
        return info;

    UINT32 pathLength = 0;
    if (FAILED(localLoader->GetFilePathLengthFromKey(refKey, refKeySize, &pathLength)))
        return info;

    wchar_t* wpath = PushArray<wchar_t>(scratch, (size_t)pathLength + 1);
    if (FAILED(localLoader->GetFilePathFromKey(refKey, refKeySize, wpath, pathLength + 1)))
        return info;

    info.filePath = PushUtf8(arena, wpath, pathLength);

    return info;
}

float Core::OS::FontSizeForXHeight(const FontInfo& fontInfo, float targetXHeightPx)
{
    CORE_PROFILE_FUNCTION();

    float xHeightRatio = (float)fontInfo.xHeight / (float)fontInfo.designUnitsPerEm;

    return xHeightRatio > 0.f ? targetXHeightPx / xHeightRatio : targetXHeightPx;
}

Core::OS::DateTime Core::OS::LocalTime(int64 unixSeconds)
{
    // FILETIME counts 100 ns ticks since 1601
    const uint64 ticks = (uint64)(unixSeconds + 11644473600ll) * 10000000ull;
    const FILETIME file = { (DWORD)ticks, (DWORD)(ticks >> 32) };

    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&file, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local))
        return {};

    return { local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond, local.wDayOfWeek };
}

void Core::OS::FillRandom(void* data, size_t size)
{
    NTSTATUS status = BCryptGenRandom(nullptr, (PUCHAR)data, (ULONG)size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    ASSERT(status >= 0);
}

void Core::OS::Exit(int code) { ExitProcess((UINT)code); }

void Core::OS::SleepSeconds(double seconds)
{
    if (seconds <= 0.0)
        return;

    const double milliseconds = seconds * 1000.0;
    DWORD count = (DWORD)milliseconds;
    if (count < milliseconds)
        count++;

    Sleep(count);
}

static void ShowMessageBox(const char* text, const wchar_t* title, UINT icon)
{
    ArenaScope scratch(ScratchBegin());
    MessageBoxW(nullptr, PushWide(scratch, text), title, MB_OK | icon);
}

void Core::Message::Error(const char* s) { ShowMessageBox(s, L"Error", MB_ICONERROR); }
void Core::Message::Warn(const char* s) { ShowMessageBox(s, L"Warning", MB_ICONWARNING); }
void Core::Message::Info(const char* s) { ShowMessageBox(s, L"Info", MB_ICONINFORMATION); }

#pragma endregion

//////////////////////////////////////////////////////////////////////////
// Window and input (Win32)
//////////////////////////////////////////////////////////////////////////
#pragma region Window

namespace Core {

    constexpr const wchar_t* c_WindowClassName = L"CoreEngineWindow";
    constexpr UINT_PTR c_ModalLoopTimer = 1;
    constexpr DWORD c_ImmersiveDarkModeAttribute = 20;
    constexpr uint32 c_GamepadSlotCount = XUSER_MAX_COUNT;

    struct WindowState
    {
        bool keys[Key_Count] = {};
        bool mouseButtons[MouseKey_Count] = {};
        WINDOWPLACEMENT placement = { sizeof(WINDOWPLACEMENT) };
        DWORD windowedStyle = 0;
        POINT virtualCursor = {};
        POINT lastCursor = {};
        POINT restoreCursor = {};
        wchar_t highSurrogate = 0;
        uint32 accent = 0;
        bool light = false;
        bool ready = false;          // window creation finished
        bool dispatch = false;       // events may be sent to the application
        bool hovered = false;
        bool showMaximized = false;
    };

    // Messages are pumped on their own fiber. Windows runs a modal loop while a window is moved or
    // resized, and a timer switches back to the main fiber from inside it so that frames keep coming.
    static void* g_MainFiber = nullptr;
    static void* g_MessageFiber = nullptr;
    static uint32 g_WindowCount = 0;
    static uint32 g_GamepadMask = 0;
    static bool g_GamepadsChanged = false;

#ifdef ENABLE_WINDOW_EVENTS
    static void SendEvent(Window& window, const Event& event)
    {
        WindowState& state = *(WindowState*)window.platform;
        if (state.dispatch && window.eventCallback)
            window.eventCallback(event, window.eventUserData);
    }

    #define WINDOW_EVENT(window, Name, member, ...)     \
        do {                                            \
            Event event = { EventType_##Name };         \
            event.member = { __VA_ARGS__ };             \
            SendEvent(window, event);                   \
        } while (0)
#else
    #define WINDOW_EVENT(window, Name, member, ...) ((void)0)
#endif // ENABLE_WINDOW_EVENTS

    // indexed by the 9 bit scan code, so that keys are independent of the keyboard layout
    static Key ScanCodeToKey(int scanCode)
    {
        static const struct { uint16 scanCode; Key key; } c_Keys[] = {
            { 0x00B, Key_D0 }, { 0x002, Key_D1 }, { 0x003, Key_D2 }, { 0x004, Key_D3 }, { 0x005, Key_D4 },
            { 0x006, Key_D5 }, { 0x007, Key_D6 }, { 0x008, Key_D7 }, { 0x009, Key_D8 }, { 0x00A, Key_D9 },
            { 0x01E, Key_A }, { 0x030, Key_B }, { 0x02E, Key_C }, { 0x020, Key_D }, { 0x012, Key_E },
            { 0x021, Key_F }, { 0x022, Key_G }, { 0x023, Key_H }, { 0x017, Key_I }, { 0x024, Key_J },
            { 0x025, Key_K }, { 0x026, Key_L }, { 0x032, Key_M }, { 0x031, Key_N }, { 0x018, Key_O },
            { 0x019, Key_P }, { 0x010, Key_Q }, { 0x013, Key_R }, { 0x01F, Key_S }, { 0x014, Key_T },
            { 0x016, Key_U }, { 0x02F, Key_V }, { 0x011, Key_W }, { 0x02D, Key_X }, { 0x015, Key_Y },
            { 0x02C, Key_Z },
            { 0x028, Key_Apostrophe }, { 0x02B, Key_Backslash }, { 0x033, Key_Comma }, { 0x00D, Key_Equal },
            { 0x029, Key_GraveAccent }, { 0x01A, Key_LeftBracket }, { 0x00C, Key_Minus }, { 0x034, Key_Period },
            { 0x01B, Key_RightBracket }, { 0x027, Key_Semicolon }, { 0x035, Key_Slash }, { 0x056, Key_World2 },
            { 0x00E, Key_Backspace }, { 0x153, Key_Delete }, { 0x14F, Key_End }, { 0x01C, Key_Enter },
            { 0x001, Key_Escape }, { 0x147, Key_Home }, { 0x152, Key_Insert }, { 0x15D, Key_Menu },
            { 0x151, Key_PageDown }, { 0x149, Key_PageUp }, { 0x045, Key_Pause }, { 0x039, Key_Space },
            { 0x00F, Key_Tab }, { 0x03A, Key_CapsLock }, { 0x145, Key_NumLock }, { 0x046, Key_ScrollLock },
            { 0x03B, Key_F1 }, { 0x03C, Key_F2 }, { 0x03D, Key_F3 }, { 0x03E, Key_F4 }, { 0x03F, Key_F5 },
            { 0x040, Key_F6 }, { 0x041, Key_F7 }, { 0x042, Key_F8 }, { 0x043, Key_F9 }, { 0x044, Key_F10 },
            { 0x057, Key_F11 }, { 0x058, Key_F12 }, { 0x064, Key_F13 }, { 0x065, Key_F14 }, { 0x066, Key_F15 },
            { 0x067, Key_F16 }, { 0x068, Key_F17 }, { 0x069, Key_F18 }, { 0x06A, Key_F19 }, { 0x06B, Key_F20 },
            { 0x06C, Key_F21 }, { 0x06D, Key_F22 }, { 0x06E, Key_F23 }, { 0x076, Key_F24 },
            { 0x038, Key_LeftAlt }, { 0x01D, Key_LeftControl }, { 0x02A, Key_LeftShift }, { 0x15B, Key_LeftSuper },
            { 0x137, Key_PrintScreen }, { 0x138, Key_RightAlt }, { 0x11D, Key_RightControl },
            { 0x036, Key_RightShift }, { 0x15C, Key_RightSuper },
            { 0x150, Key_Down }, { 0x14B, Key_Left }, { 0x14D, Key_Right }, { 0x148, Key_Up },
            { 0x052, Key_KP0 }, { 0x04F, Key_KP1 }, { 0x050, Key_KP2 }, { 0x051, Key_KP3 }, { 0x04B, Key_KP4 },
            { 0x04C, Key_KP5 }, { 0x04D, Key_KP6 }, { 0x047, Key_KP7 }, { 0x048, Key_KP8 }, { 0x049, Key_KP9 },
            { 0x04E, Key_KPAdd }, { 0x053, Key_KPDecimal }, { 0x135, Key_KPDivide }, { 0x11C, Key_KPEnter },
            { 0x059, Key_KPEqual }, { 0x037, Key_KPMultiply }, { 0x04A, Key_KPSubtract },
        };

        for (const auto& entry : c_Keys)
        {
            if (entry.scanCode == scanCode)
                return entry.key;
        }

        return Key_None;
    }

    static void SetKey(Window& window, Key key, bool down)
    {
        WindowState& state = *(WindowState*)window.platform;
        if (key == Key_None || (!down && !state.keys[key]))
            return;

        [[maybe_unused]] bool repeat = down && state.keys[key];
        state.keys[key] = down;

        if (down)
            WINDOW_EVENT(window, KeyPressed, keyPressed, key, repeat);
        else
            WINDOW_EVENT(window, KeyReleased, keyReleased, key);
    }

    static bool AnyMouseButtonDown(const WindowState& state)
    {
        for (bool down : state.mouseButtons)
        {
            if (down)
                return true;
        }

        return false;
    }

    static void SetMouseButton(Window& window, MouseKey button, bool down)
    {
        WindowState& state = *(WindowState*)window.platform;
        if (!down && !state.mouseButtons[button])
            return;

        // capture, so that the release arrives even when the cursor has left the window
        if (down && !AnyMouseButtonDown(state))
            SetCapture((HWND)window.handle);

        state.mouseButtons[button] = down;

        if (!down && !AnyMouseButtonDown(state))
            ReleaseCapture();

        if (down)
            WINDOW_EVENT(window, MouseButtonPressed, mouseButtonPressed, button);
        else
            WINDOW_EVENT(window, MouseButtonReleased, mouseButtonReleased, button);
    }

    // clips and centers the cursor while it is disabled and the window is active
    static void ApplyCursorClip(Window& window)
    {
        WindowState& state = *(WindowState*)window.platform;
        HWND hWnd = (HWND)window.handle;

        if (window.inputData.cursor.mode != Cursor::Mode_Disabled || GetActiveWindow() != hWnd)
        {
            ClipCursor(nullptr);
            return;
        }

        RECT rect;
        GetClientRect(hWnd, &rect);
        POINT center = { rect.right / 2, rect.bottom / 2 };
        state.lastCursor = center;
        ClientToScreen(hWnd, &center);
        ClientToScreen(hWnd, (POINT*)&rect.left);
        ClientToScreen(hWnd, (POINT*)&rect.right);
        ClipCursor(&rect);
        SetCursorPos(center.x, center.y);
    }

    static UINT GetMonitorDpi(HMONITOR monitor)
    {
        UINT dpiX = USER_DEFAULT_SCREEN_DPI, dpiY = USER_DEFAULT_SCREEN_DPI;
        GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
        return dpiX;
    }

    static DWORD GetStyle(const WindowDesc& desc)
    {
        DWORD style = WS_CLIPCHILDREN | WS_CLIPSIBLINGS;

        if (desc.decorated)
        {
            style |= WS_OVERLAPPEDWINDOW;
            if (!desc.resizeable)
                style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
        }
        else
        {
            style |= WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX;
            if (desc.resizeable)
                style |= WS_MAXIMIZEBOX;
        }

        return style;
    }

    static void ClientToWindowSize(const WindowDesc& desc, UINT dpi, int& width, int& height)
    {
        RECT rect = { 0, 0, width, height };
        DWORD style = GetStyle(desc);
        AdjustWindowRectExForDpi(&rect, style, FALSE, WS_EX_APPWINDOW, dpi);

        // a custom title bar has no caption and no frame above the client area
        if (desc.customTitlebar && desc.decorated)
            rect.top = 0;

        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }

    static int GetResizeBorder(HWND hWnd)
    {
        UINT dpi = GetDpiForWindow(hWnd);
        int frame = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi);
        int padding = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        return frame + padding;
    }

    static void ReadTheme(bool& light, uint32& accent)
    {
        DWORD value = 1;
        DWORD size = sizeof(value);
        RegGetValueW(HKEY_CURRENT_USER, LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)",
            L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size);
        light = value != 0;

        DWORD color = 0;
        BOOL opaque = FALSE;
        DwmGetColorizationColor(&color, &opaque);
        accent = color;
    }

    static void UpdateTheme(Window& window)
    {
        WindowState& state = *(WindowState*)window.platform;

        bool light;
        uint32 accent;
        ReadTheme(light, accent);

        BOOL dark = !light;
        DwmSetWindowAttribute((HWND)window.handle, c_ImmersiveDarkModeAttribute, &dark, sizeof(dark));

        if (light == state.light && accent == state.accent)
            return;

        state.light = light;
        state.accent = accent;
        WINDOW_EVENT(window, WindowThemeChange, windowThemeChange, light, accent);
    }

    static void SetFullScreen(Window& window, bool fullScreen)
    {
        WindowState& state = *(WindowState*)window.platform;
        HWND hWnd = (HWND)window.handle;
        DWORD visible = (DWORD)GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_VISIBLE;

        // set before the window changes, the message handlers read it
        window.desc.fullScreen = fullScreen;

        if (fullScreen)
        {
            state.windowedStyle = (DWORD)GetWindowLongPtrW(hWnd, GWL_STYLE);
            GetWindowPlacement(hWnd, &state.placement);

            HMONITOR monitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY);
            MONITORINFO info = { sizeof(info) };
            GetMonitorInfoW(monitor, &info);
            RECT rect = info.rcMonitor;

            SetWindowLongPtrW(hWnd, GWL_STYLE, WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | visible);
            SetWindowPos(hWnd, HWND_TOP, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_FRAMECHANGED);
        }
        else
        {
            DWORD style = (state.windowedStyle & ~WS_VISIBLE) | visible;
            SetWindowLongPtrW(hWnd, GWL_STYLE, style);
            if (!visible)
                state.placement.showCmd = SW_HIDE;
            SetWindowPlacement(hWnd, &state.placement);
            SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        }
    }

    static void RefreshGamepads(Window* window)
    {
        g_GamepadsChanged = false;

        for (uint32 i = 0; i < c_GamepadSlotCount; i++)
        {
            XINPUT_STATE state;
            bool connected = XInputGetState(i, &state) == ERROR_SUCCESS;
            bool wasConnected = (g_GamepadMask >> i) & 1u;
            if (connected == wasConnected)
                continue;

            g_GamepadMask ^= 1u << i;
            if (window && window->desc.setJoystickCallback)
                WINDOW_EVENT(*window, GamepadConnected, gamepadConnected, (Joystick)(Joystick_0 + i), connected);
        }
    }

    static void HandleKey(Window& window, WPARAM wParam, LPARAM lParam)
    {
        if (wParam == VK_PROCESSKEY)
            return;

        int scanCode = HIWORD(lParam) & (KF_EXTENDED | 0xff);
        if (!scanCode)
            scanCode = (int)MapVirtualKeyW((UINT)wParam, MAPVK_VK_TO_VSC);

        // codes that differ from the physical key
        if (scanCode == 0x54)  scanCode = 0x137; // Alt + PrintScreen
        if (scanCode == 0x146) scanCode = 0x45;  // Ctrl + Pause
        if (scanCode == 0x136) scanCode = 0x36;  // right shift with some input methods

        // AltGr sends a left control followed by a right alt, only the alt is a real key
        if (wParam == VK_CONTROL && !(HIWORD(lParam) & KF_EXTENDED))
        {
            MSG next;
            LONG time = GetMessageTime();
            if (PeekMessageW(&next, nullptr, 0, 0, PM_NOREMOVE) &&
                (next.message == WM_KEYDOWN || next.message == WM_SYSKEYDOWN || next.message == WM_KEYUP || next.message == WM_SYSKEYUP) &&
                next.wParam == VK_MENU && (HIWORD(next.lParam) & KF_EXTENDED) && next.time == (DWORD)time)
            {
                return;
            }
        }

        Key key = ScanCodeToKey(scanCode);

        // PrintScreen only sends a release
        if (wParam == VK_SNAPSHOT)
        {
            SetKey(window, key, true);
            SetKey(window, key, false);
            return;
        }

        SetKey(window, key, !(HIWORD(lParam) & KF_UP));
    }

    static void HandleDrop(Window& window, HDROP drop)
    {
        UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);

        ArenaScope scratch(ScratchBegin());
        Slice<const char*> paths = PushSlice<const char*>(scratch, count);
        for (UINT i = 0; i < count; i++)
        {
            UINT length = DragQueryFileW(drop, i, nullptr, 0);
            wchar_t* buffer = PushArray<wchar_t>(scratch, (size_t)length + 1);
            DragQueryFileW(drop, i, buffer, length + 1);
            paths[i] = PushUtf8(scratch, buffer, length).data;
        }
        DragFinish(drop);

        WINDOW_EVENT(window, WindowDrop, windowDrop, paths.data, (int)paths.count);
    }

    static LRESULT CALLBACK WindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE)
        {
            Window* created = (Window*)((CREATESTRUCTW*)lParam)->lpCreateParams;
            created->handle = hWnd;
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)created);
        }

        Window* pointer = (Window*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
        if (!pointer || !pointer->platform)
            return DefWindowProcW(hWnd, message, wParam, lParam);

        Window& window = *pointer;
        WindowState& state = *(WindowState*)window.platform;
        bool customTitlebar = window.desc.customTitlebar && window.desc.decorated && !window.desc.fullScreen;

        switch (message)
        {
        case WM_NCCALCSIZE:
        {
            if (!wParam || !customTitlebar)
                break;

            // keep the side and bottom frame, give the caption area to the client
            RECT& rect = ((NCCALCSIZE_PARAMS*)lParam)->rgrc[0];
            LONG top = rect.top;
            DefWindowProcW(hWnd, message, wParam, lParam);
            rect.top = top;
            if (IsZoomed(hWnd))
                rect.top += GetResizeBorder(hWnd);
            return 0;
        }
        case WM_NCHITTEST:
        {
            LRESULT hit = DefWindowProcW(hWnd, message, wParam, lParam);
            if (!customTitlebar || hit != HTCLIENT)
                return hit;

            POINT point = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            ScreenToClient(hWnd, &point);

            int border = GetResizeBorder(hWnd);
            if (window.desc.resizeable && !IsZoomed(hWnd) && point.y < border)
            {
                RECT rect;
                GetClientRect(hWnd, &rect);
                if (point.x < border)               return HTTOPLEFT;
                if (point.x >= rect.right - border) return HTTOPRIGHT;
                return HTTOP;
            }

            return window.isTitleBarHit ? HTCAPTION : HTCLIENT;
        }
        case WM_GETMINMAXINFO:
        {
            if (window.desc.fullScreen)
                break;

            MINMAXINFO& info = *(MINMAXINFO*)lParam;
            UINT dpi = GetDpiForWindow(hWnd);

            int frameWidth = 0, frameHeight = 0;
            ClientToWindowSize(window.desc, dpi, frameWidth, frameHeight);

            if (window.desc.minWidth >= 0)  info.ptMinTrackSize.x = window.desc.minWidth + frameWidth;
            if (window.desc.minHeight >= 0) info.ptMinTrackSize.y = window.desc.minHeight + frameHeight;
            if (window.desc.maxWidth >= 0)  info.ptMaxTrackSize.x = window.desc.maxWidth + frameWidth;
            if (window.desc.maxHeight >= 0) info.ptMaxTrackSize.y = window.desc.maxHeight + frameHeight;
            return 0;
        }
        case WM_ENTERSIZEMOVE:
        case WM_ENTERMENULOOP:
            SetTimer(hWnd, c_ModalLoopTimer, USER_TIMER_MINIMUM, nullptr);
            break;
        case WM_EXITSIZEMOVE:
        case WM_EXITMENULOOP:
            KillTimer(hWnd, c_ModalLoopTimer);
            ApplyCursorClip(window);
            break;
        case WM_TIMER:
            if (wParam == c_ModalLoopTimer && GetCurrentFiber() == g_MessageFiber)
                SwitchToFiber(g_MainFiber);
            break;
        case WM_CLOSE:
            window.closeRequested = true;
            if (window.desc.setCallbacks)
            {
#ifdef ENABLE_WINDOW_EVENTS
                Event event = { EventType_WindowClose };
                SendEvent(window, event);
#else
                if (&window == &GetAppContext().mainWindow)
                    Application::Shutdown();
#endif // ENABLE_WINDOW_EVENTS
            }
            return 0; // the window is destroyed by DestroyWindow(Window&)
        case WM_SIZE:
        {
            if (!state.ready)
                break;

            uint32 width = LOWORD(lParam);
            uint32 height = HIWORD(lParam);
            bool minimized = wParam == SIZE_MINIMIZED;
            bool wasMinimized = window.desc.width == 0 && window.desc.height == 0;
            bool maximized = wParam == SIZE_MAXIMIZED;

            window.desc.width = width;
            window.desc.height = height;
            WINDOW_EVENT(window, WindowResize, windowResize, width, height);

            if (minimized != wasMinimized)
                WINDOW_EVENT(window, WindowMinimized, windowMinimized, minimized);

            if (!minimized && maximized != window.desc.maximized)
            {
                window.desc.maximized = maximized;
                WINDOW_EVENT(window, WindowMaximize, windowMaximize, maximized);
            }

            ApplyCursorClip(window);
            return 0;
        }
        case WM_MOVE:
            ApplyCursorClip(window);
            break;
        case WM_DPICHANGED:
        {
            if (window.desc.scaleToMonitor && !window.desc.fullScreen)
            {
                const RECT& rect = *(const RECT*)lParam;
                SetWindowPos(hWnd, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
            }

            [[maybe_unused]] float scale = LOWORD(wParam) / (float)USER_DEFAULT_SCREEN_DPI;
            WINDOW_EVENT(window, WindowContentScale, windowContentScale, scale, scale);
            return 0;
        }
        case WM_SETFOCUS:
            GetAppContext().inputWindow = &window;
            ApplyCursorClip(window);
            WINDOW_EVENT(window, WindowFocus, windowFocus, true);
            return 0;
        case WM_KILLFOCUS:
        {
            ClipCursor(nullptr);

            // releases are not delivered to an inactive window
            for (int i = 0; i < Key_Count; i++)
            {
                Key key = (Key)i;
                SetKey(window, key, false);
            }
            for (int i = 0; i < MouseKey_Count; i++)
            {
                MouseKey button = (MouseKey)i;
                SetMouseButton(window, button, false);
            }

            WINDOW_EVENT(window, WindowFocus, windowFocus, false);
            return 0;
        }
        case WM_SYSCOMMAND:
            // a single Alt press must not enter the window menu
            if ((wParam & 0xfff0) == SC_KEYMENU)
                return 0;
            break;
        case WM_KEYDOWN:
        case WM_KEYUP:
            HandleKey(window, wParam, lParam);
            return 0;
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            HandleKey(window, wParam, lParam);
            break; // keeps Alt + F4 working
        case WM_CHAR:
        case WM_SYSCHAR:
        {
            wchar_t unit = (wchar_t)wParam;
            if (IS_HIGH_SURROGATE(unit))
            {
                state.highSurrogate = unit;
                return 0;
            }

            uint32 codePoint = unit;
            if (IS_LOW_SURROGATE(unit))
            {
                if (!state.highSurrogate)
                    return 0;
                codePoint = 0x10000 + ((state.highSurrogate - 0xD800) << 10) + (unit - 0xDC00);
            }
            state.highSurrogate = 0;

            if (codePoint >= 32 && (codePoint < 127 || codePoint > 159))
                WINDOW_EVENT(window, KeyTyped, keyTyped, codePoint);

            if (message == WM_SYSCHAR)
                break;
            return 0;
        }
        case WM_LBUTTONDOWN: SetMouseButton(window, MouseKey_Left, true);    return 0;
        case WM_LBUTTONUP:   SetMouseButton(window, MouseKey_Left, false);   return 0;
        case WM_RBUTTONDOWN: SetMouseButton(window, MouseKey_Right, true);   return 0;
        case WM_RBUTTONUP:   SetMouseButton(window, MouseKey_Right, false);  return 0;
        case WM_MBUTTONDOWN: SetMouseButton(window, MouseKey_Middle, true);  return 0;
        case WM_MBUTTONUP:   SetMouseButton(window, MouseKey_Middle, false); return 0;
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        {
            MouseKey button = GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? MouseKey_Button3 : MouseKey_Button4;
            SetMouseButton(window, button, message == WM_XBUTTONDOWN);
            return TRUE;
        }
        case WM_MOUSEMOVE:
        {
            POINT point = { (short)LOWORD(lParam), (short)HIWORD(lParam) };

            if (!state.hovered)
            {
                TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&track);
                state.hovered = true;
                WINDOW_EVENT(window, MouseEnter, mouseEnter, true);
            }

            if (window.inputData.cursor.mode == Cursor::Mode_Disabled)
            {
                state.virtualCursor.x += point.x - state.lastCursor.x;
                state.virtualCursor.y += point.y - state.lastCursor.y;
                state.lastCursor = point;
                point = state.virtualCursor;
            }

            WINDOW_EVENT(window, MouseMoved, mouseMoved, (float)point.x, (float)point.y);
            return 0;
        }
        case WM_MOUSELEAVE:
            state.hovered = false;
            WINDOW_EVENT(window, MouseEnter, mouseEnter, false);
            return 0;
        case WM_MOUSEWHEEL:
            WINDOW_EVENT(window, MouseScrolled, mouseScrolled, 0.0f, GET_WHEEL_DELTA_WPARAM(wParam) / (float)WHEEL_DELTA);
            return 0;
        case WM_MOUSEHWHEEL:
            // positive is to the left, as for the vertical axis being up
            WINDOW_EVENT(window, MouseScrolled, mouseScrolled, -GET_WHEEL_DELTA_WPARAM(wParam) / (float)WHEEL_DELTA, 0.0f);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT && window.inputData.cursor.mode != Cursor::Mode_Normal)
            {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_SETTINGCHANGE:
            if (lParam && CompareStringOrdinal((const wchar_t*)lParam, -1, L"ImmersiveColorSet", -1, FALSE) == CSTR_EQUAL)
                UpdateTheme(window);
            break;
        case WM_DWMCOLORIZATIONCOLORCHANGED:
            UpdateTheme(window);
            break;
        case WM_DEVICECHANGE:
            g_GamepadsChanged = true;
            break;
        case WM_DROPFILES:
            HandleDrop(window, (HDROP)wParam);
            return 0;
        }

        return DefWindowProcW(hWnd, message, wParam, lParam);
    }

    static void CALLBACK MessageFiberMain(void*)
    {
        for (;;)
        {
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }

            SwitchToFiber(g_MainFiber);
        }
    }

    void InitWindow(Window& window, const WindowDesc& windowDesc)
    {
        CORE_PROFILE_FUNCTION();

        ASSERT(!window.handle);

        window.desc = windowDesc;
        window.closeRequested = false;

        SetProcessDpiAwarenessContext(window.desc.perMonitorDPIAware ? DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 : DPI_AWARENESS_CONTEXT_UNAWARE);

        HINSTANCE instance = GetModuleHandleW(nullptr);

        if (g_WindowCount == 0)
        {
            WNDCLASSEXW windowClass = { sizeof(windowClass) };
            windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
            windowClass.lpfnWndProc = WindowProc;
            windowClass.hInstance = instance;
            windowClass.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
            windowClass.hIcon = LoadIconW(instance, L"ENGINE_ICON");
            if (!windowClass.hIcon)
                windowClass.hIcon = LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
            windowClass.lpszClassName = c_WindowClassName;

            ATOM atom = RegisterClassExW(&windowClass);
            ASSERT(atom);

            g_MainFiber = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiber(nullptr);
            g_MessageFiber = CreateFiber(0, MessageFiberMain, nullptr);
            ASSERT(g_MainFiber && g_MessageFiber);

            RefreshGamepads(nullptr);
        }

        WindowState* state = new WindowState();
        window.platform = state;

        POINT origin = { 0, 0 };
        HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo = { sizeof(monitorInfo) };
        GetMonitorInfoW(monitor, &monitorInfo);
        RECT area = monitorInfo.rcMonitor;
        int monitorWidth = area.right - area.left;
        int monitorHeight = area.bottom - area.top;

        UINT dpi = GetMonitorDpi(monitor);
        float scale = dpi / (float)USER_DEFAULT_SCREEN_DPI;

        if (window.desc.width == 0 || window.desc.height == 0)
        {
            window.desc.width = int(monitorWidth * window.desc.sizeRatio / scale);
            window.desc.height = int(monitorHeight * window.desc.sizeRatio / scale);
        }

        float sizeScale = window.desc.scaleToMonitor ? scale : 1.0f;
        int width = int(window.desc.width * sizeScale);
        int height = int(window.desc.height * sizeScale);
        ClientToWindowSize(window.desc, dpi, width, height);

        int x = window.desc.centered ? area.left + (monitorWidth - width) / 2 : CW_USEDEFAULT;
        int y = window.desc.centered ? area.top + (monitorHeight - height) / 2 : CW_USEDEFAULT;

        ArenaScope scratch(ScratchBegin());
        const wchar_t* title = PushWide(scratch, window.desc.title);

        DWORD style = GetStyle(window.desc);
        HWND hWnd = CreateWindowExW(WS_EX_APPWINDOW, c_WindowClassName, title, style, x, y, width, height, nullptr, nullptr, instance, &window);
        ASSERT(hWnd);
        ++g_WindowCount;

        // the caller's string may not outlive this call, and Windows keeps its own copy of the title
        window.desc.title = "";

        // recalculate the frame, the first WM_NCCALCSIZE does not remove the caption
        SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        UpdateTheme(window);

        if (window.desc.fullScreen)
            SetFullScreen(window, true);

        state->ready = true;
        state->showMaximized = window.desc.maximized && !window.desc.fullScreen;

        if (window.desc.startVisible)
            ShowWindow(window);

        int clientWidth, clientHeight;
        GetWindowClientSize(hWnd, clientWidth, clientHeight);
        window.desc.width = clientWidth;
        window.desc.height = clientHeight;
        window.desc.swapChainDesc.backBufferWidth = clientWidth;
        window.desc.swapChainDesc.backBufferHeight = clientHeight;

        // events start after creation, the application sets its callback after InitWindow returns
        state->dispatch = window.desc.setCallbacks;
        if (window.desc.setCallbacks)
            DragAcceptFiles(hWnd, TRUE);

        ApplicationContext& context = GetAppContext();
        ArenaArrayInsert(context.windows, context.windows.count, &window);

        // the main window is created before the device, the application creates its swap chain
        if (!ArrayEmpty(context.managers))
            window.swapChain = GPU::CreateSwapChain(*GPU::GetDeviceManager(), window.desc.swapChainDesc, window.handle);
    }

    void DestroyWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();

        // the window may never have been opened
        ArenaArray<Window*>& windows = GetAppContext().windows;
        for (size_t i = 0; i < windows.count; i++)
        {
            if (windows[i] == &window)
            {
                ArenaArrayRemove(windows, i);
                break;
            }
        }

        window.framebuffer = nullptr;
        DestroySwapChain(window.swapChain);
        window.swapChain = nullptr;

        if (!window.handle)
            return;

        WindowState* state = (WindowState*)window.platform;
        window.platform = nullptr; // no more handling of messages for this window

        if (GetAppContext().inputWindow == &window)
            GetAppContext().inputWindow = &GetAppContext().mainWindow;

        ClipCursor(nullptr);
        ::DestroyWindow((HWND)window.handle);
        window.handle = nullptr;
        delete state;

        if (--g_WindowCount == 0)
        {
            DeleteFiber(g_MessageFiber);
            g_MessageFiber = nullptr;

            HINSTANCE instance = GetModuleHandleW(nullptr);
            UnregisterClassW(c_WindowClassName, instance);
        }
    }

    void SetWindowTitle(Window& window, StringView title)
    {
        ArenaScope scratch(ScratchBegin());
        SetWindowTextW((HWND)window.handle, PushWide(scratch, title));
    }

    void MaximizeWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        ::ShowWindow((HWND)window.handle, SW_MAXIMIZE);
    }

    void MinimizeWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        ::ShowWindow((HWND)window.handle, SW_MINIMIZE);
    }

    void RestoreWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        ::ShowWindow((HWND)window.handle, SW_RESTORE);
    }

    bool IsWindowMaximized(const Window& window) { return IsZoomed((HWND)window.handle); }
    bool IsWindowMinimized(const Window& window) { return IsIconic((HWND)window.handle); }
    bool IsWindowFocused(const Window& window) { return GetActiveWindow() == (HWND)window.handle; }

    void ToggleWindowFullScreen(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        SetFullScreen(window, !window.desc.fullScreen);
    }

    void FocusWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        BringWindowToTop((HWND)window.handle);
        SetForegroundWindow((HWND)window.handle);
        SetFocus((HWND)window.handle);
    }

    void ShowWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();

        WindowState& state = *(WindowState*)window.platform;
        ::ShowWindow((HWND)window.handle, state.showMaximized ? SW_SHOWMAXIMIZED : SW_SHOW);
        state.showMaximized = false;
    }

    void HideWindow(Window& window)
    {
        CORE_PROFILE_FUNCTION();
        ::ShowWindow((HWND)window.handle, SW_HIDE);
    }

    Math::float2 GetWindowContentScale(const Window& window)
    {
        CORE_PROFILE_FUNCTION();

        float scale = GetDpiForWindow((HWND)window.handle) / (float)USER_DEFAULT_SCREEN_DPI;
        return { scale, scale };
    }

    void GetWindowClientSize(void* windowHandle, int& width, int& height)
    {
        RECT rect = {};
        GetClientRect((HWND)windowHandle, &rect);
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }

    void PollWindowEvents()
    {
        SwitchToFiber(g_MessageFiber);

        HWND active = GetActiveWindow();
        Window& mainWindow = GetAppContext().mainWindow;
        if (g_GamepadsChanged)
            RefreshGamepads(mainWindow.platform ? &mainWindow : nullptr);

        Window& window = *GetAppContext().inputWindow;

        if (!window.handle || active != (HWND)window.handle)
            return;

        // only one release is sent when both shift or super keys are held
        static const struct { Key key; int virtualKey; } c_Keys[] = {
            { Key_LeftShift, VK_LSHIFT }, { Key_RightShift, VK_RSHIFT },
            { Key_LeftSuper, VK_LWIN }, { Key_RightSuper, VK_RWIN },
        };

        WindowState& state = *(WindowState*)window.platform;
        for (const auto& entry : c_Keys)
        {
            bool down = GetKeyState(entry.virtualKey) & 0x8000;
            if (state.keys[entry.key] && !down)
                SetKey(window, entry.key, false);
        }

        // keep a disabled cursor away from the edges
        if (window.inputData.cursor.mode == Cursor::Mode_Disabled)
        {
            POINT point;
            GetCursorPos(&point);
            ScreenToClient(active, &point);

            int width, height;
            GetWindowClientSize(active, width, height);
            if (point.x != width / 2 || point.y != height / 2)
                ApplyCursorClip(window);
        }
    }

    double Application::GetTime()
    {
        struct Clock
        {
            LARGE_INTEGER frequency, start;
            Clock() { QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&start); }
        };
        static const Clock s_Clock;

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return double(now.QuadPart - s_Clock.start.QuadPart) / double(s_Clock.frequency.QuadPart);
    }

    bool Input::IsKeyDown(const Key key)
    {
        WindowState* state = (WindowState*)GetAppContext().inputWindow->platform;
        return state && key < Key_Count && state->keys[key];
    }

    bool Input::IsMouseButtonDown(const MouseKey button)
    {
        WindowState* state = (WindowState*)GetAppContext().inputWindow->platform;
        return state && button < MouseKey_Count && state->mouseButtons[button];
    }

    Math::float2 Input::GetMousePosition()
    {
        Window& window = *GetAppContext().inputWindow;
        WindowState& state = *(WindowState*)window.platform;

        POINT point = state.virtualCursor;
        if (window.inputData.cursor.mode != Cursor::Mode_Disabled)
        {
            GetCursorPos(&point);
            ScreenToClient((HWND)window.handle, &point);
        }

        return { float(point.x), float(point.y) };
    }

    void Input::SetCursorMode(Cursor::Mode mode)
    {
        Window& window = *GetAppContext().inputWindow;
        WindowState& state = *(WindowState*)window.platform;
        Cursor::Mode previous = window.inputData.cursor.mode;
        if (mode == previous)
            return;

        if (mode == Cursor::Mode_Disabled)
        {
            GetCursorPos(&state.restoreCursor);
            state.virtualCursor = state.restoreCursor;
            ScreenToClient((HWND)window.handle, &state.virtualCursor);
        }

        window.inputData.cursor.mode = mode;
        ApplyCursorClip(window);

        if (previous == Cursor::Mode_Disabled)
            SetCursorPos(state.restoreCursor.x, state.restoreCursor.y);

        if (state.hovered)
        {
            HCURSOR cursor = mode == Cursor::Mode_Normal ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr;
            SetCursor(cursor);
        }
    }

    bool GetGamepadState(Joystick id, GamepadState& result)
    {
        // in the order of GamepadButton, XInput does not report the guide button
        static const WORD c_Buttons[GamepadButton_Count] = {
            0,
            XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_BACK,
            XINPUT_GAMEPAD_START, 0, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB,
            XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT,
        };

        uint32 slot = (uint32)id - Joystick_0;
        if (slot >= c_GamepadSlotCount || !((g_GamepadMask >> slot) & 1u))
            return false;

        XINPUT_STATE state;
        if (XInputGetState(slot, &state) != ERROR_SUCCESS)
        {
            g_GamepadsChanged = true;
            return false;
        }

        const XINPUT_GAMEPAD& pad = state.Gamepad;
        for (uint32 i = 0; i < GamepadButton_Count; i++)
            result.buttons[i] = (pad.wButtons & c_Buttons[i]) != 0;

        auto normalize = [](SHORT value) { return value < -32767 ? -1.0f : value / 32767.0f; };

        // down is positive
        result.leftStick = Math::float2(normalize(pad.sThumbLX), -normalize(pad.sThumbLY));
        result.rightStick = Math::float2(normalize(pad.sThumbRX), -normalize(pad.sThumbRY));
        return true;
    }

    #undef WINDOW_EVENT
}

#pragma endregion

//////////////////////////////////////////////////////////////////////////
// FileDialog
//////////////////////////////////////////////////////////////////////////

static bool ShowFileDialog(Arena* arena, REFCLSID type, DWORD options, std::initializer_list<Pair<StringView, StringView>> filters, StringView& path)
{
    ArenaScope scratch(ScratchBegin(arena));

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE)
        return false;

    bool picked = false;
    {
        Microsoft::WRL::ComPtr<IFileDialog> dialog;
        HRESULT result = CoCreateInstance(type, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dialog));
        if (SUCCEEDED(result))
        {
            static constexpr UINT c_MaxFilters = 32;
            ASSERT(filters.size() <= c_MaxFilters);

            COMDLG_FILTERSPEC specs[c_MaxFilters];
            UINT count = 0;

            for (const Pair<StringView, StringView>& filter : filters)
            {
                if (count == c_MaxFilters)
                    break;

                // "png,jpg" to "*.png;*.jpg"
                char* pattern = PushArray<char>(scratch, filter.second.size * 3 + 3);
                size_t length = 0;
                pattern[length++] = '*';
                pattern[length++] = '.';
                for (char ch : filter.second)
                {
                    if (ch == ',')
                    {
                        pattern[length++] = ';';
                        pattern[length++] = '*';
                        pattern[length++] = '.';
                    }
                    else
                        pattern[length++] = ch;
                }

                specs[count] = { PushWide(scratch, filter.first), PushWide(scratch, StringView(pattern, length)) };
                count++;
            }

            if (count)
            {
                dialog->SetFileTypes(count, specs);

                const StringView first = filters.begin()->second;
                dialog->SetDefaultExtension(PushWide(scratch, StrSubstr(first, 0, StrFind(first, ","))));
            }

            DWORD current = 0;
            dialog->GetOptions(&current);
            dialog->SetOptions(current | options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);

            result = dialog->Show((HWND)Core::Application::GetWindow().handle);

            Microsoft::WRL::ComPtr<IShellItem> item;
            if (SUCCEEDED(result))
                result = dialog->GetResult(&item);

            PWSTR selected = nullptr;
            if (SUCCEEDED(result))
                result = item->GetDisplayName(SIGDN_FILESYSPATH, &selected);

            if (SUCCEEDED(result))
            {
                path = PushUtf8(arena, selected, WideLength(selected));
                CoTaskMemFree(selected);
                picked = true;
            }
        }

        if (FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_CANCELLED))
            LOG_ERROR("File dialog failed: 0x%08x", (unsigned)result);
    }

    if (SUCCEEDED(init))
        CoUninitialize();

    return picked;
}

bool Core::FileDialog::OpenFile(Arena* arena, std::initializer_list<Pair<StringView, StringView>> filters, StringView& path)
{
    return ShowFileDialog(arena, CLSID_FileOpenDialog, FOS_FILEMUSTEXIST, filters, path);
}

bool Core::FileDialog::SaveFile(Arena* arena, std::initializer_list<Pair<StringView, StringView>> filters, StringView& path)
{
    return ShowFileDialog(arena, CLSID_FileSaveDialog, FOS_OVERWRITEPROMPT, filters, path);
}

bool Core::FileDialog::SelectFolder(Arena* arena, StringView& path)
{
    return ShowFileDialog(arena, CLSID_FileOpenDialog, FOS_PICKFOLDERS, {}, path);
}
