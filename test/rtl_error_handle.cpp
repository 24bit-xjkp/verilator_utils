#include <verilator_fwd.hpp>
#include "doctest_macros.hpp"
// 先包含 Verilator 生成的头文件，再导入框架模块，规避 GCC 16 的模块声明冲突
import std;
import std.compat;
#include <unit_test_rtl_error_handle_verilator.h>
#include <verilator_bwd.hpp>
import verilator_utils.full;

namespace
{
    using namespace verilator_utils;
    using dut_t = unit_test_rtl_error_handle_verilator;
    using dut_context_t = dut_context<dut_t, VERILATOR_TRACER>;

    struct port_t
    {
        bit_slice<CData> clk;
        bit_slice<CData> rst;
        bit_slice<CData> in;

        explicit port_t(dut_t& dut) : clk{dut.clk}, rst{dut.rst}, in{dut.in} {}
    };

    dut_context_t get_context(error_handle_enum error_handle, unsigned error_limit = 0)
    {
        return dut_context_t{
            {.coverage = true,
             .time_precision = verilator_time_unit::ns,
             .error_handle = error_handle,
             .error_limit = error_limit,
             .threads = VM_THREADS}
        };
    }

    constexpr auto expected_failures{5zu};
    constexpr auto error_limit{3zu};

    void do_check(const dut_context_t& ctx)
    {
        port_t port{ctx.dut()};
        port.in = 1;

        const auto do_verify{[&] -> task<void> {
            co_await generate_reset(port.rst, port.clk);
            port.in = 0;
            co_await wait_verify(port.clk, expected_failures);
            co_await eval_finish();
        }};
        ctx.add_task(generate_clock(port.clk, 2_ns));
        ctx.add_task(do_verify());
        ctx.loop_until_finish(20_ns);
    }

    void check_error_exception(const dut_context_t& ctx)
    {
        bool caught{};
        try
        {
            do_check(ctx);
        }
        catch(const assertion_error& error)
        {
            caught = true;
            // 错误消息应当在调度器发现模型错误时使用当前仿真时间生成
            CHECK_EQ(error.message(), ::std::format("{}时因仿真模型内错误停止仿真"sv, ctx.scheduler().time_in_string()));
            CHECK(ctx.scheduler().is_error());
            CHECK(ctx.scheduler().is_finish());
        }
        catch(...)
        {
            FAIL_CHECK("应当只抛出assertion_error");
        }
        CHECK(caught);
    }
}  // namespace

TEST_SUITE("error_handle_tb")
{
    // 调度器直接向doctest注册了错误，无法捕获，因此该用例预期出现指定数量的失败
    TEST_CASE("report" * doctest::expected_failures{expected_failures})
    {
        const auto ctx{get_context(error_handle_enum::report)};
        do_check(ctx);
        CHECK(ctx.scheduler().is_finish());
        CHECK_FALSE(ctx.scheduler().is_error());
    }

    TEST_CASE("stop")
    {
        const auto ctx{get_context(error_handle_enum::stop)};
        check_error_exception(ctx);
    }

    TEST_CASE("report_with_error_limit" * doctest::expected_failures{error_limit})
    {
        const auto ctx{get_context(error_handle_enum::report, error_limit)};
        check_error_exception(ctx);
    }
}
