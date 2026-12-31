#include <verilator_fwd.hpp>
#include <doctest_macros.hpp>
// 先包含 Verilator 生成的头文件，再导入框架模块，规避 GCC 16 的模块声明冲突
import std;
import std.compat;
#include <unit_test_rtl_counter_verilator.h>
#include <verilator_bwd.hpp>
import verilator_utils.full;

namespace
{
    using namespace verilator_utils;
    using dut_t = unit_test_rtl_counter_verilator;
    using dut_context_t = dut_context<dut_t, VERILATOR_TRACER>;
    namespace views = std::views;

    struct port_t
    {
        bit_slice<CData> clk;
        bit_slice<CData> rst;
        bit_slice<CData> enable;
        const vector_slice<CData> count;
        const bit_slice<CData> overflow;

        explicit port_t(dut_t& dut) :
            clk{dut.clk}, rst{dut.rst}, enable{dut.enable, boolean}, count{dut.count, 4, dec_unsigned},
            overflow{dut.overflow, boolean}
        {
        }
    };
}  // namespace

TEST_SUITE("counter_tb")
{
    TEST_CASE("counter")
    {
        const dut_context_t ctx{
            {.coverage = true, .time_precision = verilator_time_unit::ns, .threads = VM_THREADS}
        };
        port_t port{ctx.dut()};

        ctx.add_task(generate_clock(port.clk, 2_ns));
        const auto do_verify{
            [&] -> task<void> {
                constexpr static auto period{16zu};
                port.enable = false;
                co_await generate_reset(port.rst, port.clk);
                port.enable = true;
                const auto expected{views::iota(1zu) | views::transform([&](std::uint64_t value) {
                                        constexpr static auto mask{(1zu << 4zu) - 1zu};
                                        const auto count{value & mask};
                                        const auto overflow{value >> 4zu != 0 && count == 0};
                                        return std::pair{
                                            format_wrapper{count,    port.count.dump_format()   },
                                            format_wrapper{overflow, port.overflow.dump_format()},
                                        };
                                    }) |
                                    views::take(period * 3)};

                for(const auto& [count, overflow]: expected)
                {
                    co_await verify_at(port.clk, [&] {
                        CHECK_EQ(port.count, count);
                        CHECK_EQ(port.overflow, overflow);
                    });
                }

                const auto previous_count{port.count.dump()};
                const auto previous_overflow{port.overflow.dump<bool>()};
                for(const auto _: views::iota(0zu, period))
                {
                    co_await wait_stimulate(port.clk);
                    port.enable = false;
                    co_await verify_at(port.clk, [&] {
                        CHECK_EQ(port.count, previous_count);
                        CHECK_EQ(port.overflow, previous_overflow);
                    });
                }

                co_await wait_stimulate(port.clk);
                co_await eval_finish();
            },
        };
        ctx.add_task(do_verify());
        ctx.loop_until_finish();
        if(!ctx.quiet()) { MESSAGE(ctx.stats()); }
    }
}
