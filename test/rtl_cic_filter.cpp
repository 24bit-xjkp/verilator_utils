#include <verilator_fwd.hpp>
#include <doctest_macros.hpp>
// 先包含 Verilator 生成的头文件，再导入框架模块，规避 GCC 16 的模块声明冲突
import std;
import std.compat;
#include <unit_test_rtl_cic_filter_verilator.h>
#include <verilator_bwd.hpp>
import verilator_utils.full;
// npy.h 保持在框架模块导入之后，避免触发 GCC 的模板 mangling 冲突
#include <npy.h>

namespace
{
    using namespace verilator_utils;
    using namespace std::string_view_literals;
    using dut_t = unit_test_rtl_cic_filter_verilator;
    using dut_context_t = dut_context<dut_t, VERILATOR_TRACER>;

    struct port_t
    {
        bit_slice<CData> clk;
        bit_slice<CData> rst;
        bit_slice<CData> i_valid;
        vector_slice<::SData> in;
        const vector_slice<::SData> out;
        const bit_slice<CData> o_valid;

        using data_t = std::int16_t;
        constexpr static auto width{16zu};
        constexpr static packed_format data_format{width, dec_signed};
        /// 误差容限
        constexpr static approx tol{1z, 1e-3};

        explicit port_t(dut_t& dut) :
            clk{dut.clk}, rst{dut.rst}, i_valid{dut.i_valid, boolean}, in{dut.in, data_format}, out{dut.out, data_format},
            o_valid{dut.o_valid, boolean}
        {
        }
    };
}  // namespace

TEST_SUITE("cic_filter_tb")
{
    TEST_CASE("cic_filter")
    {
        const dut_context_t ctx{
            {.coverage = true, .time_precision = verilator_time_unit::ns, .threads = VM_THREADS}
        };
        port_t port{ctx.dut()};
        npy::npzfilereader reader{ctx.binary_path().parent_path() / "cic_filter.npz"sv};
        using tensor_t = npy::tensor<port_t::data_t>;
        auto origin_signal{reader.read<tensor_t>(std::string{"x.npy"sv})};
        auto filtered_signal{reader.read<tensor_t>(std::string{"y.npy"sv})};

        ctx.add_task(generate_clock(port.clk, 2_ns));
        ctx.add_task(generate_reset(port.rst, port.clk));
        const auto do_stimulate{[&] -> task<void> {
            port.i_valid = 0;
            co_await wait_reset_finish(port.rst);
            for(std::int16_t input: origin_signal)
            {
                co_await wait_stimulate(port.clk);
                port.i_valid = 1;
                port.in = width_cast(input, port_t::width);
            }
        }};
        ctx.add_task(do_stimulate());
        const auto do_verify{[&] -> task<void> {
            co_await wait_reset_finish(port.rst);
            for(std::int64_t output: filtered_signal)
            {
                // o_valid是一个脉冲信号，将其作为检查的触发源
                co_await verify_at(port.o_valid, [&] { CHECK_EQ(port_t::tol(output), port.out.to_underlying<std::int64_t>()); });
            }
            co_await eval_finish();
        }};
        ctx.add_task(do_verify());

        ctx.loop_until_finish(60_us);
        if(!ctx.quiet()) { MESSAGE(ctx.stats()); }
    }
}
