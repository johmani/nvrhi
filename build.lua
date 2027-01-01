local Build = {}
local rootDir = _SCRIPT_DIR

function Build.capitalize(str)
    return str:sub(1, 1):upper() .. str:sub(2)
end

function Build.findMSBuild()
    local vswhere = (os.getenv("ProgramFiles(x86)") or "") .. "\\Microsoft Visual Studio\\Installer\\vswhere.exe"
    if os.isfile(vswhere) then
        local out, code = os.outputof('"' .. vswhere .. '" -latest -requires Microsoft.Component.MSBuild -find MSBuild\\**\\Bin\\MSBuild.exe')
        if code == 0 and out and #out > 0 then
            local line = out:match("([^\r\n]+)")
            if line and os.isfile(line) then return line end
        end
    end
    return "msbuild"
end

function Build.findSdkTool(name)
    local versions = os.matchdirs("C:/Program Files (x86)/Windows Kits/10/bin/*")
    table.sort(versions, function(a, b) return a > b end)
    for _, dir in ipairs(versions) do
        local toolPath = dir .. "/x64/" .. name
        if os.isfile(toolPath) then return toolPath end
    end
    return nil
end

function Build.findFxc()
    return Build.findSdkTool("fxc.exe")
end

function Build.findDxc()
    return Build.findSdkTool("dxc.exe")
end

function Build.noCRT(isLib)
    defines "NO_CRT"
    flags { "NoBufferSecurityCheck", "NoRuntimeChecks" }
    justmycode "Off"
    buildoptions { "/Zc:threadSafeInit-", "/Gs1048576" }
    if not isLib then
        linkoptions {
            "/STACK:1048576,1048576",
            "/NODEFAULTLIB:libcmt.lib", "/NODEFAULTLIB:libcmtd.lib",
            "/NODEFAULTLIB:msvcrt.lib", "/NODEFAULTLIB:msvcrtd.lib",
        }
    end
end

function Build.workspace(name, opts)
    opts = opts or {}
    workspace (name)
        if opts.startproject then startproject (opts.startproject) end
        staticruntime "on"
        flags { "MultiProcessorCompile" }
        configurations { "Debug", "Release", "Profile", "Dist" }
        location (opts.location or "Build")

        filter "system:windows"
            architecture "x86_64"
            buildoptions { "/utf-8" }
        filter "configurations:Debug"
            optimize "Off"
            symbols "On"
            runtime "Debug"
            defines "BUILD_DEBUG"
        filter "configurations:Release"
            optimize "On"
            symbols "Off"
            runtime "Release"
            defines "BUILD_RELEASE"
            buildoptions { "/Gw" }
        filter "configurations:Profile"
            optimize "On"
            symbols "On"
            runtime "Release"
            defines "BUILD_PROFILE"
        filter "configurations:Dist"
            optimize "Size"
            symbols "Off"
            runtime "Release"
            defines { "BUILD_DIST", "NDEBUG" }
            buildoptions { "/Gw" }
        -- Tracy is used only when it is present
        local tracy = path.join(rootDir, "ThirdParty/tracy/public")
        if os.isdir(tracy) then
            filter "configurations:Profile"
                defines "TRACY_ENABLE"
                includedirs { tracy }
                files { tracy .. "/TracyClient.cpp" }
        end
        filter {}

        if opts.noCRT then
            Build.noCRT()
        end
end

function Build.shaders(opts)
    local ext = (os.host() == "windows") and ".exe" or ""
    local sm = opts.shaderMake .. ext
    local cfg = path.join(opts.src, "shaders.cfg")
    local dxc = opts.dxc and (opts.dxc .. ext) or Build.findDxc() or "dxc"
    local fxc = opts.fxc or Build.findFxc()
    local inc = ""
    for _, d in ipairs(opts.includeDirs or {}) do
        inc = inc .. ' -I "' .. d .. '"'
    end
    local sep = (os.host() == "windows") and " && " or " ; "
    local api = opts.api or { D3D11 = true }

    local conf = {}
    if api.VULKAN then
        table.insert(conf, { out = "spirv", args = '--platform SPIRV --vulkanVersion 1.2 --tRegShift 0 --sRegShift 128 --bRegShift 256 --uRegShift 384 -D SPIRV --compiler "' .. dxc .. '"' })
    end
    if os.host() == "windows" then
        if api.D3D11 and fxc then
            table.insert(conf, { out = "dxbc", args = '--platform DXBC --shaderModel 6_6 --compiler "' .. fxc .. '"' })
        end
        if api.D3D12 then
            table.insert(conf, { out = "dxil", args = '--platform DXIL --shaderModel 6_6 --compiler "' .. dxc .. '"' })
        end
    end

    local cmds = {}
    for _, c in ipairs(conf) do
        table.insert(cmds, string.format(
            '"%s" --config "%s"%s --outputExt .bin --colorize --verbose --out "%s" %s %s',
            sm, cfg, inc, path.join(opts.cache, c.out), opts.flags or "", c.args))
    end

    filter "files:**.hlsl"
        buildcommands { table.concat(cmds, sep) }
        buildoutputs { "%{cfg.objdir}/shaders.stamp" }
    filter {}
end

return Build
