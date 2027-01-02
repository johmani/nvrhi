local dir = _SCRIPT_DIR
local name = path.getname(dir)

project (name)
    kind "WindowedApp"
    cppdialect "C++latest"
    debugdir (dir)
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
