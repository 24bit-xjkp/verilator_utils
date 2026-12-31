#include <verilator_fwd.hpp>
#include "doctest_macros.hpp"
// 先包含 Verilator 生成的头文件，再导入框架模块，规避 GCC 16 的模块声明冲突
import std;
import std.compat;
#include <unit_test_rtl_rand_reset_verilator.h>
#include <verilator_bwd.hpp>
import verilator_utils.full;

namespace
{
    using namespace verilator_utils;
    using dut_t = unit_test_rtl_rand_reset_verilator;
    using dut_context_t = dut_context<dut_t, VERILATOR_TRACER>;
    using enum dut_context_option::rand_reset_enum;

    struct port_t
    {
        bit_slice<CData> clk;
        bit_slice<CData> rst;
        const vector_slice<::SData> out;

        explicit port_t(dut_t& dut) : clk{dut.clk}, rst{dut.rst}, out{dut.out, 16} {}
    };

    auto get_context(dut_context_option::rand_reset_enum rand_reset)
    {
        dut_context_t ctx{
            {.coverage = true,
             .time_precision = verilator_time_unit::ns,
             .rand_reset = rand_reset,
             .threads = VM_THREADS,
             // 排除命令行选项的影响
             .argc = 0,
             .argv = nullptr}
        };
        const port_t port{ctx.dut()};
        return std::pair{std::move(ctx), port};
    }

    constexpr auto all_zeros{0zu};
    constexpr auto all_ones{0xffffzu};

    void do_check(const dut_context_t& ctx, port_t& port, std::function<void()> reset_check)
    {
        const auto do_verify{[&] -> task<void> {
            reset_check();
            co_await generate_reset(port.rst, port.clk);
            co_await verify_at(port.clk, [&] { CHECK_EQ(port.out, all_zeros); });
            co_await wait_stimulate(port.clk);
            co_await eval_finish();
        }};

        ctx.add_task(generate_clock(port.clk, 2_ns));
        ctx.add_task(do_verify());
        ctx.loop_until_finish(20_ns);
    }
}  // namespace

TEST_SUITE("rand_reset_tb")
{
    TEST_CASE("zero_reset")
    {
        auto [ctx, port]{get_context(zero_reset)};
        do_check(ctx, port, [&] { CHECK_EQ(port.out, all_zeros); });
    }

    TEST_CASE("one_reset")
    {
        auto [ctx, port]{get_context(one_reset)};
        do_check(ctx, port, [&] { CHECK_EQ(port.out, all_ones); });
    }

    TEST_CASE("rand_reset")
    {
        auto [ctx, port]{get_context(rand_reset)};
        do_check(ctx, port, [&] {
            CHECK_NE(port.out, all_zeros);
            CHECK_NE(port.out, all_ones);
        });
    }
}
