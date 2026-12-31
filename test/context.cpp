#include <verilated_config.h>  // VERILATOR_PRODUCT、VERILATOR_VERSION
#include <doctest_macros.hpp>
import unit_test;

namespace
{
    /**
     * @brief 统计功能测试使用的桩DUT
     *
     * dut_context以(VerilatedContext*, 名称)构造DUT，并假定DUT会把自身注册到上下文：
     * Verilator生成的模型会在构造函数中调用VerilatedContext::addModel，
     * 未注册时上下文不会启动挂钟/CPU计时，threadsInModels也会一直为0
     */
    struct stats_dut : ::fake_dut
    {
        explicit stats_dut(::VerilatedContext* context, const char* /* unused */) : ::fake_dut{*context}
        { context->addModel(this); }

        /// Verilator生成的模型提供的收尾函数，由dut_context析构时调用
        void final() {}
    };

    /// 不使用波形记录的DUT上下文类型
    using stats_context = ::verilator_utils::dut_context<stats_dut, void>;

    /// 不使用波形记录、且未启用覆盖率支持的DUT上下文类型
    using no_coverage_context = ::verilator_utils::dut_context<stats_dut, void, false>;

    /**
     * @brief 记录构造时追踪器注册情况的桩DUT
     *
     * Verilator生成的模型会在trace时把追踪器注册到上下文；
     * 桩DUT只需要满足trace接口，用于校验dut_context创建追踪器的时机与可用性
     */
    struct tracer_probe_dut : ::fake_dut
    {
        constexpr static bool traceCapable = true;

        explicit tracer_probe_dut(::VerilatedContext* context, const char* /* unused */) : ::fake_dut{*context}
        { context->addModel(this); }

        void trace(auto* /* tfp */, int /* unused */) {}

        void final() {}
    };

    /// 启用波形记录的DUT上下文类型
    using tracer_context = ::verilator_utils::dut_context<tracer_probe_dut, VERILATOR_TRACER>;

    /**
     * @brief 在协程帧销毁时观察追踪器状态的探针
     *
     * 上下文析构时协程仍挂起在事件队列中，调度器析构会恢复并取消该协程；
     * 协程帧销毁时访问追踪器，以校验追踪器的生命周期长于调度器
     */
    struct tracer_lifetime_probe
    {
        const tracer_context& ctx;
        bool& observed;

        tracer_lifetime_probe(const tracer_context& ctx, bool& observed) noexcept : ctx{ctx}, observed{observed} {}

        tracer_lifetime_probe(const tracer_lifetime_probe&) = delete;
        tracer_lifetime_probe& operator= (const tracer_lifetime_probe&) = delete;
        tracer_lifetime_probe(tracer_lifetime_probe&&) = delete;
        tracer_lifetime_probe& operator= (tracer_lifetime_probe&&) = delete;

        ~tracer_lifetime_probe() { observed = ctx.tracer().isOpen(); }
    };

    /**
     * @brief 挂起等待并被取消的协程
     *
     * @param ctx DUT上下文
     * @param observed 协程帧销毁时追踪器是否仍处于打开状态
     */
    ::verilator_utils::task<void> wait_until_cancelled(const tracer_context& ctx, bool& observed)
    {
        const tracer_lifetime_probe probe{ctx, observed};
        // 事件永不触发，任务始终挂起在事件队列中，直到上下文析构时被调度器恢复并取消
        co_await ::verilator_utils::wait_event([] { return false; });
    }

    /**
     * @brief 记录构造时上下文随机复位模式的桩DUT
     *
     * Verilator生成的模型会在构造时读取上下文的randReset来初始化未初始化信号，
     * 因此这里记录模型构造时观察到的取值，以校验dut_context设置rand_reset的时机
     */
    struct rand_reset_probe_dut : ::fake_dut
    {
        int observed_rand_reset{};

        explicit rand_reset_probe_dut(::VerilatedContext* context, const char* /* unused */) :
            ::fake_dut{*context}, observed_rand_reset{context->randReset()}
        { context->addModel(this); }

        void final() {}
    };

    /// 记录构造时上下文随机复位模式的DUT上下文类型
    using rand_reset_probe_context = ::verilator_utils::dut_context<rand_reset_probe_dut, void>;

    /**
     * @brief 记录构造时上下文安静模式的桩DUT
     *
     * Verilator生成的模型会在构造时调用addModel，而addModel会根据上下文的quiet状态决定是否启动计时，
     * 因此这里记录模型构造时观察到的取值，以校验dut_context设置quiet的时机
     */
    struct quiet_probe_dut : ::fake_dut
    {
        bool observed_quiet{};

        explicit quiet_probe_dut(::VerilatedContext* context, const char* /* unused */) :
            ::fake_dut{*context}, observed_quiet{context->quiet()}
        { context->addModel(this); }

        void final() {}
    };

    /// 记录构造时上下文安静模式的DUT上下文类型
    using quiet_probe_context = ::verilator_utils::dut_context<quiet_probe_dut, void>;

    /**
     * @brief 记录构造时上下文模型内部断言开关的桩DUT
     *
     * Verilator生成的模型会在构造时使用上下文的模型内部断言开关，
     * 因此这里记录模型构造时观察到的取值，以校验dut_context设置assert的时机
     */
    struct assert_probe_dut : ::fake_dut
    {
        bool observed_assert{};

        explicit assert_probe_dut(::VerilatedContext* context, const char* /* unused */) :
            ::fake_dut{*context}, observed_assert{context->assertOn()}
        { context->addModel(this); }

        void final() {}
    };

    /// 记录构造时上下文模型内部断言开关的DUT上下文类型
    using assert_probe_context = ::verilator_utils::dut_context<assert_probe_dut, void>;

    /**
     * @brief 记录构造时上下文随机种子的桩DUT
     *
     * Verilator生成的模型会在构造时读取上下文的随机种子，
     * 因此这里记录模型构造时观察到的取值，以校验dut_context设置随机种子的时机
     */
    struct rand_seed_probe_dut : ::fake_dut
    {
        int observed_rand_seed{};

        explicit rand_seed_probe_dut(::VerilatedContext* context, const char* /* unused */) :
            ::fake_dut{*context}, observed_rand_seed{context->randSeed()}
        { context->addModel(this); }

        void final() {}
    };

    /// 记录构造时上下文随机种子的DUT上下文类型
    using rand_seed_probe_context = ::verilator_utils::dut_context<rand_seed_probe_dut, void>;

    /**
     * @brief 记录构造时上下文线程数的桩DUT
     *
     * Verilator生成的模型会在构造时调用addModel，并在其内校验模型线程数不超过上下文线程数，
     * 因此这里记录模型构造时观察到的上下文线程数，以校验dut_context设置threads的时机
     * @tparam model_threads 模型声明的线程数
     */
    template <unsigned model_threads>
    struct threads_probe_dut : ::fake_dut
    {
        unsigned observed_threads{};

        explicit threads_probe_dut(::VerilatedContext* context, const char* /* unused */) :
            ::fake_dut{*context}, observed_threads{context->threads()}
        {
            // 模拟Verilator生成的多线程模型：构造时先按模型线程数申请线程池，再注册模型
            if constexpr(model_threads > 1) { static_cast<void>(context->threadPoolp(model_threads)); }
            context->addModel(this);
        }

        [[nodiscard]] unsigned threads() const override { return model_threads; }

        void final() {}
    };

    /// 记录构造时上下文线程数的DUT上下文类型
    template <unsigned model_threads>
    using threads_probe_context = ::verilator_utils::dut_context<threads_probe_dut<model_threads>, void>;

    /**
     * @brief 记录构造时传入的顶层模块名称的桩DUT
     *
     * Verilator生成的模型在构造时接收顶层模块名称并拷贝保存，
     * 因此这里记录构造时的名称，以校验dut_context传入顶层模块名称的时机与取值
     */
    struct top_module_name_probe_dut : ::fake_dut
    {
        ::std::string observed_top_module_name;

        explicit top_module_name_probe_dut(::VerilatedContext* context, const char* top_module_name) :
            ::fake_dut{*context}, observed_top_module_name{top_module_name}
        { context->addModel(this); }

        void final() {}
    };

    /// 记录构造时传入的顶层模块名称的DUT上下文类型
    using top_module_name_probe_context = ::verilator_utils::dut_context<top_module_name_probe_dut, void>;

    /// 速度字符串中单位后缀相对秒的十进制指数
    constexpr ::std::array speed_unit_table{
        ::std::tuple{"s"sv,  0  },
        ::std::tuple{"ms"sv, -3 },
        ::std::tuple{"us"sv, -6 },
        ::std::tuple{"ns"sv, -9 },
        ::std::tuple{"ps"sv, -12},
        ::std::tuple{"fs"sv, -15},
    };

    /**
     * @brief 速度字符串的解析结果
     *
     */
    struct parsed_speed
    {
        /// 缩放后的速度数值
        double value{};
        /// 单位后缀，不包含"/s"
        ::std::string_view suffix{};
        /// 单位相对秒的十进制指数
        int exponent{};
    };

    /**
     * @brief 解析"1.234us/s"形式的速度字符串
     *
     * @param speed_str 待解析的字符串
     * @param result 解析结果，解析失败时不被修改
     * @return 是否解析成功
     */
    [[nodiscard]] bool parse_speed(::std::string_view speed_str, parsed_speed& result)
    {
        constexpr static ::std::string_view suffix_marker{"/s"sv};
        constexpr static ::std::size_t fraction_digits{3zu};
        if(!speed_str.ends_with(suffix_marker)) { return false; }
        speed_str.remove_suffix(suffix_marker.size());
        // 数值部分固定保留3位小数，小数点后第4个字符即为单位后缀的起点
        const auto dot{speed_str.rfind('.')};
        if(dot == ::std::string_view::npos || dot + fraction_digits + 1zu >= speed_str.size()) { return false; }
        const auto suffix_start{dot + fraction_digits + 1zu};
        const auto* const number_end{&speed_str[suffix_start]};
        double value{};
        // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage)
        const auto conversion{::std::from_chars(speed_str.data(), number_end, value)};
        // 只用具名枚举值判断失败：errc{}会被clang-tidy误报为无效的枚举默认初始化
        if(conversion.ec == ::std::errc::invalid_argument || conversion.ec == ::std::errc::result_out_of_range ||
           conversion.ptr != number_end)
        {
            return false;
        }
        const auto suffix{speed_str.substr(suffix_start)};
        const auto* const found{
            ::std::ranges::find(speed_unit_table, suffix, [](const auto& item) { return ::std::get<0>(item); })};
        if(found == speed_unit_table.end()) { return false; }
        result = parsed_speed{value, suffix, ::std::get<1>(*found)};
        return true;
    }

    /**
     * @brief 解析速度字符串，解析失败时终止当前用例
     *
     * @param speed_str 待解析的字符串
     * @return 解析结果
     */
    [[nodiscard]] parsed_speed require_parsed_speed(::std::string_view speed_str)
    {
        CAPTURE(speed_str);
        parsed_speed parsed{};
        REQUIRE_MESSAGE(parse_speed(speed_str, parsed), "速度字符串应当为\"数值+单位+/s\"的形式"sv);
        return parsed;
    }

    /**
     * @brief 校验速度字符串与未缩放的仿真速度一致
     *
     * speed_str中的数值是速度按IEEE时间单位缩放并保留3位小数的结果，
     * 这里把数值换算回上下文的时间单位后与speed比较，允许3位小数带来的相对误差
     *
     * @param time_unit_exponent 上下文时间单位相对秒的十进制指数
     * @param stats 待校验的统计信息
     */
    void check_speed_string(int time_unit_exponent, const ::verilator_utils::dut_context_stats& stats)
    {
        const auto scaled{require_parsed_speed(stats.speed_str)};
        const auto expected{scaled.value * ::std::pow(10.0, static_cast<double>(scaled.exponent - time_unit_exponent))};
        CHECK_LE(::std::abs(expected - stats.speed), 1e-3 * expected);
        // 缩放后的数值除端点单位外都应当落在[1, 1e3]内
        if(scaled.suffix != "s"sv) { CHECK_LE(scaled.value, 1e3); }
        if(scaled.suffix != "fs"sv) { CHECK_GE(scaled.value, 1.0); }
    }

    /**
     * @brief 统计功能测试夹具
     *
     * 只驱动任务队列而不结束仿真，因此同一个夹具可以多次推进仿真时间
     * @tparam context_t 被测的DUT上下文类型
     */
    template <typename context_t>
    struct basic_stats_fixture
    {
        context_t ctx;
        bool started{};

        explicit basic_stats_fixture(::verilator_utils::dut_context_option option = {}) : ctx{option} {}

        /**
         * @brief 推进仿真指定时长，返回推进结束时的统计信息
         *
         * @param duration 推进时长
         * @return 统计信息
         */
        [[nodiscard]] ::verilator_utils::dut_context_stats advance(::verilator_utils::femtosecond_t duration)
        {
            const auto wait_task{[&] -> ::verilator_utils::task<void> { co_await ::verilator_utils::wait_time(duration); }};
            ctx.add_task(wait_task());
            // initial_eval只允许执行一次，此后直接驱动仿真循环
            if(!started)
            {
                ctx.initial_eval();
                started = true;
            }
            while(!ctx.scheduler().empty() && !ctx.scheduler().is_finish()) { ctx.loop_once(); }
            return ctx.stats();
        }
    };

    /// 启用覆盖率支持的统计功能测试夹具
    using stats_fixture = basic_stats_fixture<stats_context>;

    /**
     * @brief 临时切换当前工作目录，析构时恢复
     *
     * 用于隔离Verilator按默认文件名生成的文件，避免污染测试运行目录
     */
    struct current_path_guard
    {
        ::std::filesystem::path original{::std::filesystem::current_path()};

        explicit current_path_guard(const ::std::filesystem::path& path) { ::std::filesystem::current_path(path); }

        ~current_path_guard() noexcept
        {
            ::std::error_code error{};
            ::std::filesystem::current_path(original, error);
        }

        current_path_guard(const current_path_guard&) = delete;
        current_path_guard& operator= (const current_path_guard&) = delete;
        current_path_guard(current_path_guard&&) = delete;
        current_path_guard& operator= (current_path_guard&&) = delete;
    };

    using namespace ::verilator_utils::verilator;
}  // namespace

TEST_SUITE("verilator_utils/context")
{
    using namespace ::verilator_utils::literals;

    TEST_CASE("stats report the simulation time in the configured time unit")
    {
        using enum ::verilator_utils::verilator_time_unit;

        // 时间单位、时间精度、推进时长、预期仿真时间与预期仿真时间字符串
        constexpr static ::std::array cases{
            ::std::tuple{s,     ms, 2_s,    2.0,   "2s"sv   },
            ::std::tuple{ms,    us, 3_ms,   3.0,   "3ms"sv  },
            ::std::tuple{ns,    ps, 250_ns, 250.0, "250ns"sv},
            ::std::tuple{us,    ns, 1_us,   1.0,   "1us"sv  },
            ::std::tuple{ps,    fs, 3_ps,   3.0,   "3ps"sv  },
            ::std::tuple{fs_10, fs, 20_fs,  2.0,   "20fs"sv },
        };

        for(const auto& [time_unit, time_precision, duration, expected_simtime, expected_string]: cases)
        {
            CAPTURE(time_unit);
            CAPTURE(time_precision);
            stats_fixture fixture{
                {.time_unit = time_unit, .time_precision = time_precision}
            };
            const auto stats{fixture.advance(duration)};

            CHECK_EQ(stats.simtime, expected_simtime);
            CHECK_EQ(stats.simtime_str, expected_string);
            check_speed_string(fixture.ctx.context().timeunit(), stats);
        }
    }

    TEST_CASE("speed string matches the unscaled speed at every scale")
    {
        stats_fixture fixture{};
        const auto time_unit_exponent{fixture.ctx.context().timeunit()};

        // 逐步推进仿真时间，速度依次落在ns/us/ms/s量级上
        check_speed_string(time_unit_exponent, fixture.advance(1_ps));
        check_speed_string(time_unit_exponent, fixture.advance(1_ns));
        check_speed_string(time_unit_exponent, fixture.advance(1_us));
        check_speed_string(time_unit_exponent, fixture.advance(1_ms));
    }

    TEST_CASE("speed string scales up when the simulation is faster than the time unit")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(1_ms)};
        const auto parsed{require_parsed_speed(stats.speed_str)};

        // 1ms的仿真时间远大于上下文的挂钟时间，速度必须缩放ns以外的单位
        CHECK_NE(parsed.suffix, "ns"sv);
        check_speed_string(fixture.ctx.context().timeunit(), stats);
    }

    TEST_CASE("speed string scales down when the simulation is slower than the time unit")
    {
        // 以us为时间单位只推进1ps时，原始速度小于1us/s，必须缩放到更小的时间单位
        stats_fixture fixture{{.time_unit = ::verilator_utils::verilator_time_unit::us}};
        const auto stats{fixture.advance(1_ps)};
        const auto parsed{require_parsed_speed(stats.speed_str)};

        CHECK_LT(stats.speed, 1.0);
        CHECK_NE(parsed.suffix, "us"sv);
        CHECK_GE(parsed.value, 1.0);
        check_speed_string(fixture.ctx.context().timeunit(), stats);
    }

    TEST_CASE("stats report a zero speed in femtoseconds per second")
    {
        const stats_fixture fixture{};
        const auto stats{fixture.ctx.stats()};

        CHECK_EQ(stats.simtime, 0.0);
        CHECK_EQ(stats.simtime_str, "0ns"sv);
        CHECK_EQ(stats.speed, 0.0);
        // 未推进仿真时速度为0，只能缩放到最小的时间单位fs
        CHECK_EQ(stats.speed_str, "0.000fs/s"sv);
        check_speed_string(fixture.ctx.context().timeunit(), stats);
    }

    TEST_CASE("stats report the model thread count and the process memory peak")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(1_ns)};

        // fake_dut声明自身使用1个线程，且上下文中只注册了一个模型
        CHECK_EQ(stats.threads, 1zu);
        CHECK_EQ(stats.threads, static_cast<::std::size_t>(fixture.ctx.context().threadsInModels()));

        ::std::uint64_t peak_before{};
        ::std::uint64_t current{};
        ::VlOs::memUsageBytes(peak_before, current);
        const auto measured{fixture.ctx.stats()};
        ::std::uint64_t peak_after{};
        ::VlOs::memUsageBytes(peak_after, current);

        // 内存峰值为单调不减的进程峰值，单位为MB
        CHECK_GT(measured.memory_peak, 0.0);
        CHECK_GE(measured.memory_peak, static_cast<double>(peak_before) / 1024.0 / 1024.0);
        CHECK_LE(measured.memory_peak, static_cast<double>(peak_after) / 1024.0 / 1024.0);
    }

    TEST_CASE("stats report wall time, cpu time and the unscaled speed")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(1_us)};

        // 挂钟与CPU计时在模型注册时启动
        CHECK_GT(stats.walltime, 0.0);
        CHECK_GE(stats.cputime, 0.0);
        // speed为未缩放的仿真速度，单位为dut时间单位每秒
        CHECK_EQ(stats.speed, stats.simtime / stats.walltime);
    }

    TEST_CASE("get_stats leaves the simulation state untouched")
    {
        stats_fixture fixture{};
        CHECK_EQ(fixture.advance(7_ns).simtime_str, "7ns"sv);

        const auto time_before{fixture.ctx.context().time()};
        const auto stage_before{fixture.ctx.scheduler().eval_stage()};
        const auto first{fixture.ctx.stats()};
        const auto second{fixture.ctx.stats()};

        CHECK_EQ(fixture.ctx.context().time(), time_before);
        CHECK_EQ(fixture.ctx.scheduler().eval_stage(), stage_before);
        CHECK_EQ(first.simtime_str, "7ns"sv);
        CHECK_EQ(first.simtime, second.simtime);
        CHECK_EQ(first.simtime_str, second.simtime_str);
        CHECK_EQ(first.threads, second.threads);
    }

    TEST_CASE("stats formatter prints every field in three lines")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(250_ns)};
        const auto text{::std::format("{}"sv, stats)};

        CHECK_EQ(stats.stimulator, ::std::format("{} {}"sv, VERILATOR_PRODUCT, VERILATOR_VERSION));
        CHECK(text.starts_with(::std::format("- 仿真器: {}\n"sv, stats.stimulator)));
        CHECK(text.contains(::std::format("- 仿真时间: {} 挂钟时间: {:.3f}s 仿真速度: {}\n"sv,
                                          stats.simtime_str,
                                          stats.walltime,
                                          stats.speed_str)));
        CHECK(text.ends_with(::std::format("- CPU时间: {:.3f}s 并发线程数: {} 内存峰值: {:.3f}MB"sv,
                                           stats.cputime,
                                           stats.threads,
                                           stats.memory_peak)));
        CHECK_EQ(static_cast<::std::size_t>(::std::ranges::count(text, '\n')), 2zu);
    }

    TEST_CASE("stats formatter rejects format specifiers")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(1_ns)};

        // 使用vformat绕过编译期的格式串检查，以校验运行期的解析行为
        const auto format_with_specifier{[&](const ::verilator_utils::dut_context_stats& value) {
            return ::std::vformat("{:>20}"sv, ::std::make_format_args(value));
        }};
        CHECK_THROWS_AS(format_with_specifier(stats), ::std::format_error);
    }

    TEST_CASE("stats string maker prefixes the formatted text with a newline")
    {
        stats_fixture fixture{};
        const auto stats{fixture.advance(1_ns)};
        const auto converted{::doctest::StringMaker<::verilator_utils::dut_context_stats>::convert(stats)};

        CHECK_EQ(::std::string{converted.c_str()}, ::std::format("\n{}"sv, stats));
    }

    TEST_CASE("random seed is logged to the test framework when the constructed context unwinds with an exception")
    {
        const auto stringified_before{::doctest::IReporter::get_num_stringified_contexts()};
        bool exception_propagated{};
        ::std::size_t expected_seed{};

        try
        {
            const stats_context ctx{};
            // 构造dut_context即把记录随机种子的上下文作用域注册到doctest，无需调用seed()
            expected_seed = static_cast<::std::size_t>(ctx.context().randSeed());
            throw ::std::runtime_error{::std::string{"模拟断言失败时的栈展开"sv}};
        }
        catch(const ::std::runtime_error&)
        {
            exception_propagated = true;
        }

        CHECK(exception_propagated);
        // 栈展开时doctest会立即格式化仍处于活动状态的上下文作用域
        const auto stringified_after{::doctest::IReporter::get_num_stringified_contexts()};
        REQUIRE_EQ(stringified_after, stringified_before + 1);
        const auto* contexts{::doctest::IReporter::get_stringified_contexts()};
        REQUIRE_NE(contexts, nullptr);
        const ::std::span<const ::doctest::String> logged{contexts, static_cast<::std::size_t>(stringified_after)};
        CHECK_EQ(::std::string_view{logged.back().c_str()}, ::std::format("verilator_random_seed := {}"sv, expected_seed));
    }

    TEST_CASE("random seed accessor returns the context seed without registering additional scopes")
    {
        const auto active_before{::doctest::IReporter::get_num_active_contexts()};

        const stats_context ctx{};
        const auto active_after_construction{::doctest::IReporter::get_num_active_contexts()};

        // 访问随机种子不会重复注册记录随机种子的上下文作用域
        const auto first{ctx.seed()};
        const auto second{ctx.seed()};
        const auto active_after_access{::doctest::IReporter::get_num_active_contexts()};
        const auto expected{static_cast<::std::size_t>(ctx.context().randSeed())};

        CHECK_EQ(active_after_construction, active_before + 1);
        CHECK_EQ(active_after_access, active_after_construction);
        CHECK_EQ(first, second);
        CHECK_EQ(first, expected);
    }

    // --- 移动语义 ---

    TEST_CASE("dut_context is move constructible but neither copyable nor move assignable")
    {
        static_assert(::std::is_move_constructible_v<stats_context>);
        static_assert(::std::is_nothrow_move_constructible_v<stats_context>);
        static_assert(!::std::is_copy_constructible_v<stats_context>);
        static_assert(!::std::is_copy_assignable_v<stats_context>);
        static_assert(!::std::is_move_assignable_v<stats_context>);
    }

    TEST_CASE("moving a started context preserves the simulation state after the source is destroyed")
    {
        const auto wait_task{[](::verilator_utils::femtosecond_t duration) -> ::verilator_utils::task<void> {
            co_await ::verilator_utils::wait_time(duration);
        }};

        const ::VerilatedContext* context_address{};
        const stats_dut* dut_address{};
        const ::verilator_utils::eval_scheduler* scheduler_address{};
        ::std::unique_ptr<stats_context> moved{};
        {
            stats_context original{
                {.argc = 0, .argv = nullptr}
            };
            original.add_task(wait_task(1_ns));
            original.initial_eval();
            while(!original.scheduler().empty() && !original.scheduler().is_finish()) { original.loop_once(); }
            REQUIRE_EQ(original.stats().simtime_str, "1ns"sv);

            context_address = &original.context();
            dut_address = &original.dut();
            scheduler_address = &original.scheduler();
            moved = ::std::make_unique<stats_context>(::std::move(original));
        }

        // moved-from对象已析构，堆上的上下文、DUT与调度器仍归moved所有
        REQUIRE(moved != nullptr);
        CHECK_EQ(&moved->context(), context_address);
        CHECK_EQ(&moved->dut(), dut_address);
        CHECK_EQ(&moved->scheduler(), scheduler_address);
        CHECK_EQ(moved->stats().simtime_str, "1ns"sv);

        // 已进入评估循环的上下文移动后仍可继续推进仿真
        moved->add_task(wait_task(1_ns));
        while(!moved->scheduler().empty() && !moved->scheduler().is_finish()) { moved->loop_once(); }
        CHECK_EQ(moved->stats().simtime_str, "2ns"sv);
    }

    TEST_CASE("tracer outlives the scheduler during context destruction")
    {
        const auto work_dir{::std::filesystem::temp_directory_path() / "verilator_utils_context_tracer_lifetime"sv};
        ::std::filesystem::remove_all(work_dir);
        ::std::filesystem::create_directories(work_dir);
        const auto base_name{(work_dir / "tracer_lifetime").native()};
        bool tracer_still_open{};
        {
            const tracer_context ctx{
                {.base_name = base_name, .argc = 0, .argv = nullptr}
            };
            ctx.add_task(wait_until_cancelled(ctx, tracer_still_open));
            ctx.initial_eval();  // 打开波形文件
            ctx.loop_once();     // 启动任务并挂起到事件队列
        }
        // 调度器析构恢复并取消挂起任务，协程帧销毁时追踪器仍然有效且波形文件处于打开状态
        CHECK(tracer_still_open);
        ::std::filesystem::remove_all(work_dir);
    }

    TEST_CASE("random seed logger survives moving the context")
    {
        const auto stringified_before{::doctest::IReporter::get_num_stringified_contexts()};
        bool exception_propagated{};
        ::std::size_t expected_seed{};

        try
        {
            stats_context original{};
            expected_seed = original.seed();
            const stats_context moved{::std::move(original)};
            throw ::std::runtime_error{::std::string{"模拟移动后断言失败时的栈展开"sv}};
        }
        catch(const ::std::runtime_error&)
        {
            exception_propagated = true;
        }

        CHECK(exception_propagated);
        // 移动只转移logger所有权，栈展开时仍格式化一次随机种子
        const auto stringified_after{::doctest::IReporter::get_num_stringified_contexts()};
        REQUIRE_EQ(stringified_after, stringified_before + 1);
        const auto* contexts{::doctest::IReporter::get_stringified_contexts()};
        REQUIRE_NE(contexts, nullptr);
        const ::std::span<const ::doctest::String> logged{contexts, static_cast<::std::size_t>(stringified_after)};
        CHECK_EQ(::std::string_view{logged.back().c_str()}, ::std::format("verilator_random_seed := {}"sv, expected_seed));
    }

    // --- 随机种子 (rand_seed) ---

    TEST_CASE("random seed defaults to the Verilator default")
    {
        CHECK_EQ(::verilator_utils::dut_context_option{}.rand_seed, 1);
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_EQ(ctx.seed(), 1zu);
        CHECK_EQ(ctx.context().randSeed(), 1);
    }

    TEST_CASE("random seed option is applied to the context before the DUT is constructed")
    {
        constexpr static ::std::array cases{1, 42, 2147483647, 0};

        for(const auto seed: cases)
        {
            CAPTURE(seed);
            const rand_seed_probe_context ctx{
                {.rand_seed = seed, .argc = 0, .argv = nullptr}
            };
            const auto actual{ctx.seed()};

            CHECK_EQ(actual, static_cast<::std::size_t>(ctx.context().randSeed()));
            CHECK_EQ(static_cast<::std::size_t>(ctx.dut().observed_rand_seed), actual);
            if(seed == 0)
            {
                CHECK_NE(actual, 0zu);
                CHECK_LE(actual, static_cast<::std::size_t>(::std::numeric_limits<int>::max()));
            }
            else
            {
                CHECK_EQ(actual, static_cast<::std::size_t>(seed));
            }
        }
    }

    TEST_CASE("command line seed option overrides the context option")
    {
        ::std::array argv{"unit_test_context", "+verilator+seed+2026"};
        const rand_seed_probe_context ctx{
            {.rand_seed = 7, .argc = 2, .argv = argv.data()}
        };

        CHECK_EQ(ctx.seed(), 2026zu);
        CHECK_EQ(ctx.context().randSeed(), 2026);
        CHECK_EQ(static_cast<::std::size_t>(ctx.dut().observed_rand_seed), 2026zu);
    }

    TEST_CASE("command line zero seed resolves to a non-zero seed")
    {
        ::std::array argv{"unit_test_context", "+verilator+seed+0"};
        const rand_seed_probe_context ctx{
            {.rand_seed = 7, .argc = 2, .argv = argv.data()}
        };
        const auto actual{ctx.seed()};

        CHECK_NE(actual, 0zu);
        CHECK_LE(actual, static_cast<::std::size_t>(::std::numeric_limits<int>::max()));
        CHECK_EQ(actual, static_cast<::std::size_t>(ctx.context().randSeed()));
        CHECK_EQ(static_cast<::std::size_t>(ctx.dut().observed_rand_seed), actual);
    }

    TEST_CASE("random seed can be changed after construction")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        ctx.set_seed(42);
        CHECK_EQ(ctx.seed(), 42zu);
        CHECK_EQ(ctx.context().randSeed(), 42);

        ctx.set_seed(0);
        const auto random_seed{ctx.seed()};
        CHECK_NE(random_seed, 0zu);
        CHECK_LE(random_seed, static_cast<::std::size_t>(::std::numeric_limits<int>::max()));
        CHECK_EQ(random_seed, static_cast<::std::size_t>(ctx.context().randSeed()));
    }

    TEST_CASE("random seed logger reports a seed changed after construction")
    {
        const auto stringified_before{::doctest::IReporter::get_num_stringified_contexts()};
        bool exception_propagated{};

        try
        {
            const stats_context ctx{
                {.argc = 0, .argv = nullptr}
            };
            ctx.set_seed(314159);
            throw ::std::runtime_error{::std::string{"模拟修改种子后断言失败时的栈展开"sv}};
        }
        catch(const ::std::runtime_error&)
        {
            exception_propagated = true;
        }

        CHECK(exception_propagated);
        const auto stringified_after{::doctest::IReporter::get_num_stringified_contexts()};
        REQUIRE_EQ(stringified_after, stringified_before + 1);
        const auto* contexts{::doctest::IReporter::get_stringified_contexts()};
        REQUIRE_NE(contexts, nullptr);
        const ::std::span<const ::doctest::String> logged{contexts, static_cast<::std::size_t>(stringified_after)};
        CHECK_EQ(::std::string_view{logged.back().c_str()}, "verilator_random_seed := 314159"sv);
    }

    // --- 随机复位模式 (rand_reset) ---

    TEST_CASE("rand reset option is applied to the context before the DUT is constructed")
    {
        using enum ::verilator_utils::dut_context_option::rand_reset_enum;
        constexpr static ::std::array modes{zero_reset, one_reset, rand_reset};

        for(const auto mode: modes)
        {
            CAPTURE(mode);
            const rand_reset_probe_context ctx{
                {.rand_reset = mode, .argc = 0, .argv = nullptr}
            };

            CHECK_EQ(ctx.context().randReset(), ::std::to_underlying(mode));
            CHECK_EQ(ctx.dut().observed_rand_reset, ::std::to_underlying(mode));
        }
    }

    TEST_CASE("rand reset defaults to zero initialization")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_EQ(ctx.context().randReset(), 0);
    }

    TEST_CASE("command line rand reset option overrides the context option")
    {
        ::std::array argv{"unit_test_context", "+verilator+rand+reset+1"};
        const stats_context ctx{
            {.rand_reset = ::verilator_utils::dut_context_option::rand_reset_enum::zero_reset, .argc = 2, .argv = argv.data()}
        };
        CHECK_EQ(ctx.context().randReset(), 1);
    }

    // --- 安静模式 (quiet) ---

    TEST_CASE("quiet mode defaults to disabled")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_FALSE(ctx.quiet());
        CHECK_FALSE(ctx.context().quiet());
    }

    TEST_CASE("quiet option is applied to the context before the DUT is constructed")
    {
        const quiet_probe_context ctx{
            {.quiet = true, .argc = 0, .argv = nullptr}
        };

        CHECK(ctx.quiet());
        CHECK(ctx.context().quiet());
        CHECK(ctx.dut().observed_quiet);
    }

    TEST_CASE("command line quiet option overrides the context option")
    {
        ::std::array argv{"unit_test_context", "+verilator+quiet"};
        const stats_context ctx{
            {.quiet = false, .argc = 2, .argv = argv.data()}
        };

        CHECK(ctx.quiet());
        CHECK(ctx.context().quiet());
    }

    TEST_CASE("quiet mode can be toggled after construction")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        ctx.set_quiet(true);
        CHECK(ctx.quiet());
        CHECK(ctx.context().quiet());

        ctx.set_quiet(false);
        CHECK_FALSE(ctx.quiet());
        CHECK_FALSE(ctx.context().quiet());
    }

    TEST_CASE("quiet stats report unavailable timing fields as NaN")
    {
        stats_fixture fixture{{.quiet = true}};
        const auto stats{fixture.advance(1_ns)};

        CHECK_EQ(stats.simtime, 1.0);
        CHECK_EQ(stats.simtime_str, "1ns"sv);
        CHECK(::std::isnan(stats.walltime));
        CHECK(::std::isnan(stats.cputime));
        CHECK(::std::isnan(stats.speed));
        CHECK_EQ(stats.speed_str, "不可用"sv);
        CHECK_EQ(stats.threads, 1zu);
        CHECK_GT(stats.memory_peak, 0.0);
    }

    TEST_CASE("quiet stats formatter prints unavailable timing fields")
    {
        stats_fixture fixture{{.quiet = true}};
        const auto stats{fixture.advance(250_ns)};
        const auto text{::std::format("{}"sv, stats)};

        CHECK(text.starts_with(::std::format("- 仿真器: {}\n"sv, stats.stimulator)));
        CHECK(text.contains("- 仿真时间: 250ns 挂钟时间: 不可用 仿真速度: 不可用\n"sv));
        CHECK(text.ends_with(
            ::std::format("- CPU时间: 不可用 并发线程数: {} 内存峰值: {:.3f}MB"sv, stats.threads, stats.memory_peak)));
        CHECK_EQ(static_cast<::std::size_t>(::std::ranges::count(text, '\n')), 2zu);
    }

    TEST_CASE("timing stays unavailable when quiet mode is disabled after quiet construction")
    {
        // 安静构造时模型不会启动计时器，之后关闭安静模式也无法补启动
        stats_fixture fixture{{.quiet = true}};
        fixture.ctx.set_quiet(false);
        REQUIRE_FALSE(fixture.ctx.quiet());

        const auto stats{fixture.advance(1_ns)};

        CHECK(::std::isnan(stats.walltime));
        CHECK(::std::isnan(stats.cputime));
        CHECK(::std::isnan(stats.speed));
        CHECK_EQ(stats.speed_str, "不可用"sv);
    }

    TEST_CASE("timing becomes unavailable while quiet mode is enabled after construction")
    {
        stats_fixture fixture{};
        const auto before{fixture.advance(1_ns)};
        REQUIRE_FALSE(::std::isnan(before.walltime));
        REQUIRE_FALSE(::std::isnan(before.cputime));

        fixture.ctx.set_quiet(true);
        const auto during{fixture.ctx.stats()};
        CHECK(::std::isnan(during.walltime));
        CHECK(::std::isnan(during.cputime));
        CHECK(::std::isnan(during.speed));
        CHECK_EQ(during.speed_str, "不可用"sv);

        fixture.ctx.set_quiet(false);
        const auto after{fixture.ctx.stats()};
        CHECK_FALSE(::std::isnan(after.walltime));
        CHECK_FALSE(::std::isnan(after.cputime));
        CHECK_FALSE(::std::isnan(after.speed));
    }

    // --- Verilator模型内部断言 (assert) ---

    TEST_CASE("verilator model assertions default to enabled")
    {
        CHECK(::verilator_utils::dut_context_option{}.assert_on);
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK(ctx.assert_on());
        CHECK(ctx.context().assertOn());
    }

    TEST_CASE("assert option is applied to the context before the DUT is constructed")
    {
        constexpr static ::std::array cases{true, false};

        for(const auto enable_assert: cases)
        {
            CAPTURE(enable_assert);
            const assert_probe_context ctx{
                {.assert_on = enable_assert, .argc = 0, .argv = nullptr}
            };

            CHECK_EQ(ctx.assert_on(), enable_assert);
            CHECK_EQ(ctx.context().assertOn(), enable_assert);
            CHECK_EQ(ctx.dut().observed_assert, enable_assert);
        }
    }

    TEST_CASE("command line noassert option overrides the context assert option")
    {
        ::std::array argv{"unit_test_context", "+verilator+noassert"};
        const assert_probe_context ctx{
            {.assert_on = true, .argc = 2, .argv = argv.data()}
        };

        CHECK_FALSE(ctx.assert_on());
        CHECK_FALSE(ctx.context().assertOn());
        CHECK_FALSE(ctx.dut().observed_assert);
    }

    TEST_CASE("assert mode can be toggled after construction")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        ctx.set_assert_on(false);
        CHECK_FALSE(ctx.assert_on());
        CHECK_FALSE(ctx.context().assertOn());

        ctx.set_assert_on(true);
        CHECK(ctx.assert_on());
        CHECK(ctx.context().assertOn());
    }

    // --- 线程数 (threads) ---

    TEST_CASE("thread count defaults to the Verilator adaptive value")
    {
        const ::VerilatedContext reference{};
        const threads_probe_context<1> ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_EQ(::verilator_utils::dut_context_option{}.threads, 0u);
        CHECK_EQ(ctx.threads(), reference.threads());
        CHECK_EQ(ctx.context().threads(), reference.threads());
        CHECK_EQ(ctx.dut().observed_threads, reference.threads());
    }

    TEST_CASE("threads option is applied to the context before the DUT is constructed")
    {
        constexpr static ::std::array cases{1u, 2u};

        for(const auto threads: cases)
        {
            CAPTURE(threads);
            const threads_probe_context<1> ctx{
                {.threads = threads, .argc = 0, .argv = nullptr}
            };

            CHECK_EQ(ctx.threads(), threads);
            CHECK_EQ(ctx.context().threads(), threads);
            CHECK_EQ(ctx.dut().observed_threads, threads);
        }
    }

    TEST_CASE("zero thread count leaves the thread count to the Verilator adaptive behavior")
    {
        const ::VerilatedContext reference{};
        const threads_probe_context<2> ctx{
            {.threads = 0, .argc = 0, .argv = nullptr}
        };

        // 未显式设置时，Verilator在模型线程数大于进程默认并行度时自动扩容
        const auto expected{::std::max(reference.threads(), 2u)};
        CHECK_EQ(ctx.threads(), expected);
        CHECK_EQ(ctx.context().threads(), expected);
        CHECK_EQ(ctx.dut().observed_threads, reference.threads());
        CHECK_EQ(ctx.context().threadsInModels(), 2u);
    }

    TEST_CASE("threads option can satisfy a multithreaded model")
    {
        const threads_probe_context<2> ctx{
            {.threads = 2, .argc = 0, .argv = nullptr}
        };

        CHECK_EQ(ctx.threads(), 2u);
        CHECK_EQ(ctx.context().threads(), 2u);
        CHECK_EQ(ctx.context().threadsInModels(), 2u);
        CHECK_EQ(ctx.dut().observed_threads, 2u);
    }

    // --- 顶层模块名称 (top_module_name) ---

    TEST_CASE("top module name option defaults to empty")
    { CHECK(::verilator_utils::dut_context_option{}.top_module_name.empty()); }

    TEST_CASE("top module name defaults to the current test suite name")
    {
        const top_module_name_probe_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_EQ(::std::string_view{ctx.dut().observed_top_module_name}, "verilator_utils/context"sv);
    }

    TEST_CASE("top module name option overrides the test suite name")
    {
        const top_module_name_probe_context ctx{
            {.top_module_name = "custom_top"sv, .argc = 0, .argv = nullptr}
        };

        CHECK_EQ(::std::string_view{ctx.dut().observed_top_module_name}, "custom_top"sv);
    }

    TEST_CASE("top module name option need not be null terminated")
    {
        constexpr static ::std::string_view source{"prefix_custom_top_suffix"sv};
        const auto top_module_name{source.substr(7, 10)};

        const top_module_name_probe_context ctx{
            {.top_module_name = top_module_name, .argc = 0, .argv = nullptr}
        };

        CHECK_EQ(::std::string_view{ctx.dut().observed_top_module_name}, "custom_top"sv);
    }

    // --- Verilator模型内部错误处理 ---

    TEST_CASE("error handling defaults to report and derives the maximum error limit")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };

        CHECK_EQ(ctx.scheduler().error_handle(), ::verilator_utils::error_handle_enum::report);
        CHECK_FALSE(ctx.context().fatalOnError());
        CHECK_EQ(ctx.error_limit(), ::verilator_utils::dut_context_option::max_error_limit);
        CHECK_EQ(ctx.scheduler().error_limit(), ::verilator_utils::dut_context_option::max_error_limit);
    }

    TEST_CASE("error handling option configures the Verilator context")
    {
        using enum ::verilator_utils::error_handle_enum;
        constexpr auto max_error_limit{::verilator_utils::dut_context_option::max_error_limit};

        struct case_t
        {
            error_handle_enum error_handle;
            unsigned error_limit;
            bool fatal_on_error;
            unsigned expected_error_limit;
        };

        constexpr static ::std::array cases{
            case_t{report, 0, false, max_error_limit},
            case_t{stop,   0, false, max_error_limit},
            case_t{fatal,  0, true,  1u             },
            case_t{report, 7, false, 7u             },
            case_t{stop,   7, false, 7u             },
            case_t{fatal,  7, true,  7u             },
        };

        for(const auto& [error_handle, error_limit, fatal_on_error, expected_error_limit]: cases)
        {
            CAPTURE(error_handle);
            CAPTURE(error_limit);
            const stats_context ctx{
                {.error_handle = error_handle, .error_limit = error_limit, .argc = 0, .argv = nullptr}
            };
            CHECK_EQ(ctx.scheduler().error_handle(), error_handle);
            CHECK_EQ(ctx.context().fatalOnError(), fatal_on_error);
            CHECK_EQ(ctx.error_limit(), expected_error_limit);
            CHECK_EQ(ctx.context().errorLimit(), static_cast<int>(expected_error_limit));
        }
    }

    TEST_CASE("set_error_limit validates and updates the Verilator context")
    {
        const stats_context ctx{
            {.argc = 0, .argv = nullptr}
        };
        constexpr auto max_error_limit{::verilator_utils::dut_context_option::max_error_limit};

        CHECK_THROWS_AS(ctx.set_error_limit(max_error_limit + 1u), ::verilator_utils::assertion_error);
        CHECK_EQ(ctx.error_limit(), max_error_limit);

        ctx.set_error_limit(5);
        CHECK_EQ(ctx.error_limit(), 5u);
        CHECK_EQ(ctx.context().errorLimit(), 5);

        ctx.set_error_limit(0);
        CHECK_EQ(ctx.error_limit(), max_error_limit);
    }

    TEST_CASE("invalid error limit option is rejected during construction")
    {
        constexpr auto max_error_limit{::verilator_utils::dut_context_option::max_error_limit};
        CHECK_THROWS_WITH_AS((stats_context{
                                 {.error_limit = max_error_limit + 1u, .argc = 0, .argv = nullptr}
        }),
                             ::doctest::Contains{"非法的仿真错误数上限"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("coverage data file is written when the simulation has started")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_coverage.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            stats_fixture fixture{
                {.coverage = true, .base_name = base_name}
            };
            CHECK(fixture.ctx.coverage());
            // initial_eval之后析构上下文才会写出覆盖率文件
            static_cast<void>(fixture.advance(1_ns));
        }

        REQUIRE(::std::filesystem::exists(coverage_file));
        CHECK_GT(::std::filesystem::file_size(coverage_file), 0u);
        ::std::filesystem::remove(coverage_file);
    }

    TEST_CASE("coverage data file is not written when coverage recording is disabled")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_no_coverage.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            stats_fixture fixture{{.base_name = base_name}};
            CHECK_FALSE(fixture.ctx.coverage());
            static_cast<void>(fixture.advance(1_ns));
        }

        CHECK_FALSE(::std::filesystem::exists(coverage_file));
    }

    TEST_CASE("coverage data file is not written when the simulation never starts")
    {
        const auto work_dir{::std::filesystem::temp_directory_path() / "verilator_utils_context_not_started"sv};
        ::std::filesystem::remove_all(work_dir);
        ::std::filesystem::create_directories(work_dir);
        const auto coverage_file{work_dir / "verilator_utils_context_not_started.dat"sv};
        const auto base_name{(work_dir / coverage_file.stem()).native()};

        {
            const current_path_guard cwd_guard{work_dir};
            const stats_fixture fixture{
                {.coverage = true, .base_name = base_name}
            };
            CHECK(fixture.ctx.coverage());
            // 未进入评估循环就析构，此时覆盖率数据尚未开始记录，不应写出文件
            CHECK_EQ(fixture.ctx.scheduler().eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::not_begin);
        }

        CHECK_FALSE(::std::filesystem::exists(coverage_file));
        // 未开始仿真时也不应按Verilator默认文件名在工作目录写出coverage.dat
        CHECK_FALSE(::std::filesystem::exists(work_dir / "coverage.dat"sv));
        ::std::filesystem::remove_all(work_dir);
    }

    TEST_CASE("coverage recording can be toggled after construction")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_toggle.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            stats_fixture fixture{{.base_name = base_name}};
            fixture.ctx.set_coverage(true);
            CHECK(fixture.ctx.coverage());
            static_cast<void>(fixture.advance(1_ns));
            // 析构前关闭记录，覆盖率文件不应写出
            fixture.ctx.set_coverage(false);
            CHECK_FALSE(fixture.ctx.coverage());
        }

        CHECK_FALSE(::std::filesystem::exists(coverage_file));
    }

    TEST_CASE("coverage can be enabled after the simulation has started")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_late_coverage.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            stats_fixture fixture{{.base_name = base_name}};
            CHECK_FALSE(fixture.ctx.coverage());
            // advance会调用initial_eval，之后才开启覆盖率仍应按base_name写出
            static_cast<void>(fixture.advance(1_ns));
            fixture.ctx.set_coverage(true);
            CHECK(fixture.ctx.coverage());
        }

        REQUIRE(::std::filesystem::exists(coverage_file));
        CHECK_GT(::std::filesystem::file_size(coverage_file), 0u);
        ::std::filesystem::remove(coverage_file);
    }

    TEST_CASE("write_coverage does nothing when coverage recording is disabled")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_write_disabled.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            const stats_fixture fixture{{.base_name = base_name}};
            CHECK_FALSE(fixture.ctx.coverage());
            fixture.ctx.write_coverage();
        }

        CHECK_FALSE(::std::filesystem::exists(coverage_file));
    }

    TEST_CASE("coverage counters can be written, zeroed and cleared on demand")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_manual_coverage.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};
        ::std::uint32_t counter{};

        {
            const stats_fixture fixture{
                {.coverage = true, .base_name = base_name}
            };
            auto* cov_context{fixture.ctx.context().coveragep()};
            // 按Verilator内部顺序注册一个覆盖率计数点
            cov_context->_inserti(&counter);
            cov_context->_insertf("test/context.cpp", ::std::source_location::current().line());
            cov_context->_insertp("hier", "verilator_utils_context_manual_coverage");
            counter = 5;

            fixture.ctx.write_coverage();
            REQUIRE(::std::filesystem::exists(coverage_file));
            CHECK_GT(::std::filesystem::file_size(coverage_file), 22u);  // 大于文件头

            fixture.ctx.zero_coverage();
            CHECK_EQ(counter, 0u);

            counter = 9;
            fixture.ctx.clear_coverage();
            fixture.ctx.write_coverage();
            // 清除所有计数点后只应写出文件头
            CHECK_EQ(::std::filesystem::file_size(coverage_file), 22u);
        }

        ::std::filesystem::remove(coverage_file);
    }

    // --- 可选覆盖率支持 (coverage_support) ---

    TEST_CASE("coverage support is exposed as a compile-time constant")
    {
        static_assert(stats_context::with_coverage_support);
        static_assert(!no_coverage_context::with_coverage_support);

        // 只有支持覆盖率时set_coverage才满足约束，可以正常引用
        // 反例（引用no_coverage_context::set_coverage）是编译期错误，无法在通过的用例中断言
        static_assert(requires(stats_context& ctx) { ctx.set_coverage(true); });
    }

    TEST_CASE("enabling coverage without coverage support is rejected")
    {
        CHECK_THROWS_WITH_AS((no_coverage_context{{.coverage = true}}),
                             ::doctest::Contains{"未启用覆盖率支持"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("context without coverage support reports coverage as disabled and writes no coverage file")
    {
        const auto coverage_file{::std::filesystem::temp_directory_path() / "verilator_utils_context_no_coverage_support.dat"sv};
        ::std::filesystem::remove(coverage_file);
        const auto base_name{(coverage_file.parent_path() / coverage_file.stem()).native()};

        {
            basic_stats_fixture<no_coverage_context> fixture{{.base_name = base_name}};
            CHECK_FALSE(fixture.ctx.coverage());
            const auto stats{fixture.advance(1_ns)};
            // 确认仿真已经进入评估循环，否则析构时本来就不会写出覆盖率文件
            CHECK_EQ(stats.simtime_str, "1ns"sv);
            CHECK_NE(fixture.ctx.scheduler().eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::not_begin);
            CHECK_FALSE(fixture.ctx.coverage());
        }

        CHECK_FALSE(::std::filesystem::exists(coverage_file));
    }
}
