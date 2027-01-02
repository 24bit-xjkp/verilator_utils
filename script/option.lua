option("use_sanitizer", function ()
    set_default(false)
    set_description("启用清洁器支持")
end)

local std_harden_defines = {
    "_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_" .. (is_mode("debug") and "DEBUG" or "FAST"), "_GLIBCXX_ASSERTIONS"
}

option("use_std_harden", function ()
    set_default(true)
    set_description("启用C++标准库硬化")
    add_defines(std_harden_defines)
end)

option("use_lto", function ()
    set_default(false)
    set_description("启用链接时优化")
end)

option("trace_support_fst", function ()
    set_default(true)
    set_description("启用FST波形支持，依赖zlib和zstd")
end)

option("target kind", function ()
    set_values(false)
    set_showmenu(false)
    set_description([[检查目标类型，只支持static和shared]])

    on_check(function (option)
        local kind = get_config("kind")
        assert(kind == "static" or kind == "shared", [[不支持的目标类型: %s]], kind)
        option:enable(true)
    end)
end)

option("with_main", function ()
    set_default(true)
    set_description("开启main函数支持")
end)

option("64bit platform", function ()
    set_showmenu(false)
    set_description("判断目标平台是否为64位平台")

    add_cxxsnippets("sizeof(void*)", "static_assert(sizeof(void*) == 8);")
    after_check(function (option)
        assert(option:enabled(), "只支持64位平台")
    end)
end)

option("enable_test", function ()
    set_default(true)
    set_description("启用测试目标，是测试的总开关")
end)

option("visualize", function ()
    set_default(true)
    set_description("启用Python脚本中的可视化支持")
end)

option("asan uas support", function ()
    set_showmenu(false)
    set_description("启用ASan的Use-After-Scope检查")

    on_check(function (option)
        option:enable(import("core.tool.compiler").has_flags("cxx", "-fsanitize-address-use-after-scope"))
    end)
end)

option("enable_fuzz", function ()
    set_default(true)
    set_description("启用模糊测试目标")
end)

option("libFuzzer support", function ()
    set_showmenu(false)
    set_description("工具链是否支持libFuzze")

    on_check(function (option)
        option:enable(import("core.tool.compiler").has_flags("cxx", "-fsanitize=fuzzer-no-link"))
    end)
end)

option("enable fuzz", function ()
    set_showmenu(false)
    add_deps("libFuzzer support")
    set_description("启用模糊测试支持")

    on_check(function (option)
        if get_config("enable_fuzz") then
            option:enable(true)
            if not get_config("libFuzzer support") then
                cprint([[${color.warning}当前工具链不支持libFuzzer，忽略"enable_fuzz"选项]])
                option:enable(false)
            end
            if not get_config("enable_test") then
                cprint([[${color.warning}未启用"enable_test"选项，忽略"enable_fuzz"选项]])
                option:enable(false)
            end
        end
    end)
end)

option("fuzz_time", function ()
    set_default(120)
    set_description("每个模糊测试目标的最大执行时间")
end)

option("fuzz_parallel", function ()
    set_default(2)
    set_description("每个模糊测试目标的并发数")
end)

option("c++ standard feature", function ()
    set_showmenu(false)
    set_description("C++标准特性支持情况")

    on_check(function (option)
        import("lib.detect.check_cxxsnippets")
        local feature_file_path = path.join(os.scriptdir(), "std_feature.cpp")
        option:enable(check_cxxsnippets(io.readfile(feature_file_path), { configs = { cxflags = "-std=c++26" } }))
    end)

    after_check(function (option)
        assert(option:enabled(), "当前工具链不支持所有必须的C++标准特性")
    end)
end)

option("enable_coverage", function ()
    set_default(true)
    set_description("在debug模式且启用测试时收集C++代码覆盖率（需要工具链支持LLVM覆盖率选项）")
end)

option("llvm coverage support", function ()
    set_showmenu(false)
    set_description("工具链是否支持llvm覆盖率收集")

    on_check(function (option)
        import("core.tool.compiler")
        local profile_instr = compiler.has_flags("cxx", "-fprofile-instr-generate")
        local coverage_mapping = compiler.has_flags("cxx", "-fcoverage-mapping")
        local mcdc = compiler.has_flags("cxx", "-fcoverage-mcdc")
        option:enable(profile_instr and coverage_mapping and mcdc)
    end)
end)

option("enable coverage", function ()
    set_showmenu(false)
    set_description("启用覆盖率收集")
    add_deps("llvm coverage support")

    on_check(function (option)
        if get_config("enable_coverage") then
            option:enable(true)
            if not get_config("llvm coverage support") then
                cprint([[${color.warning}当前工具链不支持llvm覆盖率收集，忽略"enable_coverage"选项]])
                option:enable(false)
            end
        end
    end)
end)
