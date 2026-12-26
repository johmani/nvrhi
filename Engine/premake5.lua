project "Core"
    language "C++"
    cppdialect "C++latest"
    implibdir "%{cfg.objdir}"
    objdir (IntermediatesOutputDir)

    ProjectKind("SharedLib")
    filter "kind:SharedLib"
        targetdir (binOutputDir)
        defines { 
            "CORE_AS_SHAREDLIB",
            "CORE_BUILD",
            "SIMDJSON_BUILDING_WINDOWS_DYNAMIC_LIBRARY",
        }
    filter "kind:StaticLib"
        targetdir (libOutputDir)
    filter {}
    
    files {

        "Private/Core/**.cpp",
        "Private/Core/**.h",

        "Public/**.h",

        "*.lua",

        "%{IncludeDir.simdjson}/**.cpp",
    }

    defines {

        --"CORE_FORCE_DISCRETE_GPU",
        "GLFW_INCLUDE_NONE",
        "_CRT_SECURE_NO_WARNINGS",
        "_SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING",
    }

    filter "options:nvrhi-kind=SharedLib"
        defines { "NVRHI_SHARED_LIBRARY_INCLUDE" }
    filter "options:glfw-kind=SharedLib"
        defines { "GLFW_DLL" }
    filter {}


    includedirs {

        "Public",
        "%{IncludeDir.glfw}",
        "%{IncludeDir.taskflow}",
        "%{IncludeDir.nvrhi}",
        "%{IncludeDir.Vulkan_Headers}",
        "%{IncludeDir.ShaderMake}",
        "%{IncludeDir.simdjson}",
    }

    if Lib.enableNFDE then
        links { "NFDE" }
        includedirs { "%{IncludeDir.NFDE}" }
        defines { "CORE_ENABLE_FILE_DIALOG_API" }
    end

    if Lib.enableStbImage then
        includedirs { "%{IncludeDir.stb_image}" }
        defines { "CORE_ENABLE_IMAGE_API" }
    end

    if Lib.enableMiniz then
        includedirs { "%{IncludeDir.miniz}" }
        defines { "CORE_ENABLE_ZIP_API" }
    end

    links {

        "glfw",
        "nvrhi",
        "ShaderMakeBlob",
    }

    filter "system:windows"
        systemversion "latest"
        files { "Private/Platform/WindowsPlatform.cpp" }

        if RHI.enableD3D11 then
            defines { "NVRHI_HAS_D3D11" }
        end

        if RHI.enableD3D12 then
            defines { "NVRHI_HAS_D3D12" }
        end

        if RHI.enableVulkan then
            defines { "NVRHI_HAS_VULKAN" }
            files { "Private/Platform/VulkanDeviceManager.cpp" }
        end

    filter "system:linux"
        systemversion "latest"
        files { "Private/LinuxPlatform.cpp" }

        if RHI.enableVulkan then
            defines { "NVRHI_HAS_VULKAN" }
            files { "Private/Platform/VulkanDeviceManager.cpp" }
        end


    filter "configurations:Debug"
        defines "CORE_DEBUG"

    filter "configurations:Release"
        defines "CORE_RELEASE"

    filter "configurations:Profile"
        defines { "CORE_PROFILE", "TRACY_ENABLE" }
        files { "%{IncludeDir.tracy}/TracyClient.cpp" }
        includedirs { "%{IncludeDir.tracy}" }

    filter { "configurations:Profile", "options:Core-kind=SharedLib" }
        defines { "TRACY_EXPORTS" }

    filter "configurations:Dist"
        defines "CORE_DIST"
