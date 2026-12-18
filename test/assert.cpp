#include <doctest_macros.hpp>
import unit_test;

TEST_SUITE("verilator_utils/assert")
{
    using namespace ::std::string_view_literals;

    TEST_CASE("check passes without throwing")
    {
        ::verilator_utils::check{}(true);
        ::verilator_utils::check{}(true);
        ::verilator_utils::check{}(1 == 1, "消息{}"sv, 1);  // NOLINT(misc-redundant-expression)
    }

    TEST_CASE("check is usable in constant evaluation")
    {
        constexpr auto ok_result{[] {
            ::verilator_utils::check{}(true);
            ::verilator_utils::check{}(2 == 2, "常量求值消息{}"sv, 2);  // NOLINT(misc-redundant-expression)
            return true;
        }()};
        static_assert(ok_result);
    }

    TEST_CASE("check throws assertion_error with formatted message")
    {
        CHECK_THROWS_AS(::verilator_utils::check{}(false, "自定义消息{}"sv, 42), ::verilator_utils::assertion_error);
        try
        {
            ::verilator_utils::check{}(false, "自定义消息{}"sv, 42);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_EQ(error.message(), "自定义消息42"sv);
            CHECK(::std::string_view{error.what()}.contains("自定义消息42"sv));
        }
    }

    TEST_CASE("check accepts plain and default assertion messages")
    {
        try
        {
            ::verilator_utils::check{}(false);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_EQ(error.message(), "断言失败"sv);
        }

        try
        {
            ::verilator_utils::check{}(false, "纯文本消息"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_EQ(error.message(), "纯文本消息"sv);
            CHECK(::std::string_view{error.what()}.contains("纯文本消息"sv));
        }

        try
        {
            ::verilator_utils::check{}(false, "字面量消息"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_EQ(error.message(), "字面量消息"sv);
        }
    }

    TEST_CASE("assertion_error carries source location")
    {
        try
        {
            ::verilator_utils::check{}(false, "位置测试"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK(::std::string_view{error.location().file_name()}.ends_with("test/assert.cpp"sv));
            CHECK_GT(error.location().line(), 0u);
            CHECK_FALSE(::std::string_view{error.location().function_name()}.empty());
            CHECK(::std::string_view{error.what()}.contains("位置测试"sv));
            CHECK(::std::string_view{error.what()}.contains("test/assert.cpp"sv));
        }
    }

    TEST_CASE("assertion_error carries stack trace without internal frames")
    {
        try
        {
            ::verilator_utils::check{}(false, "调用栈测试"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_FALSE(error.trace().empty());
            CHECK_FALSE(error.trace().frames.empty());
            for(const auto& frame: error.trace().frames)
            {
                CHECK_FALSE(::std::string_view{frame.symbol}.contains("verilator_utils::assertion_error"sv));
            }
        }
    }

    TEST_CASE("assertion_error omits the stack trace when it is disabled")
    {
        const auto backup{::verilator_utils::assertion_config()};
        ::verilator_utils::set_assertion_config({.stacktrace = false});
        try
        {
            ::verilator_utils::check{}(false, "禁用调用栈"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            // 关闭栈回溯后异常仍携带消息与位置，但调用栈为空
            CHECK(error.trace().empty());
            CHECK(::std::string_view{error.what()}.contains("禁用调用栈"sv));
            CHECK(::std::string_view{error.what()}.contains("test/assert.cpp"sv));
            CHECK_FALSE(::std::string_view{error.what()}.contains("Stack trace"sv));
        }
        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("assertion_error message colorization follows color configuration")
    {
        const auto backup{::verilator_utils::assertion_config()};
        // 强制不使用彩色输出
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true});
        try
        {
            ::verilator_utils::check{}(false, "颜色配置测试"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK_FALSE(::std::string_view{error.what()}.contains("\033["sv));
            CHECK(::std::string_view{error.what()}.contains("颜色配置测试"sv));
        }

        // 强制使用彩色输出
        ::verilator_utils::set_assertion_config({.force_colors = true, .no_colors = false});
        try
        {
            ::verilator_utils::check{}(false, "颜色配置测试"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK(::std::string_view{error.what()}.contains("\033["sv));
            CHECK(::std::string_view{error.what()}.contains("颜色配置测试"sv));
        }

        // 恢复默认配置
        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("assertion message colorization adapts to the terminal when no color option is set")
    {
        const auto backup{::verilator_utils::assertion_config()};
        // 既未强制彩色也未禁用彩色时按标准错误输出是否为控制台自适应
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = false});
        try
        {
            ::verilator_utils::check{}(false, "自适应颜色"sv);
        }
        catch(const ::verilator_utils::assertion_error& error)
        {
            CHECK(::std::string_view{error.what()}.contains("自适应颜色"sv));
            CHECK_EQ(::std::string_view{error.what()}.contains("\033["sv), ::verilator_utils::detail::is_stderr_tty());
        }
        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("check nothrow overload reports through the test framework instead of throwing")
    {
        ::verilator_utils::check{}(::std::nothrow, true);
        ::verilator_utils::check{}(::std::nothrow, 3 == 3);  // NOLINT(misc-redundant-expression)

        // 常量求值语境下同样可用，条件成立时不影响常量求值
        constexpr auto evaluated{[] {
            ::verilator_utils::check{}(::std::nothrow, true);
            return true;
        }()};
        static_assert(evaluated);
    }

    TEST_CASE("warn reports warnings through the test framework without throwing")
    {
        static_assert(noexcept(::verilator_utils::warn{}(false)));

        ::verilator_utils::warn{}(true);
        ::verilator_utils::warn{}(true, "不报告警告{}"sv, 1);

        // 常量求值语境下不报告警告，也不影响常量求值
        constexpr auto evaluated{[] {
            ::verilator_utils::warn{}(true);
            ::verilator_utils::warn{}(true, "常量求值不报告警告{}"sv, 2);
            return true;
        }()};
        static_assert(evaluated);

        // 条件不成立时只向doctest报告警告，不抛出异常
        CHECK_NOTHROW(::verilator_utils::warn{}(false));
        CHECK_NOTHROW(::verilator_utils::warn{}(false, "纯文本警告"sv));
        CHECK_NOTHROW(::verilator_utils::warn{}(false, "测试警告{}"sv, 42));
    }

    TEST_CASE("warn appends a function stack trace starting at the caller")
    {
        const auto backup{::verilator_utils::assertion_config()};
        // 关闭彩色输出，使栈帧内容可以按纯文本匹配
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true, .stacktrace = true});
        ::clear_captured_doctest_messages();

        ::verilator_utils::warn{}(false, "纯文本栈回溯警告"sv);
        ::verilator_utils::warn{}(false, "格式化栈回溯警告{}"sv, 42);

        // 纯文本重载的报告文本附带函数栈回溯，且栈帧从调用warn的用户代码开始
        const auto* plain{::find_captured_doctest_message("纯文本栈回溯警告"sv)};
        REQUIRE_NE(plain, nullptr);
        CHECK(plain->text.contains("Stack trace (most recent call first):"sv));
        CHECK(plain->text.contains("test/assert.cpp"sv));

        // 格式化重载把格式化后的消息交给纯文本重载，因此同样附带函数栈回溯
        const auto* formatted{::find_captured_doctest_message("格式化栈回溯警告42"sv)};
        REQUIRE_NE(formatted, nullptr);
        CHECK(formatted->text.contains("Stack trace (most recent call first):"sv));
        CHECK(formatted->text.contains("test/assert.cpp"sv));

        // 断言机制自身的栈帧已从回溯中过滤
        for(const auto* message: {plain, formatted})
        {
            CHECK_FALSE(message->text.contains("verilator_utils::detail::warn"sv));
            CHECK_FALSE(message->text.contains("verilator_utils::detail::generate_assertion_trace"sv));
            CHECK_FALSE(message->text.contains("cpptrace::"sv));
        }

        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("warn omits the stack trace when stack tracing is disabled")
    {
        const auto backup{::verilator_utils::assertion_config()};
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true, .stacktrace = false});
        ::clear_captured_doctest_messages();

        ::verilator_utils::warn{}(false, "禁用栈回溯的警告{}"sv, 7);

        const auto* message{::find_captured_doctest_message("禁用栈回溯的警告7"sv)};
        REQUIRE_NE(message, nullptr);
        CHECK(message->text.contains("禁用栈回溯的警告7"sv));
        CHECK_FALSE(message->text.contains("Stack trace"sv));
        CHECK_FALSE(message->text.contains("Coroutine stack trace"sv));

        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("no_fatal_check passes without reporting and is usable in constant evaluation")
    {
        static_assert(noexcept(::verilator_utils::no_fatal_check{}(true)));

        ::verilator_utils::no_fatal_check{}(true);
        ::verilator_utils::no_fatal_check{}(true, "不报告错误{}"sv, 1);

        // 常量求值语境下条件不成立也不报告错误、不影响常量求值
        constexpr auto evaluated{[] {
            ::verilator_utils::no_fatal_check{}(true);
            ::verilator_utils::no_fatal_check{}(false);
            ::verilator_utils::no_fatal_check{}(false, "常量求值不报告错误{}"sv, 2);
            return true;
        }()};
        static_assert(evaluated);
    }

    TEST_CASE("no_fatal_check reports failed checks through the test framework without throwing" * doctest::expected_failures{3})
    {
        ::clear_captured_doctest_messages();

        CHECK_NOTHROW(::verilator_utils::no_fatal_check{}(false));
        CHECK_NOTHROW(::verilator_utils::no_fatal_check{}(false, "纯文本错误"sv));
        CHECK_NOTHROW(::verilator_utils::no_fatal_check{}(false, "测试错误{}"sv, 42));

        const auto* default_message{::find_captured_doctest_message("错误"sv)};
        REQUIRE_NE(default_message, nullptr);
        CHECK(default_message->text.starts_with("错误"sv));

        const auto* plain{::find_captured_doctest_message("纯文本错误"sv)};
        REQUIRE_NE(plain, nullptr);
        CHECK_EQ(plain->severity, ::doctest::assertType::is_check);

        const auto* formatted{::find_captured_doctest_message("测试错误42"sv)};
        REQUIRE_NE(formatted, nullptr);
        CHECK_EQ(formatted->severity, ::doctest::assertType::is_check);
    }

    TEST_CASE("no_fatal_check appends a function stack trace starting at the caller" * doctest::expected_failures{2})
    {
        const auto backup{::verilator_utils::assertion_config()};
        // 关闭彩色输出，使栈帧内容可以按纯文本匹配
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true, .stacktrace = true});
        ::clear_captured_doctest_messages();

        ::verilator_utils::no_fatal_check{}(false, "纯文本栈回溯错误"sv);
        ::verilator_utils::no_fatal_check{}(false, "格式化栈回溯错误{}"sv, 42);

        const auto* plain{::find_captured_doctest_message("纯文本栈回溯错误"sv)};
        REQUIRE_NE(plain, nullptr);
        CHECK(plain->text.contains("Stack trace (most recent call first):"sv));
        CHECK(plain->text.contains("test/assert.cpp"sv));

        const auto* formatted{::find_captured_doctest_message("格式化栈回溯错误42"sv)};
        REQUIRE_NE(formatted, nullptr);
        CHECK(formatted->text.contains("Stack trace (most recent call first):"sv));
        CHECK(formatted->text.contains("test/assert.cpp"sv));

        // 检查机制自身的栈帧已从回溯中过滤
        for(const auto* message: {plain, formatted})
        {
            CHECK_FALSE(message->text.contains("verilator_utils::detail::no_fatal_check"sv));
            CHECK_FALSE(message->text.contains("verilator_utils::detail::generate_assertion_trace"sv));
            CHECK_FALSE(message->text.contains("cpptrace::"sv));
        }

        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("no_fatal_check omits the stack trace when stack tracing is disabled" * doctest::expected_failures{1})
    {
        const auto backup{::verilator_utils::assertion_config()};
        ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true, .stacktrace = false});
        ::clear_captured_doctest_messages();

        ::verilator_utils::no_fatal_check{}(false, "禁用栈回溯的错误{}"sv, 7);

        const auto* message{::find_captured_doctest_message("禁用栈回溯的错误7"sv)};
        REQUIRE_NE(message, nullptr);
        CHECK(message->text.contains("禁用栈回溯的错误7"sv));
        CHECK_FALSE(message->text.contains("Stack trace"sv));
        CHECK_FALSE(message->text.contains("Coroutine stack trace"sv));

        ::verilator_utils::set_assertion_config(backup);
    }
}
