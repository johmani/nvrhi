local dir = _SCRIPT_DIR
local name = path.getname(dir)

if RootDir == nil then
    RootDir = path.getabsolute("../..")
    HeaderPath = RootDir .. "/Libs/nvrhi.h"
    EngineHeaderPath = RootDir .. "/Libs/engine.h"
    Build = dofile(RootDir .. "/build.lua")
    binOutputDir = dir .. "/Build/%{Build.capitalize(cfg.system)}-%{cfg.architecture}/%{cfg.buildcfg}/Bin"
    IntermediatesOutputDir = dir .. "/Build/Intermediates/%{Build.capitalize(cfg.system)}-%{cfg.architecture}/%{cfg.buildcfg}/%{prj.name}"
    Build.workspace(name, { startproject = name, location = "Build" })
end

project (name)
    kind "WindowedApp"
    language "C++"
    cppdialect "C++latest"
    rtti "Off"
    exceptionhandling "Off"
    defines { "ENABLE_MESSAGE" }
    debugdir (dir)
    if NoCRT then
        Build.noCRT()
    else
        filter "configurations:not Dist"
            entrypoint "mainCRTStartup" -- the engine provides main, Dist uses WinMain
        filter {}
    end
    targetdir (binOutputDir)
    objdir (IntermediatesOutputDir)

    local libsDir = RootDir .. "/Libs"
    includedirs { libsDir, dir }
    files { HeaderPath, EngineHeaderPath, libsDir .. "/Camera.h", libsDir .. "/Tiny2D/**.h", libsDir .. "/Tiny2D/Shaders/**.hlsl", dir .. "/**.h", dir .. "/**.cpp" }

    filter "system:windows"
        systemversion "latest"
    filter {}

    Build.shaders {
        api = { D3D11 = true },
        src = libsDir .. "/Tiny2D/Shaders",
        cache = libsDir .. "/Tiny2D/Embeded",
        flags = "--header",
        shaderMake = RootDir .. "/ThirdParty/ShaderMake/ShaderMake",
    }
