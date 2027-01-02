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
        LibsDir .. "/**.h",
        LibsDir .. "/Tiny2D/Shaders/**.hlsl",
        dir .. "/**.h",
        dir .. "/**.cpp",
        dir .. "/*.lua",
    }

    Build.Shaders {
        api = { D3D11 = true },
        src = LibsDir .. "/Tiny2D/Shaders",
        cache = LibsDir .. "/Tiny2D/Embeded",
        flags = "--header",
    }
