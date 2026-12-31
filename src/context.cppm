module;
#include <verilated_config.h>
#include <doctest_macros.hpp>
export module verilator_utils:context;
import :task;

namespace
{
    using namespace ::std::string_view_literals;
}

export namespace verilator_utils
{
    /**
     * @brief 判断类型是否是受支持的Verilator波形记录器
     *
     * 支持VCD、FST、SAIF，为void表示不使用波形记录
     * @tparam type 要判断的类型
     */
    template <typename type>
    concept is_verilator_tracer = ::verilator_utils::same_as_any<type, ::VerilatedVcdC, ::VerilatedFstC, ::VerilatedSaifC, void>;

    namespace detail
    {
        /**
         * @brief DUT上下文使用的默认命令行参数
         *
         */
        struct dut_context_default_args
        { static ::std::span<const char*> args; };

        constinit ::std::span<const char*> verilator_utils::detail::dut_context_default_args::args{};
    }  // namespace detail
}  // namespace verilator_utils

namespace verilator_utils::detail
{
    struct dut_context_coverage
    {
    };

    /**
     * @brief 获取当前测试用例名称
     *
     * @return 当前测试用例名称
     */
    ::std::string_view test_case_name()
    {
        const auto& current_test{*::doctest::getContextOptions()->currentTest};
        return current_test.m_name;
    }

    /**
     * @brief 获取当前测试套件名称
     *
     * @return 当前测试套件名称
     */
    ::std::string_view test_suite_name()
    {
        const auto& current_test{*::doctest::getContextOptions()->currentTest};
        return current_test.m_test_suite == nullptr ? "" : current_test.m_test_suite;
    }
}  // namespace verilator_utils::detail

export namespace verilator_utils
{
    /**
     * @brief DUT上下文配置参数
     *
     * @note 部分配置可通过命令行选项进行覆盖
     */
    struct dut_context_option
    {
        /// 是否启用覆盖率记录，只有在DUT上下文启用覆盖率支持时生效
        bool coverage{};
        /// 时间单位，默认值为ns，会覆盖dut内设置
        ::verilator_utils::verilator_time_unit time_unit{::verilator_utils::verilator_time_unit::ns};
        /// 时间精度，默认值为ps，会覆盖dut内设置
        ::verilator_utils::verilator_time_unit time_precision{::verilator_utils::verilator_time_unit::ps};
        /// 生成文件的基本名称，不带有后缀名，默认为doctest的测试用例名称
        ::std::string_view base_name{};
        /// 跟踪级别，默认值为0
        int trace_level{};
        /// 未初始化信号的初始化方式枚举
        enum class rand_reset_enum : ::std::uint8_t
        {
            /// 0初始化
            zero_reset,
            /// 全1初始化
            one_reset,
            /// 随机初始化
            rand_reset,
        }
        /// 未初始化信号的初始化方式
        rand_reset{rand_reset_enum::zero_reset};
        /// 是否处于安静模式，即禁用统计信息打印
        bool quiet{};
        /// 是否启用verilator模型内部断言，可通过命令行选项+verilator+noassert覆盖为关闭
        bool assert_on{true};
        /// verilator仿真错误处理方式，默认为报告并继续
        ::verilator_utils::error_handle_enum error_handle{::verilator_utils::error_handle_enum::report};
        /// 仿真错误数上限为0表示根据error_handle推导
        unsigned error_limit{};
        /// 仿真错误数上限的最大值
        constexpr static auto max_error_limit{::verilator_utils::eval_scheduler::max_error_limit};
        /// verilator随机数种子，0表示从系统默认熵池选取随机种子，默认为1，可通过命令行选项+verilator+seed+<value>覆盖
        int rand_seed{1};
        /// 线程数，0表示不设置，由Verilator按模型自适应；非0值表示显式设置的线程数
        unsigned threads{};
        /// 顶层模块名称，默认根据测试夹具名称推导
        ::std::string_view top_module_name{};
        /// 命令行参数数量，默认为传递给程序的命令行参数数量，不进行过滤
        ::std::optional<int> argc{};
        /// 命令行参数数组，默认为传递给程序的命令行参数数组，不进行过滤
        ::std::optional<const char**> argv{};
    };

    /**
     * @brief DUT上下文统计信息
     *
     */
    struct dut_context_stats
    {
        /// 仿真器名称
        constexpr static ::std::string_view stimulator{VERILATOR_PRODUCT " " VERILATOR_VERSION};
        /// 仿真时间
        ::std::string simtime_str;
        /// 仿真速度
        ::std::string speed_str;
        /// 并发线程数
        ::std::size_t threads;
        /// 仿真时间，单位为dut时间单位
        double simtime;
        /// 墙钟时间，以秒为单位，为NaN表示不可用
        double walltime;
        /// cpu时间，以秒为单位，为NaN表示不可用
        double cputime;
        /// 仿真速度，单位为dut时间单位/s，为NaN表示不可用
        double speed;
        /// 峰值内存，单位为MB
        double memory_peak;
    };

    template <::std::derived_from<::VerilatedModel> dut_t,
              ::verilator_utils::is_verilator_tracer tracer_t,
              bool coverage_support = true>
    struct dut_context;
}  // namespace verilator_utils

namespace verilator_utils::detail
{
    struct dut_context_base
    {
    protected:
        using dut_ptr_t = ::std::unique_ptr<::VerilatedModel, void (*)(::VerilatedModel*) noexcept>;
        using scheduler_t = ::verilator_utils::eval_scheduler;
        using scheduler_ptr_t = ::std::unique_ptr<scheduler_t>;
        using tracer_ptr_t = ::std::unique_ptr<::VerilatedTraceBaseC, void (*)(::VerilatedTraceBaseC*) noexcept>;

    private:
        ::std::unique_ptr<::VerilatedContext> context_{};
        dut_ptr_t dut_{nullptr, nullptr};
        // 声明顺序决定析构顺序：调度器必须在tracer之后析构，保证调度器析构期间恢复/取消的任务仍可访问tracer
        tracer_ptr_t tracer_{nullptr, nullptr};
        scheduler_ptr_t scheduler_{};
        ::std::string base_name_{};

        /**
         * @brief 在doctest断言失败时记录随机种子
         *
         */
        struct log_random_seed
        {
            const ::VerilatedContext* context;

            void operator() (::std::ostream* stream) const
            {
                constexpr auto location{::std::source_location::current()};
                ::doctest::detail::MessageBuilder msg_builder{location.file_name(),
                                                              location.line(),
                                                              ::doctest::assertType::is_warn};
                msg_builder.m_stream = stream;
                msg_builder << ::std::format("verilator_random_seed := {}"sv, static_cast<::std::size_t>(context->randSeed()));
            }
        };

        using log_random_seed_context_t = ::doctest::detail::ContextScope<log_random_seed>;
        ::std::unique_ptr<log_random_seed_context_t> random_seed_logger{};

    public:
        explicit dut_context_base(const ::verilator_utils::dut_context_option& option,
                                  dut_ptr_t (*gen_dut)(const dut_context_base&, const ::verilator_utils::dut_context_option&),
                                  scheduler_ptr_t (*gen_scheduler)(const dut_context_base&,
                                                                   const ::verilator_utils::dut_context_option&),
                                  tracer_ptr_t (*gen_tracer)(const dut_context_base&,
                                                             const ::verilator_utils::dut_context_option&))
        {
            context_ = ::std::make_unique<::VerilatedContext>();
            context_->randReset(::std::to_underlying(option.rand_reset));
            context_->quiet(option.quiet);
            context_->assertOn(option.assert_on);
            set_seed(option.rand_seed);
            if(option.threads != 0) { context_->threads(option.threads); }
            context_->commandArgs(option.argc.value_or(::verilator_utils::detail::dut_context_default_args::args.size()),
                                  option.argv.value_or(::verilator_utils::detail::dut_context_default_args::args.data()));
            dut_ = gen_dut(*this, option);
            // 覆盖dut内的timescale设置
            context_->timeprecision(::std::to_underlying(option.time_precision));
            context_->timeunit(::std::to_underlying(option.time_unit));
            tracer_ = gen_tracer(*this, option);
            scheduler_ = gen_scheduler(*this, option);
            base_name_ = option.base_name.empty() ? ::verilator_utils::detail::test_case_name() : option.base_name;
            random_seed_logger = ::std::make_unique<log_random_seed_context_t>(
                ::doctest::detail::MakeContextScope(log_random_seed{context_.get()}));
        }

        dut_context_base(const dut_context_base&) = delete;
        dut_context_base& operator= (const dut_context_base&) = delete;
        dut_context_base(dut_context_base&&) noexcept = default;
        dut_context_base& operator= (dut_context_base&&) noexcept = delete;
        ~dut_context_base() noexcept = default;

        [[nodiscard]] ::VerilatedModel* dut_ptr() const noexcept { return dut_.get(); }

        [[nodiscard]] ::VerilatedTraceBaseC* tracer_ptr() const noexcept { return tracer_.get(); }

        /**
         * @brief 执行一次调度器循环，如果启用波形记录器，则记录波形
         *
         */
        void loop_once() const { scheduler_->loop_once(); }

        /**
         * @brief 获取当前上下文中生成文件的基本名称，不带后缀名
         *
         * @return 文件基本名称
         */
        [[nodiscard]] ::std::string_view base_name() const noexcept { return base_name_; }

        /**
         * @brief 设置生成文件的基本名称，不带后缀名
         *
         * @note 由于initial_eval会创建记录文件，因此必须在initial_eval前设置
         * @param base_name 文件基本名称
         */
        void set_base_name(::std::string_view base_name)
        {
            ::verilator_utils::check{}(scheduler_->eval_stage() == scheduler_t::eval_stage_enum::not_begin,
                                       "必须在initial_eval之前设置文件基本名称"sv);
            this->base_name_ = base_name;
        }

        /**
         * @brief 获取Verilator上下文对象引用
         *
         * @return Verilator上下文对象引用
         */
        [[nodiscard]] ::VerilatedContext& context() const noexcept { return *context_; }

        /**
         * @brief 获取调度器对象引用
         *
         * @return 调度器对象引用
         */
        [[nodiscard]] scheduler_t& scheduler() const noexcept { return *scheduler_; }

        /**
         * @brief 获取当前上下文的随机种子
         *
         * @return 随机种子
         */
        [[nodiscard]] ::std::size_t seed() const noexcept { return static_cast<::std::size_t>(context_->randSeed()); }

        /**
         * @brief 设置当前上下文的随机种子
         *
         * @param seed 随机种子，0表示从系统默认熵池选取随机种子
         */
        void set_seed(int seed) const
        {
            if(seed == 0)
            {
                auto value{::std::random_device{}()};
                value &= static_cast<unsigned>(::std::numeric_limits<int>::max());
                if(value == 0) { value = 1; }
                seed = static_cast<int>(value);
            }
            context_->randSeed(seed);
        }

        /**
         * @brief 获取当前可执行文件所在路径
         *
         * @return 可执行文件所在路径
         */
        [[nodiscard]] static ::std::filesystem::path binary_path()
        { return ::std::filesystem::canonical(::verilator_utils::detail::dut_context_default_args::args[0]); }

        /**
         * @brief 获取当前上下文的仿真错误数上限
         *
         * @return 仿真错误数上限
         */
        [[nodiscard]] unsigned error_limit() const noexcept { return scheduler_->error_limit(); }

        /**
         * @brief 设置当前上下文的仿真错误数上限
         *
         * @param error_limit 仿真错误数上限
         */
        void set_error_limit(unsigned error_limit) const { scheduler_->set_error_limit(error_limit); }

        /**
         * @brief 判断当前上下文是否处于安静模式
         *
         * @return 是否处于安静模式
         */
        [[nodiscard]] bool quiet() const noexcept { return context_->quiet(); }

        /**
         * @brief 设置当前上下文的安静模式
         *
         * @param quiet 安静模式是否启用
         */
        void set_quiet(bool quiet) const noexcept { context_->quiet(quiet); }

        /**
         * @brief 获取当前上下文是否启用verilator模型内部断言
         *
         * @note 不使用assert作为名称，避免与<cassert>的assert宏冲突
         * @return 是否启用verilator模型内部断言
         */
        [[nodiscard]] bool assert_on() const noexcept { return context_->assertOn(); }

        /**
         * @brief 设置当前上下文是否启用verilator模型内部断言
         *
         * @note 通过命令行选项启用+verilator+assert+lock后修改不会生效
         * @param enable_assert 是否启用verilator模型内部断言
         */
        void set_assert_on(bool enable_assert) const noexcept { context_->assertOn(enable_assert); }

        /**
         * @brief 获取当前上下文的仿真线程数，包括主线程
         *
         * @return 仿真线程数
         */
        [[nodiscard]] unsigned threads() const noexcept { return context_->threads(); }

        /**
         * @brief 向调度器中添加任务
         *
         * @param task 要添加的任务
         * @note 相当于在绑定的调度器对象scheduler上调用add_task
         */
        void add_task(::verilator_utils::task<void> task) const { scheduler_->add_task(::std::move(task)); }

        /**
         * @brief 获取统计信息
         *
         * @return 统计信息
         */
        [[nodiscard]] ::verilator_utils::dut_context_stats stats() const
        {
            const auto simtime{scheduler_->time_in_time_unit()};
            // 时间单位的指数，e.g. fs -> -15
            const auto time_unit{context_->timeunit()};
            constexpr static auto qnan{::std::numeric_limits<double>::quiet_NaN()};
            const bool quiet_mode{quiet()};
            double walltime{qnan};
            double cputime{qnan};
            double speed{qnan};
            if(!quiet_mode)
            {
                const double measured_walltime{context_->statWallTimeSinceStart()};
                // 模型在安静模式下构造时Verilator不会启动计时，之后关闭安静模式计时也不会补启动
                if(measured_walltime != 0.0)
                {
                    walltime = measured_walltime;
                    cputime = context_->statCpuTimeSinceStart();
                    speed = simtime / walltime;
                }
            }
            const bool timing_available{!::std::isnan(walltime)};
            ::std::uint64_t memory_peak{};
            ::std::uint64_t memory_current{};
            ::VlOs::memUsageBytes(memory_peak, memory_current);

            auto scaled_speed{speed};
            // 对齐到IEEE标准
            auto scaled_time_unit{(time_unit - 2) / 3 * 3};
            if(timing_available)
            {
                scaled_speed *= ::std::pow(10.0, time_unit - scaled_time_unit);
                // 对仿真速度进行缩放，最大为s，最小为fs
                // 边界判定必须排除端点单位，否则会越过time_unit_table的范围
                while(scaled_speed > 1e3 && scaled_time_unit < 0)
                {
                    scaled_speed *= 1e-3;
                    scaled_time_unit += 3;
                }
                while(scaled_speed < 1.0 && scaled_time_unit > -15)
                {
                    scaled_speed *= 1e3;
                    scaled_time_unit -= 3;
                }
            }
            const auto scaled_time_unit_suffix{
                ::std::get<1>(*::std::ranges::find_if(::verilator_utils::detail::time_unit_table, [&](const auto& item) {
                    return ::std::get<0>(item) == scaled_time_unit;
                }))};

            return {scheduler_->time_in_string(),
                    timing_available ? ::std::format("{:.3f}{}/s"sv, scaled_speed, scaled_time_unit_suffix)
                                     : ::std::string{"不可用"sv},
                    context_->threadsInModels(),
                    simtime,
                    walltime,
                    cputime,
                    speed,
                    static_cast<double>(memory_peak) / 1024.0 / 1024.0};
        }
    };
}  // namespace verilator_utils::detail

export namespace verilator_utils
{
    /**
     * @brief DUT上下文类型
     *
     * @tparam dut_t DUT类型，必须是VerilatedModel的派生类
     * @tparam tracer_t 波形记录器类型
     * @tparam coverage_support Verilator是否开启覆盖率支持
     */
    template <::std::derived_from<::VerilatedModel> dut_t, ::verilator_utils::is_verilator_tracer tracer_t, bool coverage_support>
    struct dut_context : ::verilator_utils::detail::dut_context_base
    {
    private:
        constexpr static auto use_tracer{!::std::is_void_v<tracer_t>};
        using coverage_t = ::std::conditional_t<coverage_support, bool, ::verilator_utils::detail::dut_context_coverage>;
        [[no_unique_address]] coverage_t coverage_{};
        using ::verilator_utils::detail::dut_context_base::dut_ptr;
        using ::verilator_utils::detail::dut_context_base::tracer_ptr;

        /**
         * @brief 将波形记录到跟踪文件中
         *
         */
        static void do_trace(auto& tracer, ::VerilatedContext& context)
            requires (use_tracer)
        { tracer.dump(context.time()); }

        /**
         * @brief dut智能指针的删除器
         *
         * VerilatedModel的析构函数是`protected`的，必须转回子类进行析构
         * @param dut 指针
         */
        static void dut_deleter(::VerilatedModel* dut) noexcept { ::std::unique_ptr<dut_t> _{static_cast<dut_t*>(dut)}; }

        /**
         * @brief 创建dut
         *
         * @return dut智能指针
         */
        [[nodiscard]] dut_ptr_t gen_dut(this const ::verilator_utils::detail::dut_context_base& self,
                                        const ::verilator_utils::dut_context_option& option)
        {
            const auto test_suite{::verilator_utils::detail::test_suite_name()};
            const auto deducing_name{test_suite.empty() ? "TOP"sv : test_suite};
            // Verilator模型以C字符串接收顶层模块名称，构造std::string保证以空字符结尾
            const ::std::string top_module_name{option.top_module_name.empty() ? deducing_name : option.top_module_name};
            return dut_ptr_t{new dut_t(&self.context(), top_module_name.c_str()), &dut_deleter};
        }

        /**
         * @brief 创建调度器
         *
         * @param option 配置选项
         * @return 调度器智能指针
         */
        [[nodiscard]] scheduler_ptr_t gen_scheduler(this const ::verilator_utils::detail::dut_context_base& self,
                                                    const ::verilator_utils::dut_context_option& option)
        { return ::std::make_unique<scheduler_t>(*static_cast<dut_t*>(self.dut_ptr()), option.error_handle, option.error_limit); }

        /**
         * @brief tracer智能指针的删除器
         *
         * @param tracer 指针
         */
        static void tracer_deleter(::VerilatedTraceBaseC* tracer) noexcept
        {
            if constexpr(use_tracer) { ::std::unique_ptr<tracer_t> _{static_cast<tracer_t*>(tracer)}; }
        }

        /**
         * @brief 创建跟踪器
         *
         * @param option 配置选项
         * @return 跟踪器智能指针
         */
        [[nodiscard]] tracer_ptr_t gen_tracer(this const ::verilator_utils::detail::dut_context_base& self,
                                              const ::verilator_utils::dut_context_option& option)
        {
            if constexpr(use_tracer)
            {
                static_assert(dut_t::traceCapable, "Verilator生成代码时未开启trace支持");
                self.context().traceEverOn(true);
                tracer_ptr_t ptr{new tracer_t, &tracer_deleter};
                static_cast<dut_t*>(self.dut_ptr())->trace(ptr.get(), option.trace_level);
                return ptr;
            }
            else
            {
                return tracer_ptr_t{nullptr, nullptr};
            }
        }

    public:
        /// 是否启用覆盖率支持
        constexpr static bool with_coverage_support{coverage_support};

        /**
         * @brief 构造一个DUT上下文对象
         *
         * @param option 配置选项
         * @note 记录文件会在initial_eval时才打开
         */
        explicit dut_context(const ::verilator_utils::dut_context_option& option = {}) :
            ::verilator_utils::detail::dut_context_base{option,
                                                        &dut_context::gen_dut,
                                                        &dut_context::gen_scheduler,
                                                        &dut_context::gen_tracer}
        {
            if constexpr(coverage_support) { coverage_ = option.coverage; }
            else
            {
                ::verilator_utils::check{}(!option.coverage, "未启用覆盖率支持，设置coverage_support以启用该功能"sv);
            }
        }

        dut_context(const dut_context&) = delete;
        dut_context& operator= (const dut_context&) = delete;
        dut_context(dut_context&&) noexcept = default;
        dut_context& operator= (dut_context&&) noexcept = delete;

        ~dut_context() noexcept
        {
            if(dut_ptr() == nullptr) { return; }
            dut().final();
            if constexpr(coverage_support)
            {
                if(scheduler().eval_stage() != scheduler_t::eval_stage_enum::not_begin) { write_coverage(); }
            }
        }

        /**
         * @brief 执行调度器的初始化循环
         *
         * 如果启用波形记录器，则记录波形
         * @note 会创建波形记录文件
         */
        void initial_eval() const
        {
            scheduler().initial_eval();
            if constexpr(use_tracer)
            {
                constexpr static ::std::string_view format_string{[] static consteval noexcept {
                    if constexpr(::std::same_as<tracer_t, ::VerilatedVcdC>) { return "{}.vcd"sv; }
                    else if constexpr(::std::same_as<tracer_t, ::VerilatedFstC>) { return "{}.fst"sv; }
                    else if constexpr(::std::same_as<tracer_t, ::VerilatedSaifC>) { return "{}.saif"sv; }
                    else
                    {
                        static_assert(false, "不支持的跟踪器类型");
                    }
                }()};
                tracer().open(::std::format(format_string, base_name()).data());
                do_trace(tracer(), context());
                scheduler().register_eval_end_callback([&tracer = tracer(), &context = context()] { do_trace(tracer, context); });
            }
        }

        /**
         * @brief 获取DUT对象引用
         *
         * @return DUT对象引用
         */
        dut_t& dut() const noexcept { return *static_cast<dut_t*>(dut_ptr()); }

        /**
         * @brief 获取跟踪器引用
         *
         * 只有当tracer_t不为void，即启用跟踪器时可调用
         * @return 跟踪器引用
         */
        auto&& tracer() const noexcept
            requires (use_tracer)
        { return *static_cast<tracer_t*>(tracer_ptr()); }

        /**
         * @brief 判断当前上下文中覆盖率记录是否启用
         *
         * @return 覆盖率记录是否启用
         */
        [[nodiscard]] bool coverage() const noexcept
        {
            if constexpr(coverage_support) { return coverage_; }
            return false;
        }

        /**
         * @brief 设置覆盖率记录是否启用
         *
         * @param enable_coverage 覆盖率记录是否启用
         */
        void set_coverage(bool enable_coverage) noexcept
            requires (coverage_support)
        { coverage_ = enable_coverage; }

        /**
         * @brief 写入覆盖率文件
         *
         */
        void write_coverage() const
            requires (coverage_support)
        {
            if(coverage_) { context().coveragep()->write(::std::format("{}.dat"sv, base_name())); }
        }

        /**
         * @brief 将覆盖率计数器清零
         *
         */
        void zero_coverage() const
            requires (coverage_support)
        {
            if(coverage_) { context().coveragep()->zero(); }
        }

        /**
         * @brief 清除所有覆盖率计数器
         *
         */
        void clear_coverage() const
            requires (coverage_support)
        {
            if(coverage_) { context().coveragep()->clear(); }
        }

        /**
         * @brief 执行初始化循环，然后执行调度器循环直到调度器队列为空或者仿真结束，如果启用波形记录器，则记录波形
         *
         * @param max_eval_time 最大仿真时长，为0表示无限制
         * @note 到达最大仿真时长时触发断言失败并终止仿真
         * @note 会创建波形记录文件
         */
        void loop_until_finish(::verilator_utils::femtosecond_t max_eval_time = 0_fs) const
        {
            if(max_eval_time != 0_fs) { add_task(::verilator_utils::max_eval_time(max_eval_time)); }
            initial_eval();
            scheduler().loop_until_finish();
        }
    };
}  // namespace verilator_utils

export namespace std
{
    template <>
    struct formatter<::verilator_utils::dut_context_stats>
    {
        constexpr static auto parse(::std::format_parse_context& ctx)
        {
            return ::verilator_utils::detail::format_string::parse_no_flags(ctx,
                                                                            "无效的verilator_utils::dut_context_stats格式符"sv);
        }

        template <typename iter_t>
        static auto format(const ::verilator_utils::dut_context_stats& value, ::std::basic_format_context<iter_t, char>& ctx)
        {
            return ::std::format_to(
                ctx.out(),
                "- 仿真器: {}\n- 仿真时间: {} 挂钟时间: {} 仿真速度: {}\n- CPU时间: {} 并发线程数: {} 内存峰值: {:.3f}MB"sv,
                value.stimulator,
                value.simtime_str,
                ::std::isnan(value.walltime) ? "不可用"sv : ::std::format("{:.3f}s"sv, value.walltime),
                value.speed_str,
                ::std::isnan(value.cputime) ? "不可用"sv : ::std::format("{:.3f}s"sv, value.cputime),
                value.threads,
                value.memory_peak);
        }
    };
}  // namespace std

export namespace doctest
{
    template <>
    struct StringMaker<::verilator_utils::dut_context_stats>
    {
        static ::doctest::String convert(const ::verilator_utils::dut_context_stats& value)
        { return ::std::format("\n{}"sv, value); }
    };
}  // namespace doctest
