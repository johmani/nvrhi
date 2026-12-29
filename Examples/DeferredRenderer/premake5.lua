local dir = _SCRIPT_DIR
local name = path.getname(dir)

if RootDir == nil then
    RootDir = path.getabsolute("../..")
    HeaderPath = RootDir .. "/Libs/nvrhi.h"
    Build = dofile(RootDir .. "/build.lua")
    binOutputDir = dir .. "/Build/%{Build.capitalize(cfg.system)}-%{cfg.architecture}/%{cfg.buildcfg}/Bin"
    IntermediatesOutputDir = dir .. "/Build/Intermediates/%{Build.capitalize(cfg.system)}-%{cfg.architecture}/%{cfg.buildcfg}/%{prj.name}"
    Build.workspace(name, { startproject = name, location = "Build", noCRT = true })
end

project (name)
    kind "WindowedApp"
    language "C++"
    cppdialect "C++20"
    rtti "Off"
    exceptionhandling "Off"
    debugdir (dir)
    if NoCRT then Build.noCRT() end
    targetdir (binOutputDir)
    objdir (IntermediatesOutputDir)

    includedirs { RootDir .. "/Libs", dir }
    files { HeaderPath, dir .. "/**.h", dir .. "/**.cpp", dir .. "/Shaders/**.hlsl" }

    filter "system:windows"
        systemversion "latest"
    filter {}

    Build.shaders {
        api = { D3D11 = true },
        src = dir .. "/Shaders",
        cache = dir .. "/Embeded",
        flags = "--header",
        shaderMake = RootDir .. "/ThirdParty/ShaderMake/ShaderMake",
    }
