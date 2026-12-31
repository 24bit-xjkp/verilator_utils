rule("verilator_include", function ()
    on_config(function (target)
        local verilator = import("utils").verilator_installdir(target)
        if verilator then
            target:add("includedirs", path.join(verilator, "include"), { public = true })
        end
    end)
end)

rule("verilator_source", function ()
    on_config(function (target)
        if get_config("trace_support_fst") then
            target:add("packages", "zlib", "lz4")
        end
        local verilator = import("utils").verilator_installdir(target)
        if verilator then
            local trace_file = get_config("trace_support_fst") and "verilated_fst_c.cpp" or "verilated_vcd_c.cpp"
            local files = { "verilated.cpp", "verilated_threads.cpp", "verilated_cov.cpp", trace_file }
            for _, runtime in ipairs(files) do
                target:add("files", path.join(verilator, "include", runtime), { warnings = "none" })
            end
        end
    end)
end)

rule("enable_sanitizer", function ()
    on_load(function (target)
        if get_config("use_sanitizer") then
            target:set("policy", "build.sanitizer.address", true)
            target:set("policy", "build.sanitizer.undefined", true)
            if get_config("asan uas support") then
                target:add("cxflags", "-fsanitize-address-use-after-scope")
            end
        end
    end)
end)

rule("enable_lto", function ()
    on_load(function (target)
        if get_config("use_lto") then
            target:set("policy", "build.optimization.lto", true)
        end
    end)
end)

-- 通过python.args.file_path为位于file_path的脚本添加命令行参数
-- file_path是脚本文件相对于项目根目录的相对路径
rule("python", function ()
    set_extensions(".py")

    before_prepare_files(function (target, jobgraph, sourcebatch, _)
        import("lib.detect.find_tool")
        import("utils.progress")
        import("core.project.depend")

        local python = assert(find_tool("python"), "python not found!").program
        local autogen_dir = path.join(target:autogendir(), "rules", "python")
        local scan_deps = path.join("script", "scan_deps.py")
        local group_name = target:name() .. "/python"

        jobgraph:group(group_name, function ()
            for _, sourcefile in ipairs(sourcebatch.sourcefiles) do
                local job_name = target:name() .. "/" .. sourcefile
                jobgraph:add(job_name, function (_, _, jobopt)
                    local args = target:values("python.args." .. sourcefile) or {}
                    local depvalues = { python, args }
                    local dependfile = path.join(autogen_dir, sourcefile .. ".d")
                    local scan_deps_file = path.join(autogen_dir, sourcefile .. "_scan_deps.d")
                    local scan_deps_args = { scan_deps, "-o", scan_deps_file, sourcefile }
                    local dependinfo = depend.load(dependfile) or {}
                    local sourcefiles = dependinfo.files or table.wrap(sourcefile)
                    local is_changed_opt = { lastmtime = os.mtime(dependfile), files = sourcefiles, values = depvalues }
                    if target:is_rebuilt() or depend.is_changed(dependinfo, is_changed_opt) then
                        progress.set_target(jobopt.progress, target)
                        progress.show(jobopt.progress, "${clear}generating.python.deps %s", sourcefile)
                        os.vrunv(python, scan_deps_args)
                        sourcefiles = string.split(io.readfile(scan_deps_file), "\n")
                        progress.show(jobopt.progress, "${color.build.object}executing.python %s", sourcefile)
                        os.vrunv(python, table.join(sourcefile, args))
                        depend.save({ files = sourcefiles, values = depvalues }, dependfile)
                    end
                end)
            end
        end)
    end, { jobgraph = true })
end)

rule("coverage", function ()
    on_load(function (target)
        if is_mode("debug") then
            local gcc_options = { "--coverage" }
            local clang_options = { "-fprofile-instr-generate", "-fcoverage-mapping", "-fcoverage-mcdc" }
            local is_gcc = string.find(get_config("toolchain") or "", "gcc", 1, true) ~= nil
            local options = is_gcc and gcc_options or clang_options
            target:add("cxflags", options, { force = true })
            target:add("ldflags", options, { force = true })
            target:add("shflags", options, { force = true })
            target:set("policy", "build.ccache", is_gcc)
            if not is_gcc then
                target:set("runenv", "LLVM_PROFILE_FILE", target:name() .. ".profraw")
            end
        end
    end)
end)

rule("fuzzer", function ()
    add_deps("coverage")
    on_load(function (target)
        if is_mode("debug") then
            target:set("optimize", "fast")
        end
        target:add("cxflags", "-fsanitize=fuzzer-no-link", { force = true })
        target:add("ldflags", "-fsanitize=fuzzer-no-link", { force = true })
        target:add("shflags", "-fsanitize=fuzzer-no-link", { force = true })
        target:add("syslinks", "clang_rt.fuzzer_no_main")
    end)
end)
