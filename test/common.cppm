module;
#include <verilated_config.h>
export module unit_test;
export import verilator_utils.full;

export namespace verilator_utils
{
    // 简化单元测试内使用
    using ::verilator_utils::detail::check;
    using ::verilator_utils::detail::no_fatal_check;
    using ::verilator_utils::detail::warn;
}  // namespace verilator_utils

export {
    using namespace ::verilator_utils;
    using namespace ::verilator_utils::verilator;
    using namespace ::std::string_view_literals;
}

struct verilator_version_t
{
    /// 主版本号
    ::std::size_t major{};
    /// 次版本号
    ::std::size_t minor{};

    /**
     * @brief 解析Verilator版本字符串
     *
     * @param version 版本字符串，如5.052
     * @code {.cpp}
     * constexpr auto [major, minor]{verilator_version_t{"5.052"sv}};
     * static_assert(major == 5 && minor == 52);
     * @endcode
     */
    constexpr explicit verilator_version_t(::std::string_view version)
    {
        const char* iter{version.begin()};
        const char* end{version.end()};
        const auto result{::std::from_chars(iter, end, major)};
        if(!result || *result.ptr != '.') { throw ::std::invalid_argument{::std::string{"版本解析失败"sv}}; }
        iter = ::std::next(result.ptr, 1);
        if(!::std::from_chars(iter, end, minor)) { throw ::std::invalid_argument{::std::string{"版本解析失败"sv}}; }
    }

    // 模块、隐藏友元函数和=default一起会导致GCC ICE，参见https://gcc.gnu.org/bugzilla/show_bug.cgi?id=126223
    // 此处只供单元测试使用，不是对外接口，使用更简单的普通成员函数实现

    constexpr bool operator== (const verilator_version_t&) const noexcept = default;
    constexpr auto operator<=> (const verilator_version_t&) const noexcept = default;
};

template <verilator_version_t version>
struct dummy_verilated_model : ::VerilatedModel
{
    explicit dummy_verilated_model(::VerilatedContext& context) : ::VerilatedModel{context} {}
};

/// 提供一个与VerilatedModel构造函数兼容的空基类
struct dummy_verilated_model_base
{
    explicit dummy_verilated_model_base(::VerilatedContext& /* unused */) noexcept {}
};

/// 将基类选择推迟到模板实例化时，以便重写一些可能不存在的虚函数
template <bool satisfy>
using select_base = ::std::conditional_t<satisfy, ::VerilatedModel, ::dummy_verilated_model_base>;

constexpr verilator_version_t v5_052{"5.052"sv};

template <verilator_version_t version>
    requires (version >= ::v5_052)
struct dummy_verilated_model<version> : ::select_base<version >= ::v5_052>
{
    explicit dummy_verilated_model(::VerilatedContext& context) : ::select_base<version >= ::v5_052>{context} {}

    // Verilator v5.052新增了如下纯虚函数，为其添加默认实现

private:
    void evalBegin() override {}

    void evalEnd() override {}

    void evalStatic() override {}

    void evalInitial() override {}

    void evalSample() override {}

    bool evalStl(bool /* unused */) override { return false; }

    bool evalIco(bool /* unused */) override { return false; }

    bool evalAct() override { return false; }

    bool evalInact() override { return false; }

    bool evalNba() override { return false; }

    bool evalObs() override { return false; }

    bool evalReact() override { return false; }

    void evalPostponed() override {}

    void dumpTriggersStl() override {}

    void dumpTriggersIco() override {}

    void dumpTriggersAct() override {}

    void dumpTriggersNba() override {}

    void dumpTriggersObs() override {}

    void dumpTriggersReact() override {}

    void evalFinal() override {}
};

export {
    constexpr verilator_version_t verilator_version{VERILATOR_VERSION};

    struct fake_dut : ::dummy_verilated_model<::verilator_version>
    {
        explicit fake_dut(::VerilatedContext& context) : ::dummy_verilated_model<::verilator_version>{context} {}

        void eval() {}

        [[nodiscard]] const char* hierName() const override { return "fake_dut"; }

        [[nodiscard]] const char* modelName() const override { return "fake_dut"; }

        [[nodiscard]] unsigned threads() const override { return 1u; }

        void prepareClone() const { contextp()->prepareClone(); }

        void atClone() const { contextp()->threadPoolpOnClone(); }
    };

    /// 测试用单比特信号
    struct signal_state
    { ::CData value{}; };

    /**
     * @brief 协程帧析构计数器
     *
     * 作为协程体中的局部对象使用：协程帧被销毁时，帧内局部对象的析构函数会执行。
     * 通过统计析构次数即可观察调度器在析构时是否回收了挂起在事件或等待队列上的协程帧，
     * 以及被等待或被取消的异步任务是否回收了协程帧
     *
     * @note 用法限定为在协程帧或栈上就地构造的RAII计数器：复制会多出一个析构点、
     *       移动会让移出对象仍然自增，二者都会破坏"每个计数器恰好自增一次"的前提，
     *       因此显式删除全部复制与移动操作
     */
    struct frame_destruction_counter
    {
        ::std::size_t* count;

        explicit frame_destruction_counter(::std::size_t* count) noexcept : count{count} {}

        frame_destruction_counter(const frame_destruction_counter&) = delete;
        frame_destruction_counter& operator= (const frame_destruction_counter&) = delete;
        frame_destruction_counter(frame_destruction_counter&&) = delete;
        frame_destruction_counter& operator= (frame_destruction_counter&&) = delete;

        ~frame_destruction_counter() noexcept { ++*count; }
    };

    /**
     * @brief 捕获到的doctest消息
     *
     * 用于校验warn等doctest集成点实际报告给测试框架的文本，而不依赖标准输出
     */
    struct captured_doctest_message_t
    {
        /// 消息文本
        ::std::string text;
        /// 消息的断言类型，warn报告的消息为doctest::assertType::is_warn
        ::doctest::assertType::Enum severity;
    };

    /**
     * @brief 获取已捕获的doctest消息
     *
     * @return 按报告顺序排列的消息
     */
    [[nodiscard]] ::std::vector<captured_doctest_message_t>& captured_doctest_messages() noexcept
    {
        static ::std::vector<captured_doctest_message_t> messages{};
        return messages;
    }

    /**
     * @brief 清空已捕获的doctest消息
     *
     */
    void clear_captured_doctest_messages() noexcept { captured_doctest_messages().clear(); }

    /**
     * @brief 查找包含指定片段的第一条已捕获doctest消息
     *
     * @param fragment 要查找的消息片段
     * @return 匹配的消息，未找到时为空指针
     */
    [[nodiscard]] const captured_doctest_message_t* find_captured_doctest_message(::std::string_view fragment)
    {
        const auto& messages{captured_doctest_messages()};
        const auto iter{::std::ranges::find_if(messages, [fragment](const captured_doctest_message_t& message) {
            return ::std::string_view{message.text}.contains(fragment);
        })};
        return iter == messages.end() ? nullptr : ::std::addressof(*iter);
    }

    /// 调度器测试夹具：提供已配置时间单位与精度的仿真上下文
    struct scheduler_fixture
    {
        ::VerilatedContext context{};
        ::fake_dut dut{context};

        /// @param time_unit 时间单位（负指数，-9表示ns）
        /// @param time_precision 时间精度（负指数，-12表示ps）
        /// @note eval_scheduler在构造时缓存时间单位与精度，因此必须先配置VerilatedContext再创建调度器
        explicit scheduler_fixture(::std::int32_t time_unit = -9, ::std::int32_t time_precision = -12)
        {
            context.timeunit(time_unit);
            context.timeprecision(time_precision);
        }

        // 调度器构造时会校验时间单位与时间精度，越界配置会抛出断言失败异常，因此这里不能标记noexcept
        [[nodiscard]] ::verilator_utils::eval_scheduler make_scheduler() { return ::verilator_utils::eval_scheduler{dut}; }
    };
}

namespace
{
    /**
     * @brief 把doctest报告的消息记录到捕获列表的listener
     *
     * 注册为listener而不是reporter，因此不受命令行的--reporters选项影响，每条报告的消息都会被捕获
     */
    struct doctest_message_listener final : ::doctest::IReporter
    {
        explicit doctest_message_listener(const ::doctest::ContextOptions& /* unused */) noexcept {}

        void report_query(const ::doctest::QueryData& /* unused */) override {}

        void test_run_start() override {}

        void test_run_end(const ::doctest::TestRunStats& /* unused */) override {}

        void test_case_start(const ::doctest::TestCaseData& /* unused */) override {}

        void test_case_reenter(const ::doctest::TestCaseData& /* unused */) override {}

        void test_case_end(const ::doctest::CurrentTestCaseStats& /* unused */) override {}

        void test_case_exception(const ::doctest::TestCaseException& /* unused */) override {}

        void subcase_start(const ::doctest::SubcaseSignature& /* unused */) override {}

        void subcase_end() override {}

        void log_assert(const ::doctest::AssertData& /* unused */) override {}

        void test_case_skipped(const ::doctest::TestCaseData& /* unused */) override {}

        void log_message(const ::doctest::MessageData& data) override
        { ::captured_doctest_messages().push_back({.text = data.m_string.c_str(), .severity = data.m_severity}); }
    };

    /// 注册listener的副作用变量，测试二进制启动时完成注册
    [[maybe_unused]] const int doctest_message_listener_registration{
        ::doctest::registerReporter<doctest_message_listener>("verilator_utils_message_capture", 0, false)};
}  // namespace
