newoption {
    trigger = "name",
    value = "NAME",
    description = "Project name for the newproject action",
}

newoption {
    trigger = "out",
    value = "DIR",
    description = "Parent output directory for the newproject action (defaults to parent of NVRHI)",
}

local function CopyFileChecked(src, dst)
    os.mkdir(path.getdirectory(dst))
    local ok, err = os.copyfile(src, dst)
    if not ok then
        error("Could not copy " .. src .. " to " .. dst .. ": " .. tostring(err))
    end
end

local function CopyDirContents(srcDir, dstDir)
    local files = os.matchfiles(srcDir .. "/**")
    for _, src in ipairs(files) do
        local rel = path.getrelative(srcDir, src)
        CopyFileChecked(src, path.join(dstDir, rel))
    end
end

newaction {
    trigger = "newproject",
    description = "Generate a standalone project using the single-header libs (--name=MyApp [--out=Dir])",
    execute = function()
        local name = _OPTIONS["name"]
        if not name or #name == 0 then
            print("error      : --name is required (e.g. premake5 newproject --name=MyApp)")
            os.exit(1)
        end

        local parentDir = _OPTIONS["out"]
        if not parentDir or #parentDir == 0 then
            parentDir = path.getdirectory(RootDir)
        end
        local dstDir = path.join(parentDir, name)
        if os.isdir(dstDir) then
            print("error      : destination already exists: " .. dstDir)
            os.exit(1)
        end

        AmalgamateCore()
        Amalgamate()
        AmalgamateEngine()

        local srcDir = path.join(dstDir, "Source")
        local thirdPartyDir = path.join(dstDir, "ThirdParty")
        local scriptsDir = path.join(dstDir, "Scripts")

        os.mkdir(srcDir)
        os.mkdir(thirdPartyDir)
        os.mkdir(scriptsDir)

        -- Copy Libs/* into ThirdParty/
        CopyDirContents(LibsDir, thirdPartyDir)

        -- Copy ShaderMake and premake tools
        local shaderMakeExe = path.join(RootDir, "ThirdParty/ShaderMake/ShaderMake.exe")
        if os.isfile(shaderMakeExe) then
            CopyFileChecked(shaderMakeExe, path.join(thirdPartyDir, "ShaderMake/ShaderMake.exe"))
        end
        local premakeExe = path.join(RootDir, "ThirdParty/premake/premake5.exe")
        if os.isfile(premakeExe) then
            CopyFileChecked(premakeExe, path.join(thirdPartyDir, "premake/premake5.exe"))
        end

        -- Source/main.cpp
        local mainCpp = string.format([[
#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT
#include "engine.h"

struct AppLayer : Core::Layer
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
    desc.windowDesc.title = "%s";
    desc.windowDesc.width = 1280;
    desc.windowDesc.height = 720;
    desc.commandLineArgs = args;

    Core::ApplicationContext* app = new Core::ApplicationContext(desc);
    AppLayer* layer = new AppLayer();
    Core::Application::PushLayer(layer);
    return app;
}
]], name)
        local ok, err = io.writefile(path.join(srcDir, "main.cpp"), mainCpp)
        if not ok then error("Could not write main.cpp: " .. tostring(err)) end

        -- Scripts/generate.bat
        local generateBat = [[@echo off
cd /d "%~dp0.."

set "PREMAKE=%~dp0..\ThirdParty\premake\premake5.exe"
if not exist "%PREMAKE%" set "PREMAKE=premake5"

set "ACTION=%*"
if defined ACTION goto run
set "ACTION=vs2022"

:run
"%PREMAKE%" %ACTION%
set "ERR=%errorlevel%"
if not "%ERR%"=="0" (
    echo failed ^(exit %ERR%^)
    pause
)
exit /b %ERR%
]]
        ok, err = io.writefile(path.join(scriptsDir, "generate.bat"), generateBat)
        if not ok then error("Could not write generate.bat: " .. tostring(err)) end

        -- Single premake5.lua embedding Build helpers from build.lua
        local buildLua = ReadSource("build.lua"):gsub("^local Build = {}", "Build = {}", 1):gsub("\nreturn%s+Build%s*$", "\n")
        local projectLua = string.format([[
-------------------------------------------------------------------------------------
-- Build helpers
-------------------------------------------------------------------------------------
%s
-------------------------------------------------------------------------------------
-- Args
-------------------------------------------------------------------------------------
RootDir = _MAIN_SCRIPT_DIR
LibsDir = RootDir .. "/ThirdParty"
ShaderMakePath = RootDir .. "/ThirdParty/ShaderMake/ShaderMake"

-- true: no C runtime, false: use the static C runtime
NoCRT = true

-------------------------------------------------------------------------------------
-- Workspace & Project
-------------------------------------------------------------------------------------
Build.Workspace("%s", {
    startproject = "%s",
    location = "Build",
})

project "%s"
    kind "WindowedApp"
    cppdialect "C++latest"
    debugdir (RootDir)
    targetdir (binOutputDir)
    objdir (IntermediatesOutputDir)
    if NoCRT then
        Build.NoCRT()
    else
        filter "configurations:not Dist"
            entrypoint "mainCRTStartup" -- the engine provides main, Dist uses WinMain
        filter {}
    end

    defines {
        "ENABLE_MESSAGE",
    }

    includedirs {
        LibsDir,
        RootDir .. "/Source",
    }

    files {
        RootDir .. "/premake5.lua",
        LibsDir .. "/**.h",
        RootDir .. "/Source/**.h",
        RootDir .. "/Source/**.cpp",
    }
]], buildLua, name, name, name)
        ok, err = io.writefile(path.join(dstDir, "premake5.lua"), projectLua)
        if not ok then error("Could not write premake5.lua: " .. tostring(err)) end

        print("created    : " .. dstDir)
    end
}
