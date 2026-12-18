#include <doctest_macros.hpp>
import unit_test;

namespace
{
    /**
     * @brief 返回bool值的可等待体，用于测试await_suspend的bool分支
     *
     */
    struct bool_suspend_awaiter
    {
        bool do_suspend;

        static bool await_ready() noexcept { return false; }

        bool await_suspend(auto /* handle */) noexcept { return do_suspend; }

        static void await_resume() noexcept {}
    };

    /**
     * @brief 判断挂起点位置是否为空（等价于未记录挂起点）
     *
     */
    [[nodiscard]] bool is_default_suspend_location(::std::source_location location) noexcept
    { return location.line() == 0u && location.column() == 0u && ::std::string_view{location.file_name()}.empty(); }

    /// 非std::exception派生的异常类型，用于验证as<>对未知异常类型的转换
    struct non_standard_error
    {
    };

    /// 未实现dump的同步体，用于验证with_suspend_queue的默认dump实现
    // 该对象只在栈上析构，不通过基类指针删除，与with_suspend_queue的设计一致
    // NOLINTNEXTLINE(cppcoreguidelines-virtual-class-destructor)
    struct opaque_suspend_queue : ::verilator_utils::with_suspend_queue
    {
        constexpr explicit opaque_suspend_queue(::std::source_location location = ::std::source_location::current()) noexcept :
            ::verilator_utils::with_suspend_queue{location}
        {
        }

        bool released{};
        /// 模拟挂起队列是否为空
        bool queue_empty{};

        [[nodiscard]] bool dump_empty() const noexcept override { return queue_empty; }

    protected:
        void release() noexcept override { released = true; }
    };

    /// 抛出异常的子协程：记录自身协程柄后抛出异常
    ::verilator_utils::task<void> throwing_child(::verilator_utils::task<void>::handle_t& self_handle)
    {
        self_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        throw ::std::runtime_error{::std::string{"nested failure"sv}};
    }

    /// 抛出异常的孙协程：记录自身协程柄后抛出异常
    ::verilator_utils::task<void> throwing_grandchild(::verilator_utils::task<void>::handle_t& self_handle)
    {
        self_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        throw ::std::runtime_error{::std::string{"nested failure"sv}};
    }

    /// 子协程：记录自身协程柄并等待会抛出异常的孙协程
    ::verilator_utils::task<void> throwing_middle(::verilator_utils::task<void>::handle_t& middle_handle,
                                                  ::verilator_utils::task<void>::handle_t& grandchild_handle)
    {
        middle_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        co_await throwing_grandchild(grandchild_handle);
    }

    /// 根协程：等待两层子协程，其中最内层协程抛出异常
    ::verilator_utils::task<void> nested_throwing_root(::verilator_utils::task<void>::handle_t& root_handle,
                                                       ::verilator_utils::task<void>::handle_t& middle_handle,
                                                       ::verilator_utils::task<void>::handle_t& grandchild_handle)
    {
        root_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        co_await throwing_middle(middle_handle, grandchild_handle);
    }

    /// 中间协程：处理子协程抛出的异常后抛出新的异常
    ::verilator_utils::task<void> rethrowing_middle(::verilator_utils::task<void>::handle_t& middle_handle,
                                                    ::verilator_utils::task<void>::handle_t& child_handle,
                                                    bool& child_exception_handled)
    {
        middle_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        try
        {
            co_await throwing_child(child_handle);
        }
        catch(const ::std::runtime_error&)
        {
            // 子协程的异常已被处理，其栈回溯条目不应再被父协程的新异常沿用
            child_exception_handled = true;
        }
        throw ::std::logic_error{::std::string{"new failure from parent"sv}};
    }

    /// 根协程：等待处理子协程异常后抛出新的异常的中间协程
    ::verilator_utils::task<void> rethrowing_root(::verilator_utils::task<void>::handle_t& root_handle,
                                                  ::verilator_utils::task<void>::handle_t& middle_handle,
                                                  ::verilator_utils::task<void>::handle_t& child_handle,
                                                  bool& child_exception_handled)
    {
        root_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
        co_await rethrowing_middle(middle_handle, child_handle, child_exception_handled);
    }

    /// 可在eval中模拟Verilator模型内部错误的桩DUT
    struct error_dut : ::fake_dut
    {
        /// 待注入的错误数量
        unsigned pending_errors{};
        /// 每次eval注入的错误数量上限
        unsigned errors_per_eval{1};

        explicit error_dut(::VerilatedContext& context) : ::fake_dut{context} {}

        /// 按单次eval的错误数上限注入模型内部错误
        void inject_error()
        {
            auto* const context{contextp()};
            for(unsigned injected{}; injected != errors_per_eval && pending_errors != 0; ++injected)
            {
                --pending_errors;
                context->errorCountInc();
                // 模拟Verilator在错误数到达上限时结束仿真
                if(context->errorCount() >= context->errorLimit())
                {
                    context->gotError(true);
                    context->gotFinish(true);
                    break;
                }
            }
        }
    };

    /// 模型错误处理测试夹具
    struct model_error_fixture
    {
        ::VerilatedContext context{};
        ::error_dut dut{context};

        model_error_fixture()
        {
            context.timeunit(-9);
            context.timeprecision(-12);
        }

        /// 构造使用函数指针评估回调的调度器，以便注入模型内部错误
        [[nodiscard]] ::verilator_utils::eval_scheduler
            make_scheduler(::verilator_utils::error_handle_enum error_handle = ::verilator_utils::error_handle_enum::report,
                           unsigned error_limit = 0)
        {
            return ::verilator_utils::eval_scheduler{
                dut,
                [](::VerilatedModel& model) { dynamic_cast<::error_dut&>(model).inject_error(); },
                error_handle,
                error_limit};
        }
    };

}  // namespace

TEST_SUITE("verilator_utils/scheduler")
{
    using namespace ::verilator_utils::literals;

    TEST_CASE("task supports handle access and nested await")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        auto child{[] -> ::verilator_utils::task<void> { co_return; }()};

        ::verilator_utils::task<void>::handle_t parent_handle;
        const auto parent{[&] -> ::verilator_utils::task<void> {
            const auto handle{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
            CHECK(handle);
            parent_handle = handle;
            CHECK_EQ(handle.promise().status, ::verilator_utils::task<void>::status_enum::running);
            co_await child;
        }};
        auto parent_task{parent()};
        const auto expected_parent_handle{parent_task.handle()};

        CHECK(parent_task);
        CHECK(child);
        CHECK_EQ(parent_task.promise().status, ::verilator_utils::task<void>::status_enum::initial_suspend);
        CHECK_EQ(child.promise().status, ::verilator_utils::task<void>::status_enum::initial_suspend);
        scheduler.add_task(::std::move(parent_task));
        scheduler.loop_until_finish();
        CHECK_EQ(parent_handle, expected_parent_handle);
        CHECK(child.done());
    }

    TEST_CASE("task returns values from nested coroutines after suspension")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        int result{};

        auto child{[] -> ::verilator_utils::task<int> {
            co_await ::verilator_utils::wait_time(2_ps);
            co_return 42;
        }()};
        const auto parent{[&] -> ::verilator_utils::task<void> { result = co_await child; }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        CHECK_EQ(result, 42);
        CHECK_EQ(scheduler.time_in_time_precision(), 2u);
        CHECK(child.done());
    }

    TEST_CASE("task transfers move-only return values")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::std::unique_ptr<int> result;

        auto child{[] -> ::verilator_utils::task<::std::unique_ptr<int>> { co_return ::std::make_unique<int>(17); }()};
        const auto parent{[&] -> ::verilator_utils::task<void> { result = co_await child; }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        REQUIRE(result);
        CHECK_EQ(*result, 17);
        CHECK(child.done());
    }

    TEST_CASE("task preserves mutable references through suspension and nested awaits")
    {
        static_assert(::std::same_as<::verilator_utils::task<int&>::promise_type::return_type, int&>);

        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        int value{17};
        int* result{};

        auto child{[&](this auto) -> ::verilator_utils::task<int&> {
            co_await ::verilator_utils::wait_time(1_ps);
            co_return value;
        }()};
        auto forwarding_task{[&](this auto) -> ::verilator_utils::task<int&> { co_return co_await child; }()};
        const auto parent{[&] -> ::verilator_utils::task<void> {
            int& reference{co_await forwarding_task};
            result = ::std::addressof(reference);
            reference = 23;
        }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        CHECK_EQ(result, ::std::addressof(value));
        CHECK_EQ(value, 23);
        CHECK(child.done());
        CHECK(forwarding_task.done());
        CHECK_EQ(::std::addressof(child.promise().result()), ::std::addressof(value));
        CHECK_EQ(::std::addressof(forwarding_task.promise().result()), ::std::addressof(value));
    }

    TEST_CASE("task preserves const references")
    {
        static_assert(::std::same_as<::verilator_utils::task<const int&>::promise_type::return_type, const int&>);

        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        const int value{31};
        const int* result{};

        auto child{[&](this auto) -> ::verilator_utils::task<const int&> { co_return value; }()};
        const auto parent{[&] -> ::verilator_utils::task<void> {
            const int& reference{co_await child};
            result = ::std::addressof(reference);
        }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        CHECK_EQ(result, ::std::addressof(value));
        CHECK_EQ(*result, 31);
        CHECK(child.done());
        CHECK_EQ(::std::addressof(child.promise().result()), ::std::addressof(value));
    }

    TEST_CASE("value-returning task keeps the original exception type inside the parent")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool observed_exception{};
        bool observed_wrapped{};
        bool consumed_result{};

        auto child{[] -> ::verilator_utils::task<int> {
            co_await ::verilator_utils::wait_time(1_ps);
            throw ::std::runtime_error{::std::string{"value task failure"sv}};
            co_return 0;
        }()};
        const auto parent{[&] -> ::verilator_utils::task<void> {
            try
            {
                static_cast<void>(co_await child);
                consumed_result = true;
            }
            catch(const ::verilator_utils::coroutine_exception&)
            {
                // 未回溯到根协程，父协程不应收到带栈回溯的包装异常
                observed_wrapped = true;
            }
            catch(const ::std::runtime_error& exception)
            {
                observed_exception = ::std::string_view{exception.what()} == "value task failure"sv;
            }
        }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        CHECK(observed_exception);
        CHECK_FALSE(observed_wrapped);
        CHECK_FALSE(consumed_result);
        CHECK(child.done());
        // 子协程的承诺体保存原始异常，栈回溯在等待子协程时移交给父协程
        CHECK_THROWS_AS(child.rethrow_exception(), ::std::runtime_error);
        CHECK(child.promise().stacktrace.empty());
    }

    TEST_CASE("task supports move construction assignment detach and destroy")
    {
        auto task{[] -> ::verilator_utils::task<void> { co_return; }()};
        auto original_handle{task.handle()};

        const ::verilator_utils::task<void> moved{::std::move(task)};
        // The moved-from state is part of task's move-construction contract.
        // NOLINTNEXTLINE(bugprone-use-after-move)
        CHECK_FALSE(task);
        CHECK(moved);
        CHECK_EQ(moved.handle(), original_handle);

        ::verilator_utils::task<void> assigned{[] -> ::verilator_utils::task<void> { co_return; }()};
        original_handle = assigned.handle();
        const auto detached_handle{assigned.detach()};
        CHECK_FALSE(assigned);
        CHECK_EQ(detached_handle, original_handle);
        detached_handle.destroy();

        auto destroy_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        destroy_task.destroy();
        CHECK_FALSE(destroy_task);
    }

    TEST_CASE("task accessors reject a task that was moved from")
    {
        auto source{[] -> ::verilator_utils::task<void> { co_return; }()};
        const auto owner{::std::move(source)};

        CHECK(owner.joinable());
        // 移动后源对象不再绑定协程，需要协程的访问器都触发断言而不是解引用空句柄
        // NOLINTBEGIN(bugprone-use-after-move)
        CHECK_FALSE(source.joinable());
        CHECK_THROWS_WITH_AS(static_cast<void>(source.done()),
                             ::doctest::Contains{"不能检查是否完成"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(source.resume(), ::doctest::Contains{"不能恢复执行"}, ::verilator_utils::assertion_error);
        // rethrow_exception转发给promise，因此报告的是承诺体的检查
        CHECK_THROWS_WITH_AS(source.rethrow_exception(),
                             ::doctest::Contains{"不能获取承诺体"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(static_cast<void>(source.promise()),
                             ::doctest::Contains{"不能获取承诺体"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(static_cast<void>(source.cancel_possible()),
                             ::doctest::Contains{"不能检查取消状态"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(static_cast<void>(source.cancel_requested()),
                             ::doctest::Contains{"不能检查取消状态"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(source.cancel(), ::doctest::Contains{"不能取消"}, ::verilator_utils::assertion_error);
        // NOLINTEND(bugprone-use-after-move)
    }

    TEST_CASE("task accessors reject a detached or destroyed task")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        auto detached{[] -> ::verilator_utils::task<void> { co_return; }()};
        const auto handle{detached.detach()};
        // 句柄所有权转移后任务不再绑定协程
        CHECK_FALSE(detached.joinable());
        CHECK_THROWS_WITH_AS(static_cast<void>(detached.cancel_requested()),
                             ::doctest::Contains{"不能检查取消状态"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(detached.resume(), ::doctest::Contains{"不能恢复执行"}, ::verilator_utils::assertion_error);
        handle.destroy();

        auto destroyed{[] -> ::verilator_utils::task<void> { co_return; }()};
        destroyed.destroy();
        CHECK_FALSE(destroyed.joinable());
        CHECK_THROWS_WITH_AS(static_cast<void>(destroyed.done()),
                             ::doctest::Contains{"不能检查是否完成"},
                             ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(destroyed.rethrow_exception(),
                             ::doctest::Contains{"不能获取承诺体"},
                             ::verilator_utils::assertion_error);
        // 调度器入口同样依赖该检查拒绝空任务
        CHECK_THROWS_WITH_AS(scheduler.add_task(::std::move(destroyed)),
                             ::doctest::Contains{"不能获取承诺体"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("add_task rejects a task bound to a different scheduler")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::scheduler_fixture other_fixture{};
        auto other_scheduler{other_fixture.make_scheduler()};

        auto bound_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        bound_task.promise().scheduler = ::std::addressof(other_scheduler);
        CHECK_THROWS_WITH_AS(scheduler.add_task(::std::move(bound_task)),
                             ::doctest::Contains{"调度器"},
                             ::verilator_utils::assertion_error);

        // 未绑定调度器或已绑定到当前调度器的任务可以正常添加
        auto unbound_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        auto same_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        same_task.promise().scheduler = ::std::addressof(scheduler);
        CHECK_NOTHROW(scheduler.add_task(::std::move(unbound_task)));
        CHECK_NOTHROW(scheduler.add_task(::std::move(same_task)));
        scheduler.loop_until_finish();
    }

    TEST_CASE("add_task rejects a task that already started executing")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        // 手动绑定调度器并驱动到完成：任务一旦离开initial_suspend，就不能再交给调度器接管
        auto finished_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        finished_task.promise().scheduler = ::std::addressof(scheduler);
        finished_task.resume();
        REQUIRE(finished_task.done());
        CHECK_EQ(finished_task.promise().status, ::verilator_utils::task<void>::status_enum::finished);
        CHECK(finished_task.promise().parent == nullptr);
        CHECK_THROWS_WITH_AS(scheduler.add_task(::std::move(finished_task)),
                             ::doctest::Contains{"已开始执行"},
                             ::verilator_utils::assertion_error);

        // 取消请求同样让状态离开initial_suspend，已取消待执行的任务不接受注册
        auto canceled_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        canceled_task.promise().scheduler = ::std::addressof(scheduler);
        canceled_task.cancel();
        CHECK_EQ(canceled_task.promise().status, ::verilator_utils::task<void>::status_enum::cancel_requested);
        CHECK(canceled_task.promise().parent == nullptr);
        CHECK_THROWS_WITH_AS(scheduler.add_task(::std::move(canceled_task)),
                             ::doctest::Contains{"已开始执行"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("add_task rejects a non-async task already bound to a parent")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        const auto parent_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        auto child_task{[] -> ::verilator_utils::task<void> { co_return; }()};
        child_task.promise().parent = ::verilator_utils::detail::coroutine_pair{parent_task.handle()};

        // 状态仍未开始，拒绝的原因只能是父任务绑定
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::initial_suspend);
        CHECK_FALSE(child_task.promise().is_async);
        CHECK(child_task.promise().parent != nullptr);
        CHECK_THROWS_WITH_AS(scheduler.add_task(::std::move(child_task)),
                             ::doctest::Contains{"父任务"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("add_task accepts an async task already bound to its parent")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool child_ran{};
        bool joined{};

        // spawn_pool在注册前先绑定父任务，add_task必须放行这条合法的异步注册路径
        const auto parent{[&] -> ::verilator_utils::task<void> {
            auto pool{co_await ::verilator_utils::spawn_pool()};
            const auto child{[&] -> ::verilator_utils::task<void> {
                child_ran = true;
                co_return;
            }};
            pool.add_task(child());
            co_await pool.join_all();
            joined = true;
        }};

        CHECK_NOTHROW(scheduler.add_task(parent()));
        scheduler.loop_until_finish();
        CHECK(child_ran);
        CHECK(joined);
    }

    TEST_CASE("task records regular exceptions and ignores finish exceptions when rethrowing")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool caught_regular{};

        // 任务必须绑定到调度器：由父协程等待子任务，从而在子任务帧仍存活时检查承诺体状态
        auto failing_task{[] -> ::verilator_utils::task<void> {
            throw ::std::runtime_error{::std::string{"regular failure"sv}};
            co_return;
        }()};
        const auto failing_parent{
            [&] -> ::verilator_utils::task<void> {
                try
                {
                    co_await failing_task;
                }
                catch(const ::std::runtime_error& exception)
                {
                    caught_regular = ::std::string_view{exception.what()} == "regular failure"sv;
                }
            },
        };
        scheduler.add_task(failing_parent());
        scheduler.loop_until_finish();

        CHECK(caught_regular);
        CHECK(failing_task.done());
        CHECK(failing_task.promise().with_unhandled_exception());
        // 子任务保存的是原始异常类型，根协程之外不注入协程栈回溯
        CHECK_THROWS_AS(failing_task.rethrow_exception(), ::std::runtime_error);

        // eval_finish_exception不会被记录为未处理异常，因此重新抛出时被忽略
        auto finish_task{[] -> ::verilator_utils::task<void> { co_await eval_finish(); }()};
        const auto finish_parent{[&] -> ::verilator_utils::task<void> { co_await finish_task; }};
        scheduler.add_task(finish_parent());
        scheduler.loop_until_finish();

        CHECK(finish_task.done());
        CHECK_FALSE(finish_task.promise().with_unhandled_exception());
        CHECK_NOTHROW(finish_task.rethrow_exception());
    }

    TEST_CASE("aborted task reports exited but not finished")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool parent_caught{};

        // 子任务通过异常退出；父任务消费该异常，使子任务帧在检查时仍然存活
        auto failing_task{[] -> ::verilator_utils::task<void> {
            throw ::std::runtime_error{::std::string{"aborted failure"sv}};
            co_return;
        }()};
        const auto failing_parent{
            [&] -> ::verilator_utils::task<void> {
                try
                {
                    co_await failing_task;
                }
                catch(const ::std::runtime_error&)
                {
                    parent_caught = true;
                }
            },
        };
        scheduler.add_task(failing_parent());
        scheduler.loop_until_finish();

        CHECK(parent_caught);
        REQUIRE(failing_task.done());
        CHECK_EQ(failing_task.promise().status, ::verilator_utils::task<void>::status_enum::aborted);
        CHECK(failing_task.promise().is_coroutine_exited());
        CHECK_FALSE(failing_task.promise().is_coroutine_finished());

        // 尚未启动的任务既未退出也未完成
        const auto never_started{[] -> ::verilator_utils::task<void> { co_return; }()};
        CHECK_FALSE(never_started.promise().is_coroutine_exited());
        CHECK_FALSE(never_started.promise().is_coroutine_finished());
    }

    TEST_CASE("coroutine_exception converts back to the original exception type")
    {
        const ::verilator_utils::coroutine_exception exception{
            ::std::make_exception_ptr(::std::runtime_error{::std::string{"original failure"sv}})};

        // 按原始异常类型转换，取回的指针指向承诺体持有的原始异常对象
        const auto* original{exception.as<::std::runtime_error>()};
        REQUIRE_NE(original, nullptr);
        CHECK_EQ(::std::string_view{original->what()}, "original failure"sv);
        // 允许按原始异常的基类转换
        CHECK_NE(exception.as<::std::exception>(), nullptr);
        // 类型不匹配时返回空指针
        CHECK_EQ(exception.as<::std::logic_error>(), nullptr);
        CHECK_EQ(exception.as<int>(), nullptr);
        // 没有栈回溯时what()只包含原始异常消息
        CHECK_EQ(::std::string_view{exception.what()}, "original failure\nCoroutine stack trace unavailable"sv);

        // 非std::exception派生的异常仍可按原始类型转换，但无法按std::exception转换
        const ::verilator_utils::coroutine_exception non_standard{::std::make_exception_ptr(::non_standard_error{})};
        CHECK_NE(non_standard.as<::non_standard_error>(), nullptr);
        CHECK_EQ(non_standard.as<::std::exception>(), nullptr);
        CHECK_EQ(::std::string_view{non_standard.what()}, "unknown\nCoroutine stack trace unavailable"sv);
    }

    TEST_CASE("uncaught nested exception is wrapped with the coroutine stack trace at the root")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t root_handle{};
        ::verilator_utils::task<void>::handle_t middle_handle{};
        ::verilator_utils::task<void>::handle_t grandchild_handle{};
        bool wrapped{};
        bool recovered_original{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        scheduler.add_task(nested_throwing_root(root_handle, middle_handle, grandchild_handle));
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            wrapped = true;
            frames = exception.stacktrace().frames;
            // 原始异常类型可通过as<>取回
            const auto* original{exception.as<::std::runtime_error>()};
            REQUIRE_NE(original, nullptr);
            recovered_original = ::std::string_view{original->what()} == "nested failure"sv;
            CHECK_EQ(exception.as<::std::logic_error>(), nullptr);
            // what()同时包含原始异常消息与协程栈回溯
            CHECK_EQ(::std::string{exception.what()}, ::doctest::Contains{"nested failure"});
            CHECK_EQ(::std::string{exception.what()}, ::doctest::Contains{"Coroutine stack trace"});
        }

        CHECK(wrapped);
        CHECK(recovered_original);
        using type_t = ::verilator_utils::detail::promise_base::coroutine_type_enum;
        REQUIRE_EQ(frames.size(), 3u);
        // 帧顺序：抛出异常的协程在最前，逐层回溯到根协程
        CHECK_EQ(frames[0].coroutine_frame_ptr, grandchild_handle.address());
        CHECK_EQ(frames[0].type, type_t::sub_coroutine);
        CHECK_EQ(frames[1].coroutine_frame_ptr, middle_handle.address());
        CHECK_EQ(frames[1].type, type_t::sub_coroutine);
        CHECK_EQ(frames[2].coroutine_frame_ptr, root_handle.address());
        CHECK_EQ(frames[2].type, type_t::root_coroutine);
        // 抛出异常的协程记录了异常抛出的位置
        CHECK(::std::string_view{frames[0].location.function_name()}.contains("throwing_grandchild"sv));
        CHECK(::std::string_view{frames[0].location.file_name()}.ends_with("scheduler.cpp"sv));
        CHECK_GT(static_cast<int>(frames[0].location.line()), 0);
    }

    TEST_CASE("awaiting parent keeps the original exception type and receives the child stack trace")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t child_handle{};
        bool caught_original{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        const auto root{
            [&] -> ::verilator_utils::task<void> {
                // 协程柄必须在try块之外获取：co_await不允许出现在异常处理块中
                const auto self{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                try
                {
                    co_await throwing_child(child_handle);
                }
                catch(const ::std::runtime_error& exception)
                {
                    caught_original = ::std::string_view{exception.what()} == "nested failure"sv;
                    // 子协程的栈回溯条目已传播到当前承诺体
                    frames = self.promise().stacktrace.frames;
                }
            },
        };
        scheduler.add_task(root());
        CHECK_NOTHROW(scheduler.loop_until_finish());

        CHECK(caught_original);
        using type_t = ::verilator_utils::detail::promise_base::coroutine_type_enum;
        REQUIRE_EQ(frames.size(), 2u);
        CHECK_EQ(frames[0].coroutine_frame_ptr, child_handle.address());
        CHECK_EQ(frames[0].type, type_t::sub_coroutine);
        CHECK_EQ(frames[1].type, type_t::root_coroutine);
    }

    TEST_CASE("parent re-captures the coroutine stack trace when it throws a new exception")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t root_handle{};
        ::verilator_utils::task<void>::handle_t middle_handle{};
        ::verilator_utils::task<void>::handle_t child_handle{};
        bool wrapped{};
        bool recovered_new_exception{};
        bool child_exception_handled{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        scheduler.add_task(rethrowing_root(root_handle, middle_handle, child_handle, child_exception_handled));
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            wrapped = true;
            frames = exception.stacktrace().frames;
            // 根协程注入的是父协程抛出的新异常
            const auto* original{exception.as<::std::logic_error>()};
            REQUIRE_NE(original, nullptr);
            recovered_new_exception = ::std::string_view{original->what()} == "new failure from parent"sv;
            // 已被父协程处理掉的旧异常不再与新异常关联
            CHECK_EQ(exception.as<::std::runtime_error>(), nullptr);
        }

        CHECK(wrapped);
        CHECK(recovered_new_exception);
        // 父协程确实处理了子协程的异常后才抛出新的异常
        CHECK(child_exception_handled);
        using type_t = ::verilator_utils::detail::promise_base::coroutine_type_enum;
        // 子协程残留的栈回溯条目被丢弃，重新捕获的是抛出异常的父协程及其调用链
        REQUIRE_EQ(frames.size(), 2u);
        CHECK_EQ(frames[0].coroutine_frame_ptr, middle_handle.address());
        CHECK_EQ(frames[0].type, type_t::sub_coroutine);
        CHECK_EQ(frames[1].coroutine_frame_ptr, root_handle.address());
        CHECK_EQ(frames[1].type, type_t::root_coroutine);
        // 已被处理的异常所属协程帧不会残留在新异常的栈回溯中
        CHECK(::std::ranges::none_of(frames,
                                     [&](const auto& frame) { return frame.coroutine_frame_ptr == child_handle.address(); }));
        // 帧位置来自父协程中抛出异常的语句
        CHECK(::std::string_view{frames[0].location.function_name()}.contains("rethrowing_middle"sv));
        CHECK(::std::string_view{frames[0].location.file_name()}.ends_with("scheduler.cpp"sv));
        CHECK_GT(static_cast<int>(frames[0].location.line()), 0);
    }

    TEST_CASE("root re-captures the coroutine stack trace when it throws a new exception")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t root_handle{};
        ::verilator_utils::task<void>::handle_t child_handle{};
        bool wrapped{};
        bool child_exception_handled{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        const auto root{
            [&] -> ::verilator_utils::task<void> {
                root_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
                try
                {
                    co_await throwing_child(child_handle);
                }
                catch(const ::std::runtime_error&)
                {
                    // 子协程的异常已被处理，其栈回溯条目不应再被根协程的新异常沿用
                    child_exception_handled = true;
                }
                throw ::std::logic_error{::std::string{"new failure from root"sv}};
            },
        };
        scheduler.add_task(root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            wrapped = true;
            frames = exception.stacktrace().frames;
            const auto* original{exception.as<::std::logic_error>()};
            REQUIRE_NE(original, nullptr);
            CHECK_EQ(::std::string_view{original->what()}, "new failure from root"sv);
            // 已被根协程处理掉的旧异常不再与新异常关联
            CHECK_EQ(exception.as<::std::runtime_error>(), nullptr);
        }

        CHECK(wrapped);
        // 根协程确实处理了子协程的异常后才抛出新的异常
        CHECK(child_exception_handled);
        // 根协程重新捕获自身帧：子协程残留的栈回溯条目被丢弃
        REQUIRE_EQ(frames.size(), 1u);
        CHECK_EQ(frames[0].coroutine_frame_ptr, root_handle.address());
        CHECK_EQ(frames[0].type, ::verilator_utils::detail::promise_base::coroutine_type_enum::root_coroutine);
        CHECK(::std::ranges::none_of(frames,
                                     [&](const auto& frame) { return frame.coroutine_frame_ptr == child_handle.address(); }));
        CHECK(::std::string_view{frames[0].location.file_name()}.ends_with("scheduler.cpp"sv));
        CHECK_GT(static_cast<int>(frames[0].location.line()), 0);
    }

    TEST_CASE("rethrow of the handled child exception keeps the propagated stack trace")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t root_handle{};
        ::verilator_utils::task<void>::handle_t child_handle{};
        bool wrapped{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        const auto root{
            [&] -> ::verilator_utils::task<void> {
                root_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
                try
                {
                    co_await throwing_child(child_handle);
                }
                catch(const ::std::runtime_error&)
                {
                    // 重新抛出的是同一个异常，其栈回溯条目应当继续沿用
                    throw;
                }
            },
        };
        scheduler.add_task(root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            wrapped = true;
            frames = exception.stacktrace().frames;
            const auto* original{exception.as<::std::runtime_error>()};
            REQUIRE_NE(original, nullptr);
            CHECK_EQ(::std::string_view{original->what()}, "nested failure"sv);
        }

        CHECK(wrapped);
        // 异常未被替换，子协程捕获到的完整调用链保持不变
        using type_t = ::verilator_utils::detail::promise_base::coroutine_type_enum;
        REQUIRE_EQ(frames.size(), 2u);
        CHECK_EQ(frames[0].coroutine_frame_ptr, child_handle.address());
        CHECK_EQ(frames[0].type, type_t::sub_coroutine);
        CHECK_EQ(frames[1].coroutine_frame_ptr, root_handle.address());
        CHECK_EQ(frames[1].type, type_t::root_coroutine);
    }

    TEST_CASE("root coroutine that throws directly keeps its own stack trace frame")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::verilator_utils::task<void>::handle_t root_handle{};
        bool wrapped{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};

        const auto root{
            [&] -> ::verilator_utils::task<void> {
                root_handle = co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>();
                throw ::std::runtime_error{::std::string{"direct failure"sv}};
            },
        };
        scheduler.add_task(root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            wrapped = true;
            frames = exception.stacktrace().frames;
            const auto* original{exception.as<::std::runtime_error>()};
            REQUIRE_NE(original, nullptr);
            CHECK_EQ(::std::string_view{original->what()}, "direct failure"sv);
        }

        CHECK(wrapped);
        // 根协程没有父协程，栈回溯只包含根协程自身
        REQUIRE_EQ(frames.size(), 1u);
        CHECK_EQ(frames[0].coroutine_frame_ptr, root_handle.address());
        CHECK_EQ(frames[0].type, ::verilator_utils::detail::promise_base::coroutine_type_enum::root_coroutine);
        CHECK(::std::string_view{frames[0].location.file_name()}.ends_with("scheduler.cpp"sv));
        CHECK_GT(static_cast<int>(frames[0].location.line()), 0);
    }

    TEST_CASE("time waits advance the simulated time and format correctly")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        CHECK_EQ(scheduler.time_in_time_precision(), 0u);
        CHECK_EQ(scheduler.time_in_time_unit(), 0.0);
        CHECK_EQ(scheduler.time_in_string(), "0ns"sv);

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(5_ps);
                CHECK_EQ(scheduler.time_in_time_precision(), 5u);
                CHECK_EQ(scheduler.time_in_string(), "0.005ns"sv);
                co_await ::verilator_utils::wait_time(2_ns);
                CHECK_EQ(scheduler.time_in_time_precision(), 2'005u);
                CHECK_EQ(scheduler.time_in_string(), "2.005ns"sv);
            },
        };

        scheduler.add_task(task());
        scheduler.loop_until_finish();
    }

    TEST_CASE("time formatting keeps the unit selected by timeunit")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        fixture.context.timeunit(-12);

        const auto&& task{[&] -> ::verilator_utils::task<void> {
            CHECK_EQ(scheduler.time_in_string(), "1ns"sv);
            co_await ::verilator_utils::wait_time(999_ns);
            CHECK_EQ(scheduler.time_in_string(), "1000ns"sv);
        }};

        fixture.context.time(1'000u);
        scheduler.add_task(task());
        scheduler.loop_until_finish();
    }

    TEST_CASE("time formatting groups decimal timeunits by SI unit")
    {
        struct test_case
        {
            ::std::int32_t time_unit;
            ::std::string_view expected;
        };

        constexpr static ::std::array test_cases{
            test_case{0,   "1s"sv   },
            test_case{-1,  "100ms"sv},
            test_case{-3,  "1ms"sv  },
            test_case{-7,  "100ns"sv},
            test_case{-8,  "10ns"sv },
            test_case{-9,  "1ns"sv  },
            test_case{-10, "100ps"sv},
            test_case{-11, "10ps"sv },
            test_case{-12, "1ps"sv  },
        };

        for(auto&& [time_unit, expected]: test_cases)
        {
            CAPTURE(time_unit);
            ::scheduler_fixture fixture{time_unit, time_unit};
            const auto scheduler{fixture.make_scheduler()};
            fixture.context.time(1u);
            CHECK_EQ(scheduler.time_in_string(), expected);
        }
    }

    TEST_CASE("time formatting outputs exact decimal digits with integer arithmetic")
    {
        struct test_case
        {
            ::std::int32_t time_unit;
            ::std::int32_t time_precision;
            ::std::uint64_t time;
            ::std::string_view expected;
        };

        constexpr static ::std::array test_cases{
            test_case{-9, -12, 1u,                                            "0.001ns"sv                 },
            test_case{-9, -12, 1'000u,                                        "1ns"sv                     },
            test_case{-9, -12, 1'001u,                                        "1.001ns"sv                 },
            test_case{-9, -10, 1u,                                            "0.1ns"sv                   },
            test_case{-9, -10, 10u,                                           "1ns"sv                     },
            test_case{-9, -10, 11u,                                           "1.1ns"sv                   },
            test_case{-9, -12, 1'000'000'001u,                                "1000000.001ns"sv           },
            test_case{-9, -12, ::std::numeric_limits<::std::uint64_t>::max(), "18446744073709551.615ns"sv },
            test_case{-7, -7,  ::std::numeric_limits<::std::uint64_t>::max(), "1844674407370955161500ns"sv},
        };

        for(auto&& [time_unit, time_precision, time, expected]: test_cases)
        {
            CAPTURE(time_unit);
            CAPTURE(time_precision);
            CAPTURE(time);
            ::scheduler_fixture fixture{time_unit, time_precision};
            const auto scheduler{fixture.make_scheduler()};
            fixture.context.time(time);
            CHECK_EQ(scheduler.time_in_string(), expected);
        }
    }

    TEST_CASE("scheduler uses configured time unit for normalized time")
    {
        ::scheduler_fixture fixture{-6, -12};
        auto scheduler{fixture.make_scheduler()};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(1'000_ns);
                CHECK_EQ(scheduler.time_in_time_precision(), 1'000'000u);
                CHECK_EQ(scheduler.time_in_time_unit(), ::doctest::Approx{1.0});
                CHECK_EQ(scheduler.time_in_string(), "1us"sv);
            },
        };

        scheduler.add_task(task());
        scheduler.loop_until_finish();
    }

    TEST_CASE("femtosecond waits accept aligned values")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(2_ps);
                CHECK_EQ(scheduler.time_in_time_precision(), 2u);
            },
        };

        scheduler.add_task(task());
        scheduler.loop_until_finish();
    }

    TEST_CASE("wait queue resumes tasks by target time and groups equal deadlines")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::std::vector<::std::uint64_t> observed_times;
        ::std::vector<int> completed_tasks;

        const auto task_a{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(3_ps);
                observed_times.push_back(scheduler.time_in_time_precision());
                completed_tasks.push_back(1);
            },
        };
        const auto task_b{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(1_ps);
                observed_times.push_back(scheduler.time_in_time_precision());
                completed_tasks.push_back(2);
            },
        };
        const auto task_c{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(3_ps);
                observed_times.push_back(scheduler.time_in_time_precision());
                completed_tasks.push_back(3);
            },
        };

        scheduler.add_task(task_a());
        scheduler.add_task(task_b());
        scheduler.add_task(task_c());

        scheduler.loop_once();
        CHECK_EQ(observed_times, ::std::vector<::std::uint64_t>{1u});
        CHECK_EQ(completed_tasks, ::std::vector<int>{2});
        scheduler.loop_once();
        CHECK_EQ(observed_times, (::std::vector<::std::uint64_t>{1u, 3u, 3u}));
        CHECK_EQ(completed_tasks.size(), 3u);
        CHECK(::std::ranges::contains(completed_tasks, 1));
        CHECK(::std::ranges::contains(completed_tasks, 3));
    }

    TEST_CASE("event waits wake when callback becomes ready")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::signal_state signal{};
        bool observed_ready{};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_event([&] {
                    observed_ready = signal.value != 0;
                    return signal.value != 0;
                });
                CHECK(observed_ready);
                CHECK(signal.value != 0);
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        signal.value = 1;
        scheduler.loop_once();
    }

    TEST_CASE("event queue wakes multiple ready tasks in one evaluation")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool event_ready{};
        ::std::vector<int> resumed_tasks;

        const auto&& make_task{
            [&](int task_id) -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_event([&event_ready] { return event_ready; });
                resumed_tasks.push_back(task_id);
            },
        };

        scheduler.add_task(make_task(1));
        scheduler.add_task(make_task(2));

        scheduler.loop_once();
        CHECK(resumed_tasks.empty());
        event_ready = true;
        scheduler.loop_once();

        CHECK_EQ(resumed_tasks.size(), 2u);
        CHECK(::std::ranges::contains(resumed_tasks, 1));
        CHECK(::std::ranges::contains(resumed_tasks, 2));
        CHECK(scheduler.empty());
    }

    TEST_CASE("event waits that are immediately ready do not enter the scheduler queue")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool resumed{};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_event([] { return true; });
                resumed = true;
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        CHECK(resumed);
        CHECK(scheduler.empty());
    }

    TEST_CASE("stage waits observe scheduler phases")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool seen_before_eval{};
        bool seen_after_eval{};

        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_eval_stage(scheduler, before_dut_eval);
                seen_before_eval = true;
                co_await ::verilator_utils::wait_eval_stage(scheduler, after_dut_eval);
                seen_after_eval = true;
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        CHECK(seen_before_eval);
        CHECK(seen_after_eval);
    }

    TEST_CASE("unwaitable eval stages are rejected as wait targets")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;

        constexpr ::std::array unwaitable_stages{not_begin, after_initial_eval, eval_ready_task, on_dut_eval, eval_end};
        for(const auto stage: unwaitable_stages)
        {
            CHECK_THROWS_WITH_AS((void)::verilator_utils::wait_eval_stage(scheduler, stage),
                                 ::doctest::Contains{"不可等待"},
                                 ::verilator_utils::assertion_error);
        }

        // 仿真循环中只有before_dut_eval和after_dut_eval可作为等待目标
        CHECK_NOTHROW((void)::verilator_utils::wait_eval_stage(scheduler, before_dut_eval));
        CHECK_NOTHROW((void)::verilator_utils::wait_eval_stage(scheduler, after_dut_eval));
    }

    TEST_CASE("waiting for an earlier stage defers to the next evaluation")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        ::std::size_t after_dut_eval_count{};
        ::std::size_t before_dut_eval_count{};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_eval_stage(scheduler, after_dut_eval);
                ++after_dut_eval_count;
                // before_dut_eval在本轮已经过去，不能立即恢复
                co_await ::verilator_utils::wait_eval_stage(scheduler, before_dut_eval);
                ++before_dut_eval_count;
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        CHECK_EQ(after_dut_eval_count, 1u);
        CHECK_EQ(before_dut_eval_count, 0u);
        scheduler.loop_once();
        CHECK_EQ(after_dut_eval_count, 1u);
        CHECK_EQ(before_dut_eval_count, 1u);
        CHECK(scheduler.empty());
    }

    TEST_CASE("time waits resume at before_dut_eval after advancing the time step")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        bool resumed{};
        auto observed_stage{not_begin};

        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_time(1_ps);
                resumed = true;
                observed_stage = scheduler.eval_stage();
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        CHECK(resumed);
        CHECK_EQ(observed_stage, before_dut_eval);
        CHECK_EQ(scheduler.time_in_time_precision(), 1u);
    }

    TEST_CASE("eval stages resume in order within one evaluation")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        ::std::vector<::std::string_view> order{};

        const auto&& before_task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_eval_stage(scheduler, before_dut_eval);
                order.emplace_back("before_dut_eval"sv);
            },
        };
        const auto&& after_task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_eval_stage(scheduler, after_dut_eval);
                order.emplace_back("after_dut_eval"sv);
            },
        };

        scheduler.add_task(after_task());
        scheduler.add_task(before_task());
        scheduler.loop_once();

        REQUIRE_EQ(order.size(), 2u);
        CHECK_EQ(order[0], "before_dut_eval"sv);
        CHECK_EQ(order[1], "after_dut_eval"sv);
    }

    TEST_CASE("eval stage formatter names every stage")
    {
        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        constexpr ::std::array
            stages{not_begin, after_initial_eval, eval_ready_task, before_dut_eval, on_dut_eval, after_dut_eval, eval_end};
        constexpr ::std::array names{"not_begin"sv,
                                     "after_initial_eval"sv,
                                     "eval_ready_task"sv,
                                     "before_dut_eval"sv,
                                     "on_dut_eval"sv,
                                     "after_dut_eval"sv,
                                     "eval_end"sv};
        static_assert(stages.size() == names.size());

        for(auto i{0zu}; i != stages.size(); ++i) { CHECK_EQ(::std::format("{}"sv, stages[i]), names[i]); }

        auto stage{not_begin};
        CHECK_THROWS_AS((void)::std::vformat("{:x}"sv, ::std::make_format_args(stage)), ::std::format_error);
    }

    TEST_CASE("on_dut_eval is observable from dut eval without scheduling")
    {
        ::scheduler_fixture fixture{};
        bool seen_on_dut_eval{};

        struct observing_dut final : ::fake_dut
        {
            explicit observing_dut(::VerilatedContext& context,
                                   ::verilator_utils::eval_scheduler* scheduler,
                                   bool* seen_on_dut_eval) :
                ::fake_dut{context}, scheduler{scheduler}, seen_on_dut_eval{seen_on_dut_eval}
            {
            }

            void eval() const
            {
                CHECK_EQ(scheduler->eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::on_dut_eval);
                *seen_on_dut_eval = true;
            }

            [[nodiscard]] const char* hierName() const final { return "observing_dut"; }

            [[nodiscard]] const char* modelName() const final { return "observing_dut"; }

            [[nodiscard]] unsigned threads() const final { return 1u; }

            ::verilator_utils::eval_scheduler* scheduler;
            bool* seen_on_dut_eval;
        } dut{fixture.context, nullptr, &seen_on_dut_eval};

        auto scheduler{::verilator_utils::eval_scheduler{dut}};
        dut.scheduler = &scheduler;

        scheduler.loop_once();
        CHECK(seen_on_dut_eval);
        CHECK_EQ(scheduler.eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::eval_end);
    }

    TEST_CASE("stage waits do not interfere with on_dut_eval observation")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool seen_before_eval{};
        bool seen_after_eval{};

        using enum ::verilator_utils::eval_scheduler::eval_stage_enum;
        const auto&& task{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_eval_stage(scheduler, before_dut_eval);
                seen_before_eval = true;
                co_await ::verilator_utils::wait_eval_stage(scheduler, after_dut_eval);
                seen_after_eval = true;
            },
        };

        scheduler.add_task(task());
        scheduler.loop_once();
        CHECK(seen_before_eval);
        CHECK(seen_after_eval);
    }

    TEST_CASE("scheduler exposes stage transitions and empty state")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        CHECK(scheduler.empty());
        CHECK_EQ(scheduler.eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::not_begin);
        scheduler.loop_once();
        CHECK(scheduler.empty());
        CHECK_EQ(scheduler.eval_stage(), ::verilator_utils::eval_scheduler::eval_stage_enum::eval_end);
        CHECK_FALSE(scheduler.is_finish());
        scheduler.finish();
        CHECK(scheduler.is_finish());
        CHECK_THROWS_AS(scheduler.throw_if_finish(), ::verilator_utils::eval_finish_exception);
    }

    TEST_CASE("root coroutine resumes after a synchronous child completes")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool resumed{};
        auto child{[](this auto) -> ::verilator_utils::task<void> { co_return; }()};
        const auto&& root{
            [&] -> ::verilator_utils::task<void> {
                co_await child;
                resumed = true;
            },
        };

        scheduler.add_task(root());
        scheduler.loop_once();
        CHECK(resumed);
        CHECK(child.done());
        CHECK(scheduler.empty());
    }

    TEST_CASE("finish cooperatively cancels waiting tasks")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool resumed{};

        const auto task{
            [&] -> ::verilator_utils::task<void> {
                try
                {
                    co_await ::verilator_utils::wait_time(10_ps);
                }
                catch(const ::verilator_utils::eval_finish_exception&)
                {
                    resumed = true;
                    throw;
                }
            },
        };

        scheduler.add_task(task());
        scheduler.finish();
        scheduler.loop_once();
        // initial_suspend阶段就被取消
        CHECK_FALSE(resumed);
    }

    TEST_CASE("cleanup unfinished task when scheduler destroyed")
    {
        ::std::size_t destroyed{};
        const auto just_wait{
            [&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await ::verilator_utils::wait_time(1_ns);
            },
        };
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            scheduler.add_task(just_wait());
            // 只执行就绪队列：根任务挂起在等待队列上，尚未完成
            scheduler.initial_eval();
        }
        // 调度器析构时应通过协作式取消回收未完成的根协程帧
        CHECK_EQ(destroyed, 1zu);
    }

    TEST_CASE("suspending on an event records suspended status and source location")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::signal_state signal{};
        ::std::uint32_t recorded_line{};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                [[maybe_unused]] const auto handle{
                    co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                recorded_line = ::std::source_location::current().line();
                co_await ::verilator_utils::wait_event([&] { return signal.value != 0; });
            },
        };
        auto child{child_lambda()};
        const auto parent{[&] -> ::verilator_utils::task<void> { co_await child; }};
        scheduler.add_task(parent());
        const auto& promise{child.promise()};

        CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::initial_suspend);
        CHECK(is_default_suspend_location(promise.suspend_location));

        scheduler.loop_once();
        CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::suspended);
        REQUIRE_NE(promise.suspend_location.line(), 0u);
        CHECK_EQ(promise.suspend_location.line(), recorded_line + 1);
        REQUIRE_NE(promise.suspend_location.file_name(), nullptr);
        CHECK(::std::string_view{promise.suspend_location.file_name()}.ends_with("scheduler.cpp"sv));

        signal.value = 1;
        scheduler.loop_once();
        CHECK(child.done());
        CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::finished);
        CHECK(is_default_suspend_location(promise.suspend_location));
    }

    TEST_CASE("resuming a wait clears the suspend location and restores running status")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::std::optional<::std::source_location> observed_location;
        ::verilator_utils::task<void>::status_enum observed_status{};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                const auto handle{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                co_await ::verilator_utils::wait_time(1_ps);
                observed_status = handle.promise().status;
                observed_location = handle.promise().suspend_location;
            },
        };
        auto child{child_lambda()};
        const auto parent{[&] -> ::verilator_utils::task<void> { co_await child; }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        REQUIRE(observed_location.has_value());
        CHECK_EQ(observed_status, ::verilator_utils::task<void>::status_enum::running);
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
        CHECK(is_default_suspend_location(*observed_location));
        CHECK(child.done());
    }

    TEST_CASE("non-suspending awaiters keep status running and suspend location empty")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                const auto handle{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                const auto& promise{handle.promise()};
                CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::running);
                CHECK(is_default_suspend_location(promise.suspend_location));

                co_await ::std::suspend_never{};
                CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::running);
                CHECK(is_default_suspend_location(promise.suspend_location));

                co_await ::verilator_utils::wait_event([] { return true; });
                CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::running);
                CHECK(is_default_suspend_location(promise.suspend_location));
            },
        };
        auto child{child_lambda()};
        const auto parent{[&] -> ::verilator_utils::task<void> { co_await child; }};
        scheduler.add_task(parent());

        scheduler.loop_until_finish();
        CHECK(child.done());
    }

    TEST_CASE("awaiting a child task records the parent suspend point")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::signal_state signal{};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                [[maybe_unused]] const auto handle{
                    co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                co_await ::verilator_utils::wait_event([&] { return signal.value != 0; });
            },
        };
        auto child{child_lambda()};
        ::std::uint32_t recorded_line{};
        const auto parent{
            [&] -> ::verilator_utils::task<void> {
                recorded_line = ::std::source_location::current().line();
                co_await child;
            },
        };
        auto parent_task{parent()};
        const auto& promise{parent_task.promise()};
        scheduler.add_task(::std::move(parent_task));

        scheduler.loop_once();
        CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::suspended);
        REQUIRE_NE(promise.suspend_location.line(), 0u);
        CHECK_EQ(promise.suspend_location.line(), recorded_line + 1);

        signal.value = 1;
        scheduler.loop_once();
        CHECK(child.done());
    }

    TEST_CASE("bool-suspending awaiters inject the location only when they suspend")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::std::optional<::verilator_utils::task<void>::status_enum> status_after_false_resume;
        ::std::optional<::std::source_location> location_after_false_resume;
        bool resumed_after_true{};
        ::std::uint32_t recorded_line{};

        const auto task_lambda{
            [&] -> ::verilator_utils::task<void> {
                const auto handle{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                auto& promise{handle.promise()};
                co_await bool_suspend_awaiter{false};
                status_after_false_resume = promise.status;
                location_after_false_resume = promise.suspend_location;
                recorded_line = ::std::source_location::current().line();
                co_await bool_suspend_awaiter{true};
                resumed_after_true = true;
            },
        };
        auto task{task_lambda()};
        auto& promise{task.promise()};

        // 任务必须绑定到调度器：手动驱动任务前先完成绑定（与add_task的绑定方式一致）
        promise.scheduler = ::std::addressof(scheduler);
        task.resume();
        CHECK_FALSE(resumed_after_true);
        REQUIRE(status_after_false_resume.has_value());
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
        CHECK_EQ(*status_after_false_resume, ::verilator_utils::task<void>::status_enum::running);
        REQUIRE(location_after_false_resume.has_value());
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
        CHECK(is_default_suspend_location(*location_after_false_resume));
        CHECK_EQ(promise.status, ::verilator_utils::task<void>::status_enum::suspended);
        REQUIRE_NE(promise.suspend_location.line(), 0u);
        CHECK_EQ(promise.suspend_location.line(), recorded_line + 1);
    }

    // --- 事件挂起跟踪与协程帧回收 (suspend_queue) ---

    TEST_CASE("scheduler reclaims a root coroutine suspended on a never-fired event")
    {
        ::std::size_t destroyed{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::event event{};
            const auto waiter_lambda{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await event;
            }};
            scheduler.add_task(waiter_lambda());
            // 事件永远不会被通知，协程挂起在调度器外：队列已空但仍有挂起条目，死锁诊断抛出异常
            CHECK_THROWS_AS(scheduler.loop_until_finish(), ::std::runtime_error);
            CHECK(scheduler.empty());
            scheduler.finish();
        }
        // 调度器析构时应通过挂起队列回收该协程帧，否则帧随事件一起泄漏
        CHECK_EQ(destroyed, 1zu);
    }

    TEST_CASE("event dump returns the currently suspended pairs")
    {
        static_assert(::std::same_as<decltype(::std::declval<::verilator_utils::event&>().dump()),
                                     ::verilator_utils::with_suspend_queue::dump_t>);
        const auto event_site{::std::source_location::current()};
        ::verilator_utils::event event{};
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        const auto make_waiter{[&] -> ::verilator_utils::task<void> { co_await event; }};
        auto first{make_waiter()};
        auto second{make_waiter()};
        const ::verilator_utils::detail::coroutine_pair first_pair{first.handle()};
        const ::verilator_utils::detail::coroutine_pair second_pair{second.handle()};

        scheduler.add_task(::std::move(first));
        scheduler.add_task(::std::move(second));
        scheduler.initial_eval();
        CHECK_EQ(scheduler.suspend_entry_count(), 1u);
        CHECK_FALSE(event.dump_empty());

        const auto all_pairs{event.dump()};
        CHECK_EQ(all_pairs.type, "verilator_utils::event@verilator_utils"sv);
        CHECK_EQ(event.dump_type(), all_pairs.type);
        CHECK(::std::string_view{all_pairs.location.file_name()}.ends_with("test/scheduler.cpp"sv));
        CHECK_EQ(all_pairs.location.line(), event_site.line() + 1u);
        CHECK_FALSE(::std::string_view{all_pairs.location.function_name()}.empty());
        REQUIRE_EQ(all_pairs.entries.size(), 2u);
        CHECK(all_pairs.entries[0] == first_pair);
        CHECK(all_pairs.entries[1] == second_pair);
        CHECK_EQ(event.dump_entries().size(), all_pairs.entries.size());

        // 已被通知但尚未从挂起队列中回收的协程不再计入dump结果
        event.notify_one();
        CHECK_EQ(scheduler.suspend_entry_count(), 1u);
        CHECK_FALSE(event.dump_empty());
        const auto remaining_pairs{event.dump()};
        REQUIRE_EQ(remaining_pairs.entries.size(), 1u);
        CHECK(remaining_pairs.entries.front() == second_pair);

        event.notify_all();
        CHECK(event.dump_empty());
        CHECK_EQ(scheduler.suspend_entry_count(), 0u);
        scheduler.loop_until_finish();
    }

    TEST_CASE("empty suspend entries are not counted as deadlock")
    {
        opaque_suspend_queue empty{};
        empty.queue_empty = true;
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            scheduler.register_suspend_entry(empty);
            CHECK_EQ(scheduler.suspend_entry_count(), 0u);
            CHECK_NOTHROW(scheduler.loop_until_finish());
        }
        CHECK(empty.released);
    }

    TEST_CASE("deadlock report ignores empty suspend entries")
    {
        opaque_suspend_queue empty{};
        empty.queue_empty = true;
        opaque_suspend_queue nonempty{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            scheduler.register_suspend_entry(empty);
            scheduler.register_suspend_entry(nonempty);
            CHECK_EQ(scheduler.suspend_entry_count(), 1u);

            const auto empty_address{
                ::std::format("{}"sv,
                              static_cast<const void*>(static_cast<const ::verilator_utils::with_suspend_queue*>(&empty)))};
            const auto nonempty_address{
                ::std::format("{}"sv,
                              static_cast<const void*>(static_cast<const ::verilator_utils::with_suspend_queue*>(&nonempty)))};
            try
            {
                scheduler.loop_until_finish();
                CHECK(false);
            }
            catch(const ::std::runtime_error& error)
            {
                const ::std::string report{error.what()};
                CHECK_MESSAGE(report.contains("仍有1个挂起条目"sv), report);
                CHECK_MESSAGE(report.contains(nonempty_address), report);
                CHECK_EQ(report.find(empty_address), ::std::string::npos);
            }
        }
        CHECK(empty.released);
        CHECK(nonempty.released);
    }

#ifndef __cpp_rtti
    TEST_CASE("event provides a fixed dump type without RTTI")
    {
        ::verilator_utils::event event{};
        CHECK_EQ(event.dump_type(), "verilator_utils::event@verilator_utils"sv);
    }

    TEST_CASE("suspend queue dump type is empty without RTTI")
    {
        opaque_suspend_queue opaque{};
        CHECK(opaque.dump_type().empty());
    }
#endif

    TEST_CASE("loop_until_finish reports deadlocked event waiters with coroutine stack traces")
    {
        ::verilator_utils::event event{};
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};

        const auto waiter{[&] -> ::verilator_utils::task<void> { co_await event; }};
        scheduler.add_task(waiter());
        scheduler.initial_eval();
        REQUIRE_EQ(scheduler.suspend_entry_count(), 1u);

        const auto expected_address{
            ::std::format("{}"sv, static_cast<const void*>(static_cast<const ::verilator_utils::with_suspend_queue*>(&event)))};
        const auto expected_scheduler_address{::std::format("{}"sv, static_cast<const void*>(&scheduler))};
        try
        {
            scheduler.loop_until_finish();
            CHECK(false);
        }
        catch(const ::std::runtime_error& error)
        {
            const ::std::string report{error.what()};
            CHECK_MESSAGE(report.contains("检测到死锁"sv), report);
            CHECK_MESSAGE(report.contains(expected_scheduler_address), report);
            CHECK_MESSAGE(report.contains(expected_address), report);
            CHECK_MESSAGE(report.contains(::std::format("verilator_utils::event@verilator_utils {}"sv, expected_address)),
                          report);
            CHECK_MESSAGE(report.contains("挂起条目"sv), report);
            CHECK_MESSAGE(report.contains("At "sv), report);
            CHECK_MESSAGE(report.contains("test/scheduler.cpp"sv), report);
            CHECK_MESSAGE(report.contains("协程1"sv), report);
            CHECK_MESSAGE(report.contains("Coroutine stack trace"sv), report);
            CHECK_MESSAGE(report.contains("Stack trace"sv), report);
        }
    }

    TEST_CASE("deadlock report colorizes the suspend queue construction location")
    {
        const auto backup{::verilator_utils::assertion_config()};
        ::verilator_utils::set_assertion_config({.force_colors = true, .no_colors = false});
        {
            ::verilator_utils::event event{};
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};

            const auto waiter{[&] -> ::verilator_utils::task<void> { co_await event; }};
            scheduler.add_task(waiter());
            scheduler.initial_eval();
            REQUIRE_EQ(scheduler.suspend_entry_count(), 1u);

            try
            {
                scheduler.loop_until_finish();
                CHECK(false);
            }
            catch(const ::std::runtime_error& error)
            {
                const ::std::string report{error.what()};
                const auto location_position{report.find("At "sv)};
                CHECK_NE(location_position, ::std::string::npos);
                if(location_position != ::std::string::npos)
                {
                    const auto location_end{report.find('\n', location_position)};
                    CHECK_NE(location_end, ::std::string::npos);
                    if(location_end != ::std::string::npos)
                    {
                        const auto location_line{report.substr(location_position, location_end - location_position)};
                        // 文件名为绿色，函数名为黄色，与assertion_error的着色一致
                        CHECK_MESSAGE(location_line.contains("\033[32m"sv), location_line);
                        CHECK_MESSAGE(location_line.contains("\033[33m"sv), location_line);
                    }
                }
            }
            scheduler.finish();
        }
        ::verilator_utils::set_assertion_config(backup);
    }

    TEST_CASE("loop_until_finish reports suspended entries without dump support")
    {
        const auto opaque_site{::std::source_location::current()};
        opaque_suspend_queue opaque{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            const auto dump{opaque.dump()};
            CHECK(dump.type.contains("opaque_suspend_queue"sv));
            CHECK(opaque.dump_type().contains("opaque_suspend_queue"sv));
            CHECK_EQ(dump.location.line(), opaque_site.line() + 1u);
            CHECK(dump.entries.empty());
            CHECK(opaque.dump_entries().empty());
            scheduler.register_suspend_entry(opaque);
            CHECK_EQ(scheduler.suspend_entry_count(), 1u);

            const auto expected_address{
                ::std::format("{}"sv,
                              static_cast<const void*>(static_cast<const ::verilator_utils::with_suspend_queue*>(&opaque)))};
            try
            {
                scheduler.loop_until_finish();
                CHECK(false);
            }
            catch(const ::std::runtime_error& error)
            {
                const ::std::string report{error.what()};
                CHECK_MESSAGE(report.contains("检测到死锁"sv), report);
                CHECK_MESSAGE(report.contains(expected_address), report);
                CHECK_MESSAGE(report.contains("opaque_suspend_queue"sv), report);
                CHECK_MESSAGE(report.contains("At "sv), report);
                CHECK_MESSAGE(report.contains("dump功能不可用"sv), report);
            }
        }
        // 调度器析构时通过纯虚函数release回收挂起条目
        CHECK(opaque.released);
    }

    TEST_CASE("scheduler reclaims an event-suspended chain without double-destroying external subtasks")
    {
        ::std::size_t destroyed{};
        // 外部持有的子协程由task对象管理生命周期，而调度器在析构时才会通过协作式取消
        // 释放挂在event上的挂起协程，因此该所有者必须先于子协程、后于调度器析构
        ::std::unique_ptr<::verilator_utils::task<void>> child{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            // 协程设施的生命周期必须短于调度器
            ::verilator_utils::event event{};
            const auto child_lambda{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await event;
            }};
            child = ::std::make_unique<::verilator_utils::task<void>>(child_lambda());
            const auto parent{[&](this auto) -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await *child;
            }};
            scheduler.add_task(parent());
            scheduler.initial_eval();

            // 子协程已被父协程等待并挂起在event上，尚未完成
            CHECK_FALSE(child->done());
            CHECK_EQ(destroyed, 0zu);
            scheduler.finish();
        }
        // 调度器析构时取消整条链：根协程被调度器销毁，外部子协程退出但帧仍由所有者持有
        CHECK(child->done());
        // 外部持有的子协程由task对象负责销毁：调度器不得接管，也不得重复销毁
        child->destroy();
        CHECK_EQ(destroyed, 2zu);
    }

    TEST_CASE("scheduler reclaims coroutines blocked in mailbox events")
    {
        ::std::size_t destroyed{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::mailbox<int> mailbox{};
            const auto waiter_lambda{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                [[maybe_unused]] const auto value{co_await mailbox.get()};
            }};
            scheduler.add_task(waiter_lambda());
            scheduler.initial_eval();
            scheduler.finish();
        }
        CHECK_EQ(destroyed, 1zu);
    }

    TEST_CASE("notify_all removes every waiter from suspend tracking")
    {
        ::std::size_t destroyed{};
        ::std::size_t wake_count{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::event event{};

            const auto make_waiter{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await event;
                ++wake_count;
            }};
            scheduler.add_task(make_waiter());
            scheduler.add_task(make_waiter());
            scheduler.loop_once();
            CHECK_EQ(wake_count, 0u);

            event.notify_all();
            scheduler.loop_once();
            CHECK_EQ(wake_count, 2zu);
            scheduler.finish();
        }
        // 通知时挂起条目被清除，协程帧在完成时回收，析构调度器时不会二次销毁
        CHECK_EQ(destroyed, 2zu);
    }

    TEST_CASE("notify_one removes only the notified waiter from suspend tracking")
    {
        ::std::size_t destroyed{};
        ::std::vector<int> wake_order;
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::event event{};

            const auto make_waiter{[&](this auto, int id) -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await event;
                wake_order.push_back(id);
            }};
            scheduler.add_task(make_waiter(1));
            scheduler.add_task(make_waiter(2));
            scheduler.loop_once();
            CHECK(wake_order.empty());

            event.notify_one();
            scheduler.loop_once();
            CHECK_EQ(wake_order, ::std::vector<int>{1});
            scheduler.finish();
        }
        // 第二个等待者仍由挂起队列跟踪，留待析构调度器时回收（恰好一次）
        CHECK_EQ(destroyed, 2zu);
    }

    TEST_CASE("repeated event suspension and notification keeps suspend tracking balanced")
    {
        ::std::size_t destroyed{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::event event{};
            ::std::size_t wake_count{};

            const auto waiter{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                for(auto i{0zu}; i != 3; ++i)
                {
                    co_await event;
                    ++wake_count;
                }
            }};
            scheduler.add_task(waiter());
            scheduler.loop_once();
            CHECK_EQ(wake_count, 0u);

            for(::std::size_t i{1}; i != 4; ++i)
            {
                event.notify_all();
                scheduler.loop_once();
                CHECK_EQ(wake_count, i);
            }
            scheduler.finish();
        }
        // 3次挂起对应3次通知，挂起条目均被清除，析构调度器时不会二次销毁
        CHECK_EQ(destroyed, 1zu);
    }

    TEST_CASE("suspend tracking entry kept after partial removal is reclaimed at destruction")
    {
        ::std::size_t destroyed{};
        {
            ::scheduler_fixture fixture{};
            auto scheduler{fixture.make_scheduler()};
            ::verilator_utils::event event{};
            const auto waiter_lambda{[&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await event;
            }};
            scheduler.add_task(waiter_lambda());
            scheduler.initial_eval();
            scheduler.finish();
        }
        // 条目保留 → 析构调度器时帧被回收恰好一次
        CHECK_EQ(destroyed, 1zu);
    }

    TEST_CASE("suspending on an event requires a scheduler-bound task")
    {
        ::verilator_utils::event event{};
        const auto waiter_lambda{[&] -> ::verilator_utils::task<void> { co_await event; }};
        const auto task{waiter_lambda()};
        const auto handle{task.handle()};

        // 任务未绑定调度器时挂起失败：可等待体在挂起前检查调度器并抛出断言异常
        auto awaiter{task.promise().await_transform(event)};
        CHECK_THROWS_AS(awaiter.await_suspend(handle), ::verilator_utils::assertion_error);
    }

    TEST_CASE("event, mailbox and semaphore are immobile synchronization primitives")
    {
        static_assert(!::std::is_copy_constructible_v<::verilator_utils::event>);
        static_assert(!::std::is_copy_assignable_v<::verilator_utils::event>);
        static_assert(!::std::is_move_constructible_v<::verilator_utils::event>);
        static_assert(!::std::is_move_assignable_v<::verilator_utils::event>);
        static_assert(!::std::is_copy_constructible_v<::verilator_utils::semaphore>);
        static_assert(!::std::is_copy_assignable_v<::verilator_utils::semaphore>);
        static_assert(!::std::is_move_constructible_v<::verilator_utils::semaphore>);
        static_assert(!::std::is_move_assignable_v<::verilator_utils::semaphore>);
        static_assert(!::std::is_copy_constructible_v<::verilator_utils::mailbox<int>>);
        static_assert(!::std::is_copy_assignable_v<::verilator_utils::mailbox<int>>);
        static_assert(!::std::is_move_constructible_v<::verilator_utils::mailbox<int>>);
        static_assert(!::std::is_move_assignable_v<::verilator_utils::mailbox<int>>);
        // 事件不可复制/移动，保证挂起时持有的等待队列引用不会悬垂
    }

    // --- 任务取消 (cancel) ---

    TEST_CASE("cancellation request is accepted before the task starts running")
    {
        const auto never_started{[] -> ::verilator_utils::task<void> { co_return; }()};

        // 尚未执行的任务处于initial_suspend，属于可取消状态
        CHECK(never_started.cancel_possible());
        CHECK_FALSE(never_started.cancel_requested());

        never_started.cancel();
        CHECK(never_started.cancel_requested());
        CHECK_EQ(never_started.promise().status, ::verilator_utils::task<void>::status_enum::cancel_requested);
        // 已收到取消请求的任务不在可取消状态，重复请求触发断言
        CHECK_FALSE(never_started.cancel_possible());
        CHECK_THROWS_WITH_AS(never_started.cancel(), ::doctest::Contains{"不可取消"}, ::verilator_utils::assertion_error);
    }

    TEST_CASE("cancellation request is rejected while the task runs or after it finished")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool running_rejected{};

        const auto running_lambda{
            [&] -> ::verilator_utils::task<void> {
                const auto handle{co_await ::verilator_utils::handle<::verilator_utils::task<void>::promise_type>()};
                CHECK_EQ(handle.promise().status, ::verilator_utils::task<void>::status_enum::running);
                CHECK_FALSE(handle.promise().cancel_possible());
                CHECK_THROWS_WITH_AS(handle.promise().cancel(),
                                     ::doctest::Contains{"不可取消"},
                                     ::verilator_utils::assertion_error);
                running_rejected = true;
            },
        };
        scheduler.add_task(running_lambda());
        CHECK_NOTHROW(scheduler.loop_until_finish());
        CHECK(running_rejected);

        // 已执行完的任务同样不可取消
        auto finished_task{[] -> ::verilator_utils::task<void> { co_await ::verilator_utils::wait_time(1_ps); }()};
        const auto finished_parent{[&] -> ::verilator_utils::task<void> { co_await finished_task; }};
        scheduler.add_task(finished_parent());
        scheduler.loop_until_finish();

        REQUIRE(finished_task.done());
        CHECK_FALSE(finished_task.cancel_possible());
        CHECK_FALSE(finished_task.cancel_requested());
        CHECK_THROWS_WITH_AS(finished_task.cancel(), ::doctest::Contains{"不可取消"}, ::verilator_utils::assertion_error);
    }

    TEST_CASE("canceling a suspended subtask reports cancellation to its parent")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::signal_state signal{};
        bool resumed_after_wait{};
        bool parent_caught{};
        bool parent_finished{};

        // 子任务由外部持有，从而可以在其挂起期间发起取消请求
        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_event([&] { return signal.value != 0; });
                resumed_after_wait = true;
            },
        };
        auto child_task{child_lambda()};
        const auto parent_lambda{
            [&] -> ::verilator_utils::task<void> {
                try
                {
                    co_await child_task;
                }
                catch(const ::verilator_utils::subtask_cancel_exception&)
                {
                    parent_caught = true;
                }
                parent_finished = true;
            },
        };

        scheduler.add_task(parent_lambda());
        scheduler.loop_once();
        // 父任务等待子任务，子任务挂起在事件上：此时子任务处于可取消状态
        REQUIRE_FALSE(child_task.done());
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::suspended);
        CHECK(child_task.cancel_possible());

        child_task.cancel();
        CHECK(child_task.cancel_requested());
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::cancel_requested);
        CHECK_FALSE(child_task.cancel_possible());

        signal.value = 1;
        scheduler.loop_until_finish();

        // 取消请求在恢复点生效：子任务不再继续执行，父任务收到子任务取消异常而不是子任务的结果
        CHECK_FALSE(resumed_after_wait);
        CHECK(parent_caught);
        CHECK(parent_finished);
        REQUIRE(child_task.done());
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::canceled);
        CHECK(child_task.promise().is_coroutine_exited());
        CHECK_FALSE(child_task.promise().is_coroutine_finished());
        CHECK_FALSE(child_task.promise().cancel_requested());
        // 取消不是异常退出：协程中没有未处理的异常，重新抛出时也不产生异常
        CHECK_FALSE(child_task.promise().with_unhandled_exception());
        CHECK_NOTHROW(child_task.rethrow_exception());
        // 被取消的子任务没有结果可消费，父任务只能通过subtask_cancel_exception感知取消
        CHECK_THROWS_WITH_AS(static_cast<void>(child_task.promise().result()),
                             ::doctest::Contains{"不能获取结果"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("canceling a subtask before it starts skips its coroutine body")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool body_ran{};
        bool parent_caught{};
        bool parent_finished{};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                body_ran = true;
                co_return;
            },
        };
        auto child_task{child_lambda()};
        CHECK(child_task.cancel_possible());
        child_task.cancel();

        const auto parent_lambda{
            [&] -> ::verilator_utils::task<void> {
                try
                {
                    co_await child_task;
                }
                catch(const ::verilator_utils::subtask_cancel_exception&)
                {
                    parent_caught = true;
                }
                parent_finished = true;
            },
        };
        scheduler.add_task(parent_lambda());
        CHECK_NOTHROW(scheduler.loop_until_finish());

        // 从未开始执行的协程体一次都不会运行
        CHECK_FALSE(body_ran);
        CHECK(parent_caught);
        CHECK(parent_finished);
        REQUIRE(child_task.done());
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::canceled);
    }

    TEST_CASE("canceling a root task waiting on time reclaims its frame")
    {
        ::std::size_t destroyed{};
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool resumed_after_wait{};

        const auto waiter_lambda{
            [&] -> ::verilator_utils::task<void> {
                const ::frame_destruction_counter counter{&destroyed};
                co_await ::verilator_utils::wait_time(1_ns);
                resumed_after_wait = true;
            },
        };
        auto root{waiter_lambda()};
        const auto handle{root.handle()};
        scheduler.add_task(::std::move(root));
        // 只执行就绪队列，让根任务挂起在等待队列上而不推进仿真时间
        scheduler.initial_eval();
        REQUIRE_FALSE(handle.done());
        CHECK_EQ(handle.promise().status, ::verilator_utils::task<void>::status_enum::suspended);
        CHECK(handle.promise().cancel_possible());

        handle.promise().cancel();
        CHECK(handle.promise().cancel_requested());

        CHECK_NOTHROW(scheduler.loop_until_finish());
        CHECK_FALSE(resumed_after_wait);
        // 等待时间到达后任务被恢复，取消请求在恢复点生效；根任务由调度器回收协程帧
        CHECK_EQ(destroyed, 1zu);
        // 取消是正常退出，不标记仿真错误
        CHECK_FALSE(scheduler.is_error());
    }

    TEST_CASE("uncaught subtask cancellation propagates out of the scheduler")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        ::signal_state signal{};
        bool resumed_after_wait{};

        const auto child_lambda{
            [&] -> ::verilator_utils::task<void> {
                co_await ::verilator_utils::wait_event([&] { return signal.value != 0; });
                resumed_after_wait = true;
            },
        };
        auto child_task{child_lambda()};
        // 父任务不捕获子任务取消异常，异常应沿调用链向上传播
        const auto parent_lambda{[&] -> ::verilator_utils::task<void> { co_await child_task; }};

        scheduler.add_task(parent_lambda());
        scheduler.loop_once();
        REQUIRE(child_task.cancel_possible());

        child_task.cancel();
        signal.value = 1;
        CHECK_THROWS_WITH_AS(scheduler.loop_until_finish(),
                             ::doctest::Contains{"子任务取消"},
                             ::verilator_utils::coroutine_exception);
        CHECK_FALSE(resumed_after_wait);
        REQUIRE(child_task.done());
        CHECK_EQ(child_task.promise().status, ::verilator_utils::task<void>::status_enum::canceled);
    }

    TEST_CASE("cancellation exceptions are distinct from the simulation finish exception")
    {
        static_assert(::std::derived_from<::verilator_utils::task_cancel_exception, ::std::runtime_error>);
        static_assert(::std::derived_from<::verilator_utils::subtask_cancel_exception, ::std::runtime_error>);
        // 两种取消异常互不派生：父任务捕获的subtask_cancel_exception不会吞掉自身的取消
        static_assert(
            !::std::derived_from<::verilator_utils::subtask_cancel_exception, ::verilator_utils::task_cancel_exception>);
        static_assert(
            !::std::derived_from<::verilator_utils::task_cancel_exception, ::verilator_utils::subtask_cancel_exception>);
        // 取消异常与仿真结束异常互不派生
        static_assert(!::std::derived_from<::verilator_utils::task_cancel_exception, ::verilator_utils::eval_finish_exception>);
        static_assert(
            !::std::derived_from<::verilator_utils::subtask_cancel_exception, ::verilator_utils::eval_finish_exception>);

        CHECK_EQ(::std::string_view{::verilator_utils::task_cancel_exception{}.what()}, "任务取消"sv);
        CHECK_EQ(::std::string_view{::verilator_utils::subtask_cancel_exception{}.what()}, "子任务取消"sv);
    }

    TEST_CASE("coroutine_pair compares by coroutine identity")
    {
        const auto first_lambda{[] -> ::verilator_utils::task<void> { co_return; }};
        const auto second_lambda{[] -> ::verilator_utils::task<void> { co_return; }};
        const auto first{first_lambda()};
        const auto second{second_lambda()};
        const ::verilator_utils::detail::coroutine_pair first_pair{first.handle()};
        ::verilator_utils::detail::coroutine_pair first_pair_duplicate{first.handle()};
        ::verilator_utils::detail::coroutine_pair second_pair{second.handle()};

        // 同一协程柄构造的状态对相等，不同协程柄不相等
        CHECK(first_pair == first_pair_duplicate);
        CHECK(first_pair != second_pair);
        CHECK_EQ(first_pair <=> first_pair_duplicate, ::std::strong_ordering::equal);
        // 全序关系与协程柄地址序一致
        const auto expected_order{first.handle().address() < second.handle().address()};
        CHECK_EQ(first_pair < second_pair, expected_order);
    }

    TEST_CASE("scheduler reports the cached dut time precision in femtoseconds")
    {
        // 时间单位、时间精度与预期的精度（飞秒）
        constexpr static ::std::array cases{
            ::std::tuple{-9,  -12, 1'000zu                },
            ::std::tuple{-9,  -9,  1'000'000zu            },
            ::std::tuple{-6,  -15, 1zu                    },
            ::std::tuple{-12, -12, 1'000zu                },
            // 1s...1fs的端点组合
            ::std::tuple{0,   -15, 1zu                    },
            ::std::tuple{-15, -15, 1zu                    },
            ::std::tuple{0,   0,   1'000'000'000'000'000zu},
        };

        for(const auto& [time_unit, time_precision, expected]: cases)
        {
            CAPTURE(time_unit);
            CAPTURE(time_precision);
            ::scheduler_fixture fixture{time_unit, time_precision};
            const auto scheduler{fixture.make_scheduler()};
            CHECK_EQ(scheduler.time_precision_fs(), expected);
        }
    }

    TEST_CASE("scheduler rejects a time unit or time precision outside the 1s to 1fs range")
    {
        // 时间单位、时间精度与断言消息中应出现的字段名
        // VerilatedContext把二者按绝对值存放在int8_t中，读取时再取相反数，
        // 因此正常入参只可能落在[-15, 0]内：能构造出来的越界只有比1fs更细的一侧，比1s更粗的一侧只能依赖上界断言兜底
        constexpr static ::std::array cases{
            ::std::tuple{-9,  -16, "时间精度"sv}, // 精度比1fs更细
            ::std::tuple{-16, -12, "时间单位"sv}, // 单位比1fs更细
        };

        for(const auto& [time_unit, time_precision, expected_field]: cases)
        {
            CAPTURE(time_unit);
            CAPTURE(time_precision);
            ::scheduler_fixture fixture{time_unit, time_precision};
            bool thrown{};
            try
            {
                static_cast<void>(fixture.make_scheduler());
            }
            catch(const ::verilator_utils::assertion_error& error)
            {
                thrown = true;
                CHECK(::std::string_view{error.message()}.contains(expected_field));
            }
            CHECK(thrown);
        }
    }

    TEST_CASE("coroutine_exception exposes and rethrows its original exception")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool caught{};
        ::std::string original_message{};

        const auto throwing_root{
            [] -> ::verilator_utils::task<void> {
                throw ::std::runtime_error{::std::string{"原始异常"sv}};
                co_return;
            },
        };

        scheduler.add_task(throwing_root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            caught = true;
            REQUIRE_NE(exception.exception(), nullptr);
            // 原始异常既可以直接重抛，也可以通过异常指针取回
            CHECK_THROWS_AS(exception.rethrow_exception(), ::std::runtime_error);
            try
            {
                ::std::rethrow_exception(exception.exception());
            }
            catch(const ::std::runtime_error& original)
            {
                original_message = original.what();
            }
        }

        CHECK(caught);
        CHECK_EQ(original_message, "原始异常"sv);
    }

    TEST_CASE("coroutine exception keeps its stack trace when it is thrown again")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        bool caught{};

        // 直接抛出coroutine_exception：异常已经携带栈回溯信息，不应被再次包装
        const auto wrapped_root{
            [] -> ::verilator_utils::task<void> {
                throw ::verilator_utils::coroutine_exception{
                    ::std::make_exception_ptr(::std::runtime_error{::std::string{"已包装的异常"sv}})};
                co_return;
            },
        };

        scheduler.add_task(wrapped_root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            caught = true;
            CHECK(::std::string_view{exception.what()}.contains("已包装的异常"sv));
        }

        CHECK(caught);
    }

    TEST_CASE("coroutine stack trace and exception message follow the assertion color configuration")
    {
        ::scheduler_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        const auto color_backup{::verilator_utils::assertion_config()};
        bool caught{};
        ::std::vector<::verilator_utils::coroutine_stacktrace::frame> frames{};
        ::verilator_utils::coroutine_stacktrace trace{};

        const auto throwing_root{
            [] -> ::verilator_utils::task<void> {
                throw ::std::runtime_error{::std::string{"着色测试"sv}};
                co_return;
            },
        };

        scheduler.add_task(throwing_root());
        try
        {
            scheduler.loop_until_finish();
        }
        catch(const ::verilator_utils::coroutine_exception& exception)
        {
            caught = true;
            frames = exception.stacktrace().frames;
            trace = exception.stacktrace();
            REQUIRE_FALSE(frames.empty());

            // 关闭彩色输出：异常消息与栈回溯都不带转义序列
            ::verilator_utils::set_assertion_config({.force_colors = false, .no_colors = true});
            CHECK_EQ(::std::string{exception.what()}, ::std::format("着色测试\n{}"sv, trace));
            CHECK_EQ(
                ::std::string{::doctest::StringMaker<::verilator_utils::coroutine_stacktrace::frame>::convert(frames[0]).c_str()},
                ::std::format("{}"sv, frames[0]));
            CHECK_EQ(::std::string{::doctest::StringMaker<::verilator_utils::coroutine_stacktrace>::convert(trace).c_str()},
                     ::std::format("{}"sv, trace));

            // 强制彩色输出：doctest的字符串化走着色分支
            ::verilator_utils::set_assertion_config({.force_colors = true, .no_colors = false});
            CHECK_EQ(
                ::std::string{::doctest::StringMaker<::verilator_utils::coroutine_stacktrace::frame>::convert(frames[0]).c_str()},
                ::std::format("{:#}"sv, frames[0]));
            CHECK_EQ(::std::string{::doctest::StringMaker<::verilator_utils::coroutine_stacktrace>::convert(trace).c_str()},
                     ::std::format("{:#}"sv, trace));
        }

        CHECK(caught);
        ::verilator_utils::set_assertion_config(color_backup);
    }

    // --- Verilator模型内部错误处理 ---

    TEST_CASE("report error handling reports model errors through doctest and continues simulation" *
              doctest::expected_failures{2})
    {
        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler(::verilator_utils::error_handle_enum::report)};

        CHECK_FALSE(fixture.context.fatalOnError());
        // 未显式设置错误数上限时，report模式推导出的上限应允许模型继续运行
        CHECK_EQ(scheduler.error_limit(), ::verilator_utils::eval_scheduler::max_error_limit);
        CHECK_EQ(fixture.context.errorLimit(), static_cast<int>(::verilator_utils::eval_scheduler::max_error_limit));

        ::clear_captured_doctest_messages();
        fixture.dut.pending_errors = 2;

        CHECK_NOTHROW(scheduler.loop_once());
        CHECK_FALSE(scheduler.is_error());
        CHECK_FALSE(scheduler.is_finish());
        CHECK_EQ(fixture.context.errorCount(), 1);

        CHECK_NOTHROW(scheduler.loop_once());
        CHECK_FALSE(scheduler.is_error());
        CHECK_EQ(fixture.context.errorCount(), 2);

        // 没有新增错误的评估不再重复报告
        CHECK_NOTHROW(scheduler.loop_once());
        CHECK_FALSE(scheduler.is_error());
        CHECK_EQ(fixture.context.errorCount(), 2);

        // 每次评估新增的模型错误都向doctest报告一次失败，且不附加无用的函数栈回溯
        const auto reported_count{
            ::std::ranges::count_if(::captured_doctest_messages(), [](const ::captured_doctest_message_t& message) {
                return message.severity == ::doctest::assertType::is_check &&
                       ::std::string_view{message.text}.contains("0ns时仿真模型内出现1条错误"sv);
            })};
        CHECK_EQ(reported_count, 2);
        const auto* const message{::find_captured_doctest_message("0ns时仿真模型内出现1条错误"sv)};
        REQUIRE_NE(message, nullptr);
        CHECK_FALSE(message->text.contains("Stack trace"sv));
    }

    TEST_CASE("report error handling reports the number of new errors in one evaluation" * doctest::expected_failures{1})
    {
        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler(::verilator_utils::error_handle_enum::report)};
        fixture.dut.pending_errors = 3;
        fixture.dut.errors_per_eval = 3;
        ::clear_captured_doctest_messages();

        CHECK_NOTHROW(scheduler.loop_once());
        CHECK_FALSE(scheduler.is_error());
        CHECK_EQ(fixture.context.errorCount(), 3);

        const auto* const message{::find_captured_doctest_message("0ns时仿真模型内出现3条错误"sv)};
        REQUIRE_NE(message, nullptr);
        CHECK_EQ(message->severity, ::doctest::assertType::is_check);
        // 同一次评估中的多条错误合并为一条报告
        const auto reported_count{
            ::std::ranges::count_if(::captured_doctest_messages(), [](const ::captured_doctest_message_t& message) {
                return message.severity == ::doctest::assertType::is_check &&
                       ::std::string_view{message.text}.contains("时仿真模型内出现"sv);
            })};
        CHECK_EQ(reported_count, 1);
    }

    TEST_CASE("stop error handling throws assertion_error on model errors")
    {
        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler(::verilator_utils::error_handle_enum::stop)};

        CHECK_FALSE(fixture.context.fatalOnError());
        CHECK_EQ(scheduler.error_limit(), ::verilator_utils::eval_scheduler::max_error_limit);
        fixture.dut.pending_errors = 1;
        ::clear_captured_doctest_messages();

        CHECK_THROWS_WITH_AS(scheduler.loop_once(),
                             ::doctest::Contains{"0ns时因仿真模型内错误停止仿真"},
                             ::verilator_utils::assertion_error);
        CHECK(scheduler.is_error());
        // stop模式对齐Verilator的$stop行为，同时标记错误与结束
        CHECK(scheduler.is_finish());
        // stop模式通过异常报告错误，不再额外向doctest注册失败
        CHECK_EQ(::find_captured_doctest_message("时仿真模型内出现"sv), nullptr);
    }

    TEST_CASE("report error handling stops at the configured error limit" * doctest::expected_failures{2})
    {
        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler(::verilator_utils::error_handle_enum::report, 2u)};

        CHECK_EQ(scheduler.error_limit(), 2u);
        CHECK_EQ(fixture.context.errorLimit(), 2);
        fixture.dut.pending_errors = 2;

        // 第1个错误未达到上限，报告后继续仿真
        CHECK_NOTHROW(scheduler.loop_once());
        CHECK_FALSE(scheduler.is_error());
        CHECK_FALSE(scheduler.is_finish());

        // 第2个错误到达上限，Verilator标记仿真错误并结束仿真，调度器报告后抛出异常
        CHECK_THROWS_WITH_AS(scheduler.loop_once(),
                             ::doctest::Contains{"0ns时因仿真模型内错误停止仿真"},
                             ::verilator_utils::assertion_error);
        CHECK(scheduler.is_error());
        CHECK(scheduler.is_finish());
    }

    TEST_CASE("changing error handling keeps the Verilator context configuration in sync")
    {
        using enum ::verilator_utils::error_handle_enum;

        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler(report)};
        constexpr auto max_error_limit{::verilator_utils::eval_scheduler::max_error_limit};

        scheduler.set_error_handle(fatal);
        CHECK(fixture.context.fatalOnError());
        CHECK_EQ(scheduler.error_limit(), 1u);

        scheduler.set_error_handle(report);
        CHECK_FALSE(fixture.context.fatalOnError());
        CHECK_EQ(scheduler.error_limit(), max_error_limit);

        // 显式设置的上限在切换处理方式时保持不变
        scheduler.set_error_limit(5);
        scheduler.set_error_handle(fatal);
        CHECK(fixture.context.fatalOnError());
        CHECK_EQ(scheduler.error_limit(), 5u);

        scheduler.set_error_handle(stop);
        CHECK_FALSE(fixture.context.fatalOnError());
        CHECK_EQ(scheduler.error_limit(), 5u);

        // 恢复按处理方式推导上限后，上限随处理方式变化
        scheduler.set_error_limit(0);
        CHECK_EQ(scheduler.error_limit(), max_error_limit);
        scheduler.set_error_handle(fatal);
        CHECK_EQ(scheduler.error_limit(), 1u);
    }

    TEST_CASE("set_error_limit rejects values above the maximum")
    {
        ::model_error_fixture fixture{};
        auto scheduler{fixture.make_scheduler()};
        constexpr auto max_error_limit{::verilator_utils::eval_scheduler::max_error_limit};

        CHECK_THROWS_AS(scheduler.set_error_limit(max_error_limit + 1u), ::verilator_utils::assertion_error);
        CHECK_EQ(scheduler.error_limit(), max_error_limit);

        scheduler.set_error_limit(max_error_limit);
        CHECK_EQ(scheduler.error_limit(), max_error_limit);
    }
}
