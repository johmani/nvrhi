local dir = _SCRIPT_DIR
local name = path.getname(dir)

project (name)
    kind "WindowedApp"
    cppdialect "C++20"
    debugdir (dir)
    targetdir (binOutputDir)
    objdir (IntermediatesOutputDir)
    if NoCRT then Build.NoCRT() end

    includedirs {
        LibsDir,
        dir,
    }

    files {
        dir .. "/premake5.lua",
        LibsDir .. "/**.h",
        dir .. "/**.h",
        dir .. "/**.cpp",
        dir .. "/Shaders/**.hlsl",
    }

    Build.Shaders {
        api = { D3D11 = true },
        src = dir .. "/Shaders",
        cache = dir .. "/Embeded",
        flags = "--header",
    }
