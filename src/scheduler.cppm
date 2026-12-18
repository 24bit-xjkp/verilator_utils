export module verilator_utils:scheduler;
import :utils;

namespace
{
    using namespace ::std::string_view_literals;
}

namespace verilator_utils::detail
{
    /**
     * @brief 表达任务取消的异常基类，仅在框架内使用
     *
     */
    struct internal_task_cancel_exception : ::std::runtime_error
    { using ::std::runtime_error::runtime_error; };
}  // namespace verilator_utils::detail

export namespace verilator_utils
{
    /**
     * @brief 仿真结束异常类，用于实现协作式取消
     *
     * @note 该异常在框架中使用，不要在框架外捕获它
     */
    struct eval_finish_exception : ::verilator_utils::detail::internal_task_cancel_exception
    {
        eval_finish_exception() noexcept : ::verilator_utils::detail::internal_task_cancel_exception{"仿真正常退出"} {}
    };

    /**
     * @brief 任务取消异常类，用于实现协作式取消
     *
     * @note 该异常在框架中使用，不要在框架外捕获它
     */
    struct task_cancel_exception : ::verilator_utils::detail::internal_task_cancel_exception
    {
        task_cancel_exception() noexcept : ::verilator_utils::detail::internal_task_cancel_exception{"任务取消"} {}
    };

    /**
     * @brief 子任务取消，用于向父任务报告子任务已取消
     *
     * @note 未捕获时，该异常会沿调用链向上传播
     */
    struct subtask_cancel_exception : ::std::runtime_error
    {
        subtask_cancel_exception() noexcept : ::std::runtime_error{"子任务取消"} {}
    };

    /**
     * @brief 仿真超时异常类
     *
     */
    struct eval_timeout_exception : ::std::runtime_error
    {
        eval_timeout_exception() noexcept : ::std::runtime_error{"仿真超时退出"} {}
    };

    /**
     * @brief 基于协程的电路评估调度器
     *
     */
    struct eval_scheduler;

    namespace detail
    {
        struct promise_base;
    }

    /**
     * @brief 判断类型promise_type是否为协程框架支持的承诺类型
     *
     * @tparam promise_type 要判断的类型
     */
    template <typename promise_type>
    concept is_coroutine_promise = ::std::derived_from<promise_type, ::verilator_utils::detail::promise_base> &&
                                   !::std::same_as<promise_type, ::verilator_utils::detail::promise_base>;
}  // namespace verilator_utils

namespace verilator_utils::detail
{
    template <typename type>
    constexpr bool is_coroutine_handle_impl{};

    template <::verilator_utils::is_coroutine_promise type>
    constexpr bool is_coroutine_handle_impl<::std::coroutine_handle<type>>{true};

    /**
     * @brief 判断类型type是否为协程柄
     *
     * @tparam type 要判断的类型
     */
    export template <typename type>
    concept is_coroutine_handle = ::verilator_utils::detail::is_coroutine_handle_impl<type>;

    /**
     * @brief 判断类型type是否为可等待体的await_suspend成员函数的返回类型
     *
     * @tparam type 要判断的类型
     */
    template <typename type>
    concept is_await_suspend_return_type =
        ::verilator_utils::same_as_any<type, void, bool> || ::verilator_utils::detail::is_coroutine_handle<type>;

    /**
     * @brief 判断类型type是否为可等待体
     *
     * @tparam type 要判断的类型
     * @tparam promise_type 承诺类型
     */
    template <typename type, typename promise_type>
    concept is_awaiter = ::verilator_utils::is_coroutine_promise<promise_type> &&
                         requires(type&& self, ::std::coroutine_handle<promise_type> handle) {
                             { self.await_ready() } -> ::std::same_as<bool>;
                             { self.await_suspend(handle) } -> ::verilator_utils::detail::is_await_suspend_return_type;
                             self.await_resume();
                         };

    /**
     * @brief 永不挂起的可等待体
     *
     */
    export struct no_suspend_awaiter : ::std::suspend_never
    {
        void set_promise(this auto&& self, ::std::derived_from<::verilator_utils::detail::promise_base> auto& promise) noexcept(
            noexcept(self.set_promise_impl(promise)))
            requires (requires() {
                { self.set_promise_impl(promise) } -> ::std::same_as<void>;
            })
        { self.set_promise_impl(promise); }
    };

    /**
     * @brief 可以获知实际承诺体的可等待体基类
     *
     */
    export struct with_promise_awaiter
    {
        void set_promise(this auto&& self, ::std::derived_from<::verilator_utils::detail::promise_base> auto& promise) noexcept(
            noexcept(self.set_promise_impl(promise)))
            requires (requires() {
                { self.set_promise_impl(promise) } -> ::std::same_as<void>;
            })
        { self.set_promise_impl(promise); }
    };

    /**
     * @brief 协程状态枚举
     *
     */
    enum class status_enum : ::std::uint8_t
    {
        /// 协程正在创建
        creating,
        /// 初始化执行完毕
        initial_suspend,
        /// 协程正在执行
        running,
        /// 协程已挂起，等待调度执行
        suspended,
        /// 协程收到取消请求
        cancel_requested,
        /// 协程已取消
        canceled,
        /// 协程异常退出
        aborted,
        /// 协程执行完毕
        finished,
    };

    /**
     * @brief 向需要挂起的可等待体中注册挂起点的源代码位置信息
     *
     * @tparam awaiter_t 可等待体
     */
    template <typename awaiter_t>
    struct awaiter_wrapper;

    /**
     * @brief 协程种类枚举
     *
     */
    enum class coroutine_type_enum : ::std::uint8_t
    {
        /// 根协程
        root_coroutine,
        /// 同步子协程
        sub_coroutine,
        /// 异步协程
        async_coroutine,
    };

    // 导出coroutine_pair、promise_base和promise_with_return以支持在verilator_utils模块外扩展任务类型

    export struct promise_base;

    /**
     * @brief 协程状态对，包含协程柄和类型擦除的承诺指针
     *
     */
    export struct coroutine_pair
    {
        /// 协程柄
        ::std::coroutine_handle<> handle{};
        /// 类型擦除的承诺指针
        ::verilator_utils::detail::promise_base* promise{};

        // NOLINTBEGIN(*-explicit-constructor)

        /**
         * @brief 从未类型擦除的协程柄构造协程状态对
         *
         * @param handle 未类型擦除的协程柄
         */
        coroutine_pair(::verilator_utils::detail::is_coroutine_handle auto handle) noexcept :
            handle{handle}, promise{::std::addressof(handle.promise())}
        {
        }

        /**
         * @brief 从未类型擦除的承诺体构造协程状态对
         *
         * @tparam promise_type 承诺类型
         * @param handle 未类型擦除的承诺体
         */
        template <::verilator_utils::is_coroutine_promise promise_type>
        coroutine_pair(promise_type& promise) noexcept :
            handle{::std::coroutine_handle<promise_type>::from_promise(promise)}, promise{::std::addressof(promise)}
        {
        }

        /**
         * @brief 从类型擦除的协程柄和承诺指针构造协程状态对
         *
         * @param handle 协程柄
         * @param promise 承诺指针
         */
        coroutine_pair(::std::coroutine_handle<> handle, ::verilator_utils::detail::promise_base* promise) noexcept :
            handle{handle}, promise{promise}
        {
        }

        /**
         * @brief 构造空的协程状态对
         *
         */
        coroutine_pair() noexcept = default;

        friend bool operator== (const coroutine_pair& lhs, ::std::nullptr_t /* unused */) noexcept
        {
            // 由于协程柄和承诺指针指代同一个协程，因此比较一个即可
            return lhs.handle == nullptr;
        }

        friend bool operator== (const coroutine_pair& lhs, const coroutine_pair& rhs) noexcept
        {
            // 由于协程柄和承诺指针指代同一个协程，因此比较一个即可
            return lhs.handle == rhs.handle;
        }

        friend ::std::strong_ordering operator<=> (const coroutine_pair& lhs, const coroutine_pair& rhs) noexcept
        {
            // 由于协程柄和承诺指针指代同一个协程，因此比较一个即可
            return lhs.handle <=> rhs.handle;
        }

        // NOLINTEND(*-explicit-constructor)
    };
}  // namespace verilator_utils::detail

export namespace verilator_utils
{
    using ::verilator_utils::detail::is_coroutine_handle;

    /**
     * @brief 协程栈回溯
     *
     */
    struct coroutine_stacktrace
    {
        /// 协程栈帧
        struct frame
        {
            /// 指向协程帧的指针
            void* coroutine_frame_ptr{};
            /// 协程挂起位置
            ::std::source_location location{};
            /// 协程类型
            ::verilator_utils::detail::coroutine_type_enum type{};

            frame() noexcept = default;

            explicit frame(::verilator_utils::detail::coroutine_pair pair) noexcept;

            explicit frame(void* coroutine_frame_ptr,
                           ::std::source_location location,
                           ::verilator_utils::detail::coroutine_type_enum type) noexcept :
                coroutine_frame_ptr{coroutine_frame_ptr}, location{location}, type{type}
            {
            }
        };

        /// 协程栈帧数组
        ::std::vector<frame> frames{};

        /**
         * @brief 创建一个空的协程栈回溯对象
         *
         */
        coroutine_stacktrace() noexcept = default;

        /**
         * @brief 创建一个协程栈回溯对象
         *
         * @param pair 协程状态对
         */
        explicit coroutine_stacktrace(::verilator_utils::detail::coroutine_pair pair) :
            frames{backtrace(pair) | ::std::ranges::to<::std::vector>()}
        {
        }

        /**
         * @brief 创建一个协程栈回溯对象，失败时不抛出异常而是保持栈帧数组为空
         *
         * @param pair 协程状态对
         */
        explicit coroutine_stacktrace(::std::nothrow_t, ::verilator_utils::detail::coroutine_pair pair) noexcept
        {
            try
            {
                frames = backtrace(pair) | ::std::ranges::to<::std::vector>();
            }
            catch(...)
            {
                frames.clear();
            }
        }

        /**
         * @brief 判断栈帧数组是否为空
         *
         * @return 栈帧数组是否为空
         */
        [[nodiscard]] bool empty() const noexcept { return frames.empty(); }

        /**
         * @brief 清空栈帧数组
         *
         */
        void clear() noexcept { frames.clear(); }

        /**
         * @brief 开始协程栈回溯
         *
         * @param pair 协程状态对
         * @return 协程栈帧生成器
         */
        static ::verilator_utils::generator<frame> backtrace(::verilator_utils::detail::coroutine_pair pair);
    };

    /**
     * @brief 协程异常类型，带有协程栈回溯信息
     *
     */
    struct coroutine_exception : ::std::exception
    {
        /**
         * @brief 构造协程异常对象
         *
         * @param exception 原始异常指针
         * @param stacktrace 协程栈回溯
         */
        explicit coroutine_exception(::std::exception_ptr exception,
                                     ::verilator_utils::coroutine_stacktrace stacktrace = {}) noexcept :
            exception_{::std::move(exception)}, stacktrace_{::std::move(stacktrace)}
        {
        }

        /**
         * @brief 获取原始异常指针
         *
         * @return 原始异常指针的引用
         */
        [[nodiscard]] const ::std::exception_ptr& exception() const noexcept { return exception_; }

        /**
         * @brief 获取协程栈回溯
         *
         * @return 协程栈回溯引用
         */
        [[nodiscard]] const ::verilator_utils::coroutine_stacktrace& stacktrace() const noexcept { return stacktrace_; }

        /**
         * @brief 重新抛出原始异常
         *
         */
        void rethrow_exception() const { ::std::rethrow_exception(exception_); }

        /**
         * @brief 转化为原始异常
         *
         * @tparam type 原始异常类型
         * @return 指向原始异常对象的指针，转化失败为空指针
         */
        template <typename type>
        const type* as() const noexcept
        {
            try
            {
                ::std::rethrow_exception(exception_);
            }
            catch(const type& exception)
            {
                return ::std::addressof(exception);
            }
            catch(...)
            {
                return nullptr;
            }
        }

        [[nodiscard]] const char* what() const noexcept override
        {
            if(message.empty()) { message = generate_message(); }
            return message.c_str();
        }

    private:
        ::std::exception_ptr exception_;
        ::verilator_utils::coroutine_stacktrace stacktrace_;
        mutable ::std::string message{};

        ::std::string generate_message() const noexcept;
    };
}  // namespace verilator_utils

namespace verilator_utils::detail
{
    /**
     * @brief 协程承诺类型的基类
     *
     */
    export struct promise_base
    {
        /// 协程状态枚举
        using status_enum = ::verilator_utils::detail::status_enum;
        /// 异常指针
        ::std::exception_ptr exception{};
        ::verilator_utils::detail::coroutine_pair parent{};
        /// 调度器指针，用于实现隐式的调度器传递
        ::verilator_utils::eval_scheduler* scheduler{};
        /// 协程挂起点的源代码位置
        ::std::source_location suspend_location{};
        /// 栈回溯条目
        ::verilator_utils::coroutine_stacktrace stacktrace{};
        /// 与栈回溯条目对应的异常指针
        ::std::exception_ptr stacktrace_exception{};
        /// 协程状态
        status_enum status{status_enum::creating};
        /// 是否为异步协程
        /// - 为false表示同步协程，执行完毕后立即跳转到父协程
        /// - 为true表示异步协程
        bool is_async{};

        /// 协程种类枚举
        using coroutine_type_enum = ::verilator_utils::detail::coroutine_type_enum;

        /// - 无父的同步协程为根协程，生命周期由调度器管理
        /// - 有父的同步协程为同步子协程，生命周期由父协程的task对象管理
        /// - 异步协程为异步协程，生命周期由父协程的async_task对象管理

    private:
        struct initial_awaiter : ::std::suspend_always
        {
            promise_base& promise;

            void await_resume();
        };

        struct final_awaiter : ::std::suspend_always
        {
            promise_base& promise;

            [[nodiscard]] ::std::coroutine_handle<> await_suspend(::std::coroutine_handle<> handle) const noexcept;
        };

    public:
        /**
         * @brief 协程初始挂起
         *
         * @return 可等待体，总是挂起协程
         */
        initial_awaiter initial_suspend() noexcept
        {
            status = status_enum::initial_suspend;
            return {.promise = *this};
        }

        /**
         * @brief 协程最终挂起
         *
         * @return 挂起协程，若存在父协程则跳转到父协程执行，
         */
        final_awaiter final_suspend() noexcept { return {.promise = *this}; }

        /**
         * @brief 判断协程的种类
         *
         * @return 协程种类枚举
         */
        [[nodiscard]] coroutine_type_enum classify() const noexcept
        {
            using enum coroutine_type_enum;
            if(this->is_async) { return async_coroutine; }
            return parent == nullptr ? root_coroutine : sub_coroutine;
        }

        /**
         * @brief 检查任务是否绑定到调度器
         *
         * @return 已绑定则返回调度器指针，否则断言失败
         */
        [[nodiscard]] ::verilator_utils::eval_scheduler* check_scheduler() const
        {
            // NOLINTNEXTLINE(clang-analyzer-core.UndefinedBinaryOperatorResult)
            ::verilator_utils::check{}(scheduler != nullptr, "任务必须绑定调度器"sv);
            return scheduler;
        }

        /**
         * @brief 将协程中抛出的异常存储到异常指针中
         *
         */
        void unhandled_exception(::std::source_location location = ::std::source_location::current()) noexcept
        {
            // 复用suspend_location来表示协程内异常抛出位置
            suspend_location = location;
            // 总是捕获异常，然后在final_suspend中进行分类处理
            exception = ::std::current_exception();
            // 异常不同时清空栈回溯条目
            if(exception != stacktrace_exception) { stacktrace.clear(); }
        }

        /**
         * @brief 获取承诺体中是否存在未处理异常
         *
         * @return 是否存在未处理异常
         */
        [[nodiscard]] bool with_unhandled_exception() const noexcept { return static_cast<bool>(exception); }

        /**
         * @brief 重新抛出协程中抛出的异常
         *
         * @note 若协程是通过抛出仿真结束异常结束的，则不重新抛出异常
         */
        void rethrow_exception() const
        {
            if(with_unhandled_exception()) { ::std::rethrow_exception(exception); }
        }

        /**
         * @brief 判断协程是否正常结束
         *
         * @return 是否已正常结束
         */
        [[nodiscard]] bool is_coroutine_finished() const noexcept { return status == status_enum::finished; }

        /**
         * @brief 判断协程是否退出，不论退出方式
         *
         * @return 协程是否退出
         */
        [[nodiscard]] bool is_coroutine_exited() const noexcept
        { return status == status_enum::finished || status == status_enum::aborted || status == status_enum::canceled; }

        /**
         * @brief 转发可等待体
         *
         * @tparam awaiter_t 可等待体类型
         * @param awaiter 可等待体对象
         * @return 转发的可等待体对象
         */
        template <::verilator_utils::is_coroutine_promise promise_type, typename awaiter_t>
        decltype(auto) await_transform(this promise_type& self, awaiter_t&& awaiter)
        {
            using pure_awaiter_t = ::std::remove_cvref_t<awaiter_t>;
            if constexpr(::std::derived_from<pure_awaiter_t, ::verilator_utils::detail::no_suspend_awaiter>)
            {
                // 通过set_promise向可等待体传递承诺引用
                awaiter.set_promise(self);
                return ::std::forward<awaiter_t>(awaiter);
            }
            else if constexpr(::std::derived_from<pure_awaiter_t, ::std::suspend_never>)
            {
                // 不需要等待的可等待体直接转发
                return ::std::forward<awaiter_t>(awaiter);
            }
            else if constexpr(requires(awaiter_t&& awaiter) {
                                  { awaiter.operator co_await() } -> ::verilator_utils::detail::is_awaiter<promise_type>;
                              })
            {
                return self.await_transform(::std::forward<awaiter_t>(awaiter).operator co_await());
            }
            else if constexpr(requires(awaiter_t&& awaiter) {
                                  { operator co_await(awaiter) } -> ::verilator_utils::detail::is_awaiter<promise_type>;
                              })
            {
                return self.await_transform(operator co_await(::std::forward<awaiter_t>(awaiter)));
            }
            else if constexpr(::verilator_utils::detail::is_awaiter<awaiter_t, promise_type>)
            {
                if constexpr(::std::derived_from<pure_awaiter_t, ::verilator_utils::detail::with_promise_awaiter>)
                {
                    // 通过set_promise向可等待体传递承诺引用
                    awaiter.set_promise(self);
                }
                return ::verilator_utils::detail::awaiter_wrapper<pure_awaiter_t>{self, ::std::forward<awaiter_t>(awaiter)};
            }
            else
            {
                static_assert(false, "未知的可等待体类型");
                return ::std::suspend_never{};
            }
        }

        /**
         * @brief 判断任务是否可取消
         *
         * @return 是否可取消
         */
        [[nodiscard]] bool cancel_possible() const noexcept
        { return status == status_enum::initial_suspend || status == status_enum::suspended; }

        /**
         * @brief 取消任务
         *
         */
        void cancel()
        {
            ::verilator_utils::check{}(cancel_possible(), "当前任务状态为{}，不可取消"sv, ::std::to_underlying(status));
            status = status_enum::cancel_requested;
        }

        /**
         * @brief 判断任务是否收到取消请求
         *
         * @return 是否收到取消请求
         */
        [[nodiscard]] bool cancel_requested() const noexcept { return status == status_enum::cancel_requested; }
    };

    template <typename awaiter_t>
    struct awaiter_wrapper_promise
    {
        ::verilator_utils::detail::promise_base& _promise;

        ::verilator_utils::detail::promise_base& promise() noexcept { return _promise; }
    };

    template <typename awaiter_t>
        requires (requires(awaiter_t&& awaiter) {
            awaiter.promise;
            requires ::std::same_as<decltype(awaiter.promise), ::verilator_utils::detail::promise_base*>;
        })
    struct awaiter_wrapper_promise<awaiter_t>
    {
        explicit awaiter_wrapper_promise(::verilator_utils::detail::promise_base& /* unused */) noexcept {}

        ::verilator_utils::detail::promise_base& promise(this auto&& self) noexcept { return *self.awaiter.promise; }
    };

    template <typename awaiter_t>
    struct awaiter_wrapper : ::verilator_utils::detail::awaiter_wrapper_promise<awaiter_t>
    {
        template <typename actual_awaiter_t>
        awaiter_wrapper(::verilator_utils::is_coroutine_promise auto& promise, actual_awaiter_t&& awaiter) :
            ::verilator_utils::detail::awaiter_wrapper_promise<awaiter_t>{promise},
            awaiter{::std::forward<actual_awaiter_t>(awaiter)}
        {
        }

        awaiter_t awaiter;

        bool await_ready() noexcept(noexcept(awaiter.await_ready())) { return awaiter.await_ready(); }

        auto await_suspend(
            ::verilator_utils::is_coroutine_handle auto handle,
            ::std::source_location location = ::std::source_location::current()) noexcept(noexcept(awaiter.await_suspend(handle)))
        {
            if constexpr(::std::same_as<decltype(awaiter.await_suspend(handle)), bool>)
            {
                auto need_suspend{awaiter.await_suspend(handle)};
                if(need_suspend)
                {
                    this->promise().suspend_location = location;
                    this->promise().status = ::verilator_utils::detail::status_enum::suspended;
                }
                return need_suspend;
            }
            else
            {
                this->promise().suspend_location = location;
                this->promise().status = ::verilator_utils::detail::status_enum::suspended;
                return awaiter.await_suspend(handle);
            }
        }

        decltype(auto) await_resume();
    };

    /**
     * @brief 协程返回值实现
     *
     * @tparam return_t 返回类型
     */
    export template <typename return_t>
    struct promise_with_return
    {
        using return_type = return_t;

        union buffer_t
        {
            return_type value;

            constexpr buffer_t() noexcept {}

            constexpr ~buffer_t() noexcept {}

            constexpr buffer_t(const buffer_t&) noexcept = delete;
            constexpr buffer_t(buffer_t&&) noexcept = delete;
            constexpr buffer_t& operator= (const buffer_t&) noexcept = delete;
            constexpr buffer_t& operator= (buffer_t&&) noexcept = delete;
        } buffer;

        /**
         * @brief 将返回值置于承诺体中
         *
         * @tparam value_type 返回值类型
         * @param value 返回值
         */
        template <typename value_type>
            requires (::std::constructible_from<return_type, value_type&&>)
        void return_value(value_type&& value) noexcept(::std::is_nothrow_constructible_v<return_type, value_type&&>)
        { ::std::construct_at(::std::addressof(buffer.value), ::std::forward<value_type>(value)); }

        /**
         * @brief 从承诺体中获取返回值
         *
         * @note 必须在调用过return_value后才能调用
         * @return 返回值
         */
        return_type get_return_value() noexcept(::std::is_nothrow_move_constructible_v<return_type>)
        { return ::std::move(buffer.value); }

        /**
         * @brief 析构承诺体中的返回值
         *
         * @note 必须在调用过return_value后才能调用
         */
        void destroy_return_value() noexcept { ::std::destroy_at(::std::addressof(buffer.value)); }
    };

    template <typename return_t>
        requires (::std::is_reference_v<return_t>)
    struct promise_with_return<return_t>
    {
        using return_type = return_t;
        using pointer = ::std::add_pointer_t<::std::remove_reference_t<return_type>>;

        pointer ptr{};

        /**
         * @brief 将返回值置于承诺体中
         *
         * @param ref 返回值
         */
        void return_value(auto&& ref) noexcept
            requires (::std::convertible_to<decltype(ref), return_type>)
        { ptr = ::std::addressof(ref); }

        /**
         * @brief 从承诺体中获取返回值
         *
         * @note 必须在调用过return_value后才能调用
         * @return 返回值
         */
        return_type get_return_value() noexcept { return *ptr; }

        /**
         * @brief 析构承诺体中的返回值
         *
         * @note 必须在调用过return_value后才能调用
         */
        void destroy_return_value() noexcept {}
    };

    /**
     * @brief 协程返回空值的特化
     *
     */
    template <>
    struct promise_with_return<void>
    {
        using return_type = void;

        /**
         * @brief 返回空值
         *
         */
        static void return_void() noexcept {}

        /**
         * @brief 从承诺体中获取返回值
         *
         * @note 必须在调用过return_value后才能调用
         */
        static void get_return_value() noexcept {}

        /**
         * @brief 析构承诺体中的返回值
         *
         * @note 必须在调用过return_value后才能调用
         */
        void destroy_return_value() noexcept {}
    };

    template <typename promise_type>
    struct subtask_awaiter : ::verilator_utils::detail::with_promise_awaiter
    {
        using handle_t = ::std::coroutine_handle<promise_type>;
        using return_type = promise_type::return_type;
        /// 子任务的协程句柄
        handle_t subhandle;
        /// 父任务的承诺指针
        ::verilator_utils::detail::promise_base* promise{};

        void set_promise_impl(::verilator_utils::detail::promise_base& promise) { this->promise = &promise; }

        /**
         * @brief 检查子任务是否完成
         *
         * @return 子任务是否完成
         */
        [[nodiscard]] bool await_ready() const noexcept { return subhandle.done(); }

        /**
         * @brief 挂起当前任务并跳转到子任务执行，等待子任务完成后恢复当前任务执行
         *
         * @param parent 当前任务的协程句柄
         * @return 子任务的协程句柄
         */
        [[nodiscard]] handle_t await_suspend(::verilator_utils::is_coroutine_handle auto parent) const noexcept
        {
            subhandle.promise().parent = parent;
            subhandle.promise().scheduler = parent.promise().scheduler;
            return subhandle;
        }

        /**
         * @brief 恢复当前任务执行
         *
         * @throws eval_finish_exception 若仿真已结束，抛出异常以实现协作式取消
         * @throws 若子任务抛出异常，则重新抛出异常
         */
        return_type await_resume();
    };
}  // namespace verilator_utils::detail

export namespace verilator_utils::detail
{
    /**
     * @brief 协程栈帧指针字段的宽度
     *
     * 与Stack trace的地址字段一致，按指针的十六进制位数（含0x前缀）取固定宽度，
     * 使得高位补0后各帧的指针字段等宽
     */
    constexpr inline ::std::size_t coroutine_frame_pointer_width{2 * sizeof(void*) + 2};

    /**
     * @brief 获取协程类型的名称
     *
     * @param type 协程类型
     * @return 协程类型名称
     */
    [[nodiscard]] constexpr ::std::string_view
        coroutine_type_name(::verilator_utils::detail::promise_base::coroutine_type_enum type) noexcept
    {
        using enum ::verilator_utils::detail::promise_base::coroutine_type_enum;
        switch(type)
        {
            case root_coroutine: return "root"sv;
            case sub_coroutine: return "sub"sv;
            case async_coroutine: return "async"sv;
        }
        ::std::unreachable();
    }

    /**
     * @brief 协程类型字段的宽度，含括号
     *
     * 取所有协程类型名称中最宽者，格式化时在类型字段右侧补空格即可使各帧的in关键字对齐
     * @return 协程类型字段的宽度
     */
    [[nodiscard]] consteval ::std::size_t coroutine_type_field_width() noexcept
    {
        using enum ::verilator_utils::detail::promise_base::coroutine_type_enum;
        ::std::size_t width{};
        for(const auto type: {root_coroutine, sub_coroutine, async_coroutine})
        {
            width = ::std::max(width, coroutine_type_name(type).size() + 2);
        }
        return width;
    }
}  // namespace verilator_utils::detail

export namespace std
{
    template <>
    struct formatter<::verilator_utils::detail::promise_base::coroutine_type_enum>
    {
        constexpr static auto parse(::std::format_parse_context& ctx)
        {
            return ::verilator_utils::detail::format_string::parse_no_flags(
                ctx,
                "无效的verilator_utils::detail::promise_base::coroutine_type_enum格式符"sv);
        }

        template <typename iter_t>
        static auto format(::verilator_utils::detail::promise_base::coroutine_type_enum value,
                           ::std::basic_format_context<iter_t, char>& ctx)
        { return ::std::format_to(ctx.out(), "{}"sv, ::verilator_utils::detail::coroutine_type_name(value)); }
    };

    /**
     * @brief 协程栈帧格式化支持
     *
     * 布局与Stack trace的栈帧一致：指针值按指针宽度补0，协程类型字段右侧补空格，
     * 使得各帧的类型字段等宽、指针字段与in关键字对齐；
     * 各字段的着色也与Stack trace一致：指针和行列号为蓝色，函数名为黄色，文件路径为绿色
     * 支持的格式符：
     * - #: 输出带ANSI颜色的协程栈帧，颜色使用方式与断言消息一致
     * - {}: 由嵌套参数动态选择是否输出ANSI颜色，参数类型须为bool
     */
    template <>
    struct formatter<::verilator_utils::coroutine_stacktrace::frame>
    {
        bool with_color{};
        ::std::size_t color_argument_id{::verilator_utils::detail::format_string::npos};

        constexpr auto parse(::std::format_parse_context& ctx)
        {
            return ::verilator_utils::detail::format_string::parse_detail_flag(
                ctx,
                "无效的verilator_utils::coroutine_stacktrace::stacktrace_frame格式符"sv,
                with_color,
                color_argument_id);
        }

        template <typename iter_t>
        auto format(const ::verilator_utils::coroutine_stacktrace::frame& value,
                    ::std::basic_format_context<iter_t, char>& ctx) const
        {
            using namespace ::verilator_utils::detail::assertion_color;
            const auto use_color{
                ::verilator_utils::detail::format_string::resolve_detail_flag(ctx, with_color, color_argument_id)};
            constexpr auto type_field_width{::verilator_utils::detail::coroutine_type_field_width()};
            const auto type_name{::verilator_utils::detail::coroutine_type_name(value.type)};
            const auto out{::std::format_to(ctx.out(),
                                            "{}{:#0{}x}{} ({}){:{}}"sv,
                                            use_color ? blue : none,
                                            ::std::bit_cast<::std::uintptr_t>(value.coroutine_frame_ptr),
                                            ::verilator_utils::detail::coroutine_frame_pointer_width,
                                            use_color ? reset : none,
                                            type_name,
                                            ""sv,
                                            type_field_width - (type_name.size() + 2))};
            return ::std::format_to(out,
                                    " in {}{}{} at {}{}{}:{}{}{}:{}{}{}"sv,
                                    use_color ? yellow : none,
                                    value.location.function_name(),
                                    use_color ? reset : none,
                                    use_color ? green : none,
                                    value.location.file_name(),
                                    use_color ? reset : none,
                                    use_color ? blue : none,
                                    value.location.line(),
                                    use_color ? reset : none,
                                    use_color ? blue : none,
                                    value.location.column(),
                                    use_color ? reset : none);
        }
    };

    /**
     * @brief 协程栈回溯格式化支持
     *
     * 支持的格式符：
     * - #: 输出带ANSI颜色的协程栈回溯，颜色使用方式与断言消息一致
     * - {}: 由嵌套参数动态选择是否输出ANSI颜色，参数类型须为bool
     */
    template <>
    struct formatter<::verilator_utils::coroutine_stacktrace>
    {
        bool with_color{};
        ::std::size_t color_argument_id{::verilator_utils::detail::format_string::npos};

        constexpr auto parse(::std::format_parse_context& ctx)
        {
            return ::verilator_utils::detail::format_string::parse_detail_flag(
                ctx,
                "无效的verilator_utils::coroutine_stacktrace格式符"sv,
                with_color,
                color_argument_id);
        }

        template <typename iter_t>
        auto format(const ::verilator_utils::coroutine_stacktrace& value, ::std::basic_format_context<iter_t, char>& ctx) const
        {
            const auto use_color{
                ::verilator_utils::detail::format_string::resolve_detail_flag(ctx, with_color, color_argument_id)};
            auto out{::std::format_to(ctx.out(),
                                      "{}Coroutine stack trace (most recent call first):\n"sv,
                                      use_color ? ::verilator_utils::detail::assertion_color::reset : ""sv)};
            // 与Stack trace一致，帧编号按总条目数自适应宽度，使各帧的指针字段对齐
            const auto number_width{value.frames.empty() ? 1zu : ::std::to_string(value.frames.size() - 1).size()};
            for(auto&& [i, frame]: value.frames | ::std::views::enumerate)
            {
                out = ::std::format_to(out, "#{:<{}} {:{}}\n"sv, i, number_width, frame, use_color);
            }
            return out;
        }
    };
}  // namespace std

namespace verilator_utils
{
    ::verilator_utils::coroutine_stacktrace::frame::frame(::verilator_utils::detail::coroutine_pair pair) noexcept :
        coroutine_frame_ptr{pair.handle.address()}, location{pair.promise->suspend_location}, type{pair.promise->classify()}
    {
    }

    auto ::verilator_utils::coroutine_stacktrace::backtrace(::verilator_utils::detail::coroutine_pair pair)
        -> ::verilator_utils::generator<frame>
    {
        while(pair != nullptr) { co_yield frame{::std::exchange(pair, pair.promise->parent)}; }
    }

    auto ::verilator_utils::coroutine_exception::generate_message() const noexcept -> ::std::string
    {
        try
        {
            ::std::string_view message{};
            try
            {
                ::std::rethrow_exception(exception_);
            }
            catch(const ::std::exception& exception)
            {
                message = exception.what();
            }
            catch(...)
            {
                message = "unknown"sv;
            }
            if(stacktrace_.empty()) { return ::std::format("{}\nCoroutine stack trace unavailable"sv, message); }
            const auto use_color{::verilator_utils::detail::should_colorize_assertion_message()};
            return ::std::format("{}\n{:{}}"sv, message, stacktrace_, use_color);
        }
        catch(...)
        {
            ::std::unreachable();
        }
    }
}  // namespace verilator_utils

export namespace doctest
{
    template <>
    struct StringMaker<::verilator_utils::coroutine_stacktrace::frame>
    {
        static ::doctest::String convert(const ::verilator_utils::coroutine_stacktrace::frame& value)
        { return ::std::format("{:{}}"sv, value, ::verilator_utils::detail::should_colorize_assertion_message()); }
    };

    template <>
    struct StringMaker<::verilator_utils::coroutine_stacktrace>
    {
        static ::doctest::String convert(const ::verilator_utils::coroutine_stacktrace& value)
        { return ::std::format("{:{}}"sv, value, ::verilator_utils::detail::should_colorize_assertion_message()); }
    };
}  // namespace doctest

export namespace verilator_utils
{
    /**
     * @brief 同步任务类型
     *
     */
    template <typename return_t = void>
    struct task
    {
        struct promise_type;
        /// 协程句柄类型
        using handle_t = ::std::coroutine_handle<promise_type>;
        /// 协程状态枚举
        using status_enum = ::verilator_utils::detail::status_enum;

        /**
         * @brief 同步任务的承诺类型
         *
         */
        struct promise_type  // NOLINT(cppcoreguidelines-special-member-functions,misc-multiple-inheritance)
            :
            ::verilator_utils::detail::promise_base,
            ::verilator_utils::detail::promise_with_return<return_t>
        {
        private:
            using base_t = ::verilator_utils::detail::promise_with_return<return_t>;
            using base_t::destroy_return_value;
            using base_t::get_return_value;

        public:
            using typename base_t::return_type;

            /**
             * @brief 析构协程帧内储存的返回值
             *
             */
            ~promise_type() noexcept
            {
                if(is_coroutine_finished()) { destroy_return_value(); }
            }

            /**
             * @brief 获取任务的返回对象
             *
             * @return 任务对象
             */
            task get_return_object() noexcept { return task{handle_t::from_promise(*this)}; }

            /**
             * @brief 从承诺中获取协程结果
             *
             * @note 使用移动构造将结果所有权转移到外部
             */
            [[nodiscard]] return_type result()
            {
                ::verilator_utils::check{}(is_coroutine_exited(), "协程尚未执行完成，不能获取结果"sv);
                ::verilator_utils::check{}(is_coroutine_finished(), "协程非正常退出，不能获取结果"sv);
                return get_return_value();
            }
        };

        /**
         * @brief 任务构造函数
         *
         * @param handle 协程句柄
         */
        explicit task(handle_t handle) noexcept : handle_{handle} {}

        /**
         * @brief 任务析构函数，销毁协程句柄
         *
         */
        ~task() noexcept { destroy(); }

        task(const task& other) noexcept = delete;
        task& operator= (const task& other) noexcept = delete;
        task& operator= (task&& other) noexcept = delete;

        task(task&& other) noexcept : handle_{::std::exchange(other.handle_, nullptr)} {}

        /**
         * @brief 检查任务对象是否绑定了协程柄
         *
         * @return 是否绑定了协程柄
         */
        explicit operator bool() const noexcept { return static_cast<bool>(handle_); }

        /**
         * @brief 判断任务对象是否可同步
         *
         * @return 是否可同步
         */
        [[nodiscard]] bool joinable() const noexcept { return static_cast<bool>(handle_); }

        /**
         * @brief 检查任务是否完成
         *
         * @return 任务是否完成
         */
        [[nodiscard]] bool done() const
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能检查是否完成"sv);
            return handle_.done();
        }

        /**
         * @brief 恢复任务执行
         *
         */
        void resume()
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能恢复执行"sv);
            handle_.resume();
        }

        /**
         * @brief 重新抛出任务中抛出的异常
         *
         * @note 若任务是通过抛出仿真结束异常结束的，则不重新抛出异常
         */
        void rethrow_exception() const { promise().rethrow_exception(); }

        /**
         * @brief 分离任务的协程句柄，此后任务不再持有该句柄
         *
         * @return 任务的协程句柄
         */
        [[nodiscard]] handle_t detach() noexcept { return ::std::exchange(handle_, nullptr); }

        /**
         * @brief 获取任务的协程句柄
         *
         * @return 任务的协程句柄
         */
        [[nodiscard]] handle_t handle() const noexcept { return handle_; }

        /**
         * @brief 获取任务的promise对象
         *
         * @return 任务的promise对象引用
         */
        [[nodiscard]] promise_type& promise() const
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能获取承诺体"sv);
            return handle_.promise();
        }

        /**
         * @brief 销毁任务的协程句柄
         *
         */
        void destroy() noexcept
        {
            if(handle_) { ::std::exchange(handle_, nullptr).destroy(); }
        }

        /**
         * @brief 判断任务是否可取消
         *
         * @return 是否可取消
         */
        [[nodiscard]] bool cancel_possible() const
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能检查取消状态"sv);
            return handle_.promise().cancel_possible();
        }

        /**
         * @brief 取消任务
         *
         */
        void cancel() const
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能取消"sv);
            handle_.promise().cancel();
        }

        /**
         * @brief 判断任务是否收到取消请求
         *
         * @return 是否收到取消请求
         */
        [[nodiscard]] bool cancel_requested() const
        {
            ::verilator_utils::check{}(joinable(), "任务未绑定协程，不能检查取消状态"sv);
            return handle_.promise().cancel_requested();
        }

        /**
         * @brief 调用子任务，立即跳转到子任务执行，等待子任务完成后恢复当前任务执行
         *
         * @return 可等待体
         */
        friend ::verilator_utils::detail::subtask_awaiter<promise_type> operator co_await(const task& subtask)
        {
            ::verilator_utils::check{}(subtask.joinable(), "子任务未绑定协程，不能等待"sv);
            return ::verilator_utils::detail::subtask_awaiter<promise_type>{{}, subtask.handle_};
        }

    private:
        handle_t handle_;
    };

    /**
     * @brief 检查类型是否为事件回调函数，即返回bool的可调用类型
     *
     * @note 回调函数返回true表示事件发生
     * @tparam type 要检查的类型
     */
    template <typename type>
    concept is_event_callback = ::std::is_invocable_r_v<bool, type>;

    /**
     * @brief 带有挂起队列的设施的基类
     *
     * @note 派生对象上存在挂起任务时不能析构：任务被唤醒时会访问同步体。
     *       推荐让派生对象比调度器长寿，此时调度器析构时会回收全部挂起任务并解除绑定；
     *       若派生对象先于调度器析构，则析构前必须确保仿真已经结束
     */
    struct with_suspend_queue  // NOLINT(cppcoreguidelines-virtual-class-destructor)
    {
        /**
         * @brief 挂起队列的转储结果
         *
         */
        struct dump_t
        {
            /// 挂起队列的类型名称，不可用时为空
            ::std::string type{};
            /// 挂起队列的构造点
            ::std::source_location location{};
            /// 挂起协程状态对数组
            ::std::vector<::verilator_utils::detail::coroutine_pair> entries{};
        };

        /**
         * @brief 构造带有挂起队列的设施
         *
         * @param location 挂起队列的构造点，默认取调用处的源代码位置
         */
        constexpr explicit with_suspend_queue(::std::source_location location = ::std::source_location::current()) noexcept :
            location_{location}
        {
        }

        /**
         * @brief 获取挂起队列的类型名称
         *
         * RTTI可用时默认返回反修饰后的动态类型名称，并保留模块名；RTTI不可用时返回空字符串
         * @return 类型名称
         */
        [[nodiscard]] virtual ::std::string dump_type() const
        {
#ifdef __cpp_rtti
            return ::verilator_utils::detail::demangle_type_name(typeid(*this));
#else
            return {};
#endif
        }

        /**
         * @brief 判断挂起队列是否为空
         *
         * 挂起条目在队列为空时可能仍保留注册，调度器通过该函数避免把空队列当作死锁
         * @return 挂起队列是否为空
         */
        [[nodiscard]] virtual bool dump_empty() const noexcept = 0;

        /**
         * @brief 获取所有挂起的协程状态对
         *
         * 默认实现返回空数组，表示该同步体不支持导出挂起协程状态
         * @return 挂起协程状态对数组
         */
        [[nodiscard]] virtual ::std::vector<::verilator_utils::detail::coroutine_pair> dump_entries() const { return {}; }

        /**
         * @brief 转储挂起队列状态
         *
         * 组合挂起队列的构造点、类型名称和挂起协程状态
         * @return 挂起队列的转储结果
         */
        [[nodiscard]] dump_t dump() const { return {.type = dump_type(), .location = location_, .entries = dump_entries()}; }

    protected:
        friend struct ::verilator_utils::eval_scheduler;

        /**
         * @brief 回收挂起队列中的任务并解除同步体与调度器的绑定
         *
         * 调度器析构时调用，此时仿真已经结束，被唤醒的协程会经由协作式取消正常退出
         */
        virtual void release() noexcept = 0;

    private:
        /// 挂起队列的构造点
        ::std::source_location location_{};
    };
}  // namespace verilator_utils

namespace verilator_utils::detail
{
    /**
     * @brief 等待队列的元素类型
     *
     */
    struct wait_queue_element
    {
        /// 等待时间
        ::std::uint64_t target_time;
        /// 协程状态对
        ::verilator_utils::detail::coroutine_pair pair;

        // 按等待时间点进行比较
        friend ::std::strong_ordering operator<=> (const wait_queue_element& self, const wait_queue_element& other) noexcept
        { return self.target_time <=> other.target_time; }
    };

    /// 等待队列类型
    using wait_queue_t = ::std::flat_multiset<::verilator_utils::detail::wait_queue_element, ::std::greater<>>;

    /// 默认事件生成器类型
    using default_event_callback = ::verilator_utils::detail::callback_wrapper<false, bool(void*)>;

    /**
     * @brief 事件队列的元素类型
     *
     */
    struct event_queue_element
    {
        /// 事件回调函数，判断事件是否完成
        ::verilator_utils::detail::default_event_callback event_callback;
        /// 协程状态对
        ::verilator_utils::detail::coroutine_pair pair;

        [[nodiscard]] bool is_ready() { return event_callback(); }
    };

    /// 事件队列类型
    using event_queue_t = ::std::vector<::verilator_utils::detail::event_queue_element>;
    /// 就绪队列类型
    using ready_queue_t = ::std::vector<::verilator_utils::detail::coroutine_pair>;
    /// 挂起项队列类型
    using suspend_entry_queue_t = ::std::flat_set<::verilator_utils::with_suspend_queue*>;
    /// 评估后回调类型
    using eval_end_callback_t = ::std::function<void()>;
    /// 评估后回调队列类型
    using eval_end_callback_queue_t = ::std::vector<eval_end_callback_t>;

    constexpr ::std::array time_unit_table{
        ::std::pair{0,   "s"sv },
        ::std::pair{-3,  "ms"sv},
        ::std::pair{-6,  "us"sv},
        ::std::pair{-9,  "ns"sv},
        ::std::pair{-12, "ps"sv},
        ::std::pair{-15, "fs"sv},
    };

    /**
     * @brief 评估阶段枚举
     *
     */
    enum class eval_stage_enum : ::std::uint8_t
    {
        // 未注明的阶段可进行等待
        // --- 初始化阶段 ---

        /// 尚未开始评估，该阶段不可作为等待目标
        not_begin = 1zu << 0zu,
        /// 初始评估后，该阶段不进行协程调度
        after_initial_eval = 1zu << 1zu,

        // --- 仿真循环阶段 ---

        /// 评估已就绪任务，由于不评估事件队列，因此不可等待
        eval_ready_task = 1zu << 2zu,
        /// 电路评估前
        before_dut_eval = 1zu << 3zu,
        /// 评估电路中，该阶段不进行协程调度
        on_dut_eval = 1zu << 4zu,
        /// 电路评估后
        after_dut_eval = 1zu << 5zu,
        /// 一轮评估完成，该阶段不进行协程调度
        eval_end = 1zu << 6zu
    };

    constexpr ::verilator_utils::detail::eval_stage_enum operator| (::verilator_utils::detail::eval_stage_enum lhs,
                                                                    ::verilator_utils::detail::eval_stage_enum rhs) noexcept
    { return static_cast<::verilator_utils::detail::eval_stage_enum>(::std::to_underlying(lhs) | ::std::to_underlying(rhs)); }

    constexpr ::std::size_t operator& (::verilator_utils::detail::eval_stage_enum lhs,
                                       ::verilator_utils::detail::eval_stage_enum rhs) noexcept
    { return ::std::to_underlying(lhs) & ::std::to_underlying(rhs); }

    /// 不可等待阶段掩码：这些阶段无法作为wait_eval_stage的等待目标
    constexpr auto unwaitable_stage_mask{
        ::verilator_utils::detail::eval_stage_enum::not_begin | ::verilator_utils::detail::eval_stage_enum::after_initial_eval |
        ::verilator_utils::detail::eval_stage_enum::eval_ready_task | ::verilator_utils::detail::eval_stage_enum::on_dut_eval |
        ::verilator_utils::detail::eval_stage_enum::eval_end};
}  // namespace verilator_utils::detail

namespace verilator_utils
{
    /**
     * @brief verilator仿真错误处理方式枚举
     *
     */
    export enum class error_handle_enum : ::std::uint8_t
    {
        /// 向测试框架报告错误并继续仿真
        report,
        /// 向测试框架报告错误并结束仿真
        stop,
        /// 由verilator直接结束仿真，不受测试框架控制
        fatal
    };

    export struct eval_scheduler
    {
        /// 评估阶段枚举
        using eval_stage_enum = ::verilator_utils::detail::eval_stage_enum;
        /// 不可等待阶段掩码
        constexpr static auto unwaitable_stage_mask{::verilator_utils::detail::unwaitable_stage_mask};
        /// verilator仿真错误处理方式枚举
        using error_handle_enum = ::verilator_utils::error_handle_enum;
        /// 仿真错误数上限的最大值
        constexpr static auto max_error_limit{static_cast<unsigned>(::std::numeric_limits<int>::max())};

    private:
        /// 指向VerilatedModel的指针，由dut类型擦除得到
        ::VerilatedModel& dut_;
        /// dut状态计算函数指针类型
        using dut_eval_t = void (*)(::VerilatedModel&);
        /// dut状态计算函数
        dut_eval_t dut_eval_;
        /// 时间精度，单位为飞秒
        ::std::size_t time_precision_fs_;
        /// 每dut时间单位对应的dut时间精度
        double time_precision_per_time_unit;
        /// 每个dut时间精度对应的格式化输出单位的十进制指数，正数表示放大，负数表示缩小
        ::std::int32_t output_unit_per_time_precision_exponent_;
        /// 格式化输出的时间单位后缀
        ::std::string_view output_unit_suffix;

        /// 等待队列
        ::verilator_utils::detail::wait_queue_t wait_queue{};
        /// 事件队列
        ::verilator_utils::detail::event_queue_t event_queue{};
        /// 就绪队列
        ::verilator_utils::detail::ready_queue_t ready_queue{};
        /// 挂起项队列
        ::verilator_utils::detail::suspend_entry_queue_t suspend_entry_queue{};
        /// 评估后回调队列
        ::verilator_utils::detail::eval_end_callback_queue_t eval_end_callback_queue{};
        /// 完成项，用于暂存由子协程链式唤醒并执行完的根协程
        ::verilator_utils::detail::coroutine_pair finish_entry{};

        /// 评估阶段
        eval_stage_enum eval_stage_{eval_stage_enum::not_begin};

        /// 错误处理方式
        error_handle_enum error_handle_;
        /// 错误数上限是否由错误处理方式推导
        bool error_limit_derived{true};

        /**
         * @brief 评估等待队列，推进时间步，将就绪协程放入就绪队列
         *
         */
        void wait_queue_eval() noexcept
        {
            if(!wait_queue.empty())
            {
                auto underlying_vector{::std::move(wait_queue).extract()};
                auto target_time{underlying_vector.back().target_time};
                // 推进时间步
                dut_.contextp()->time(target_time);
                // 将就绪协程放入就绪队列
                while(!underlying_vector.empty())
                {
                    if(auto&& [task_target_time, pair]{underlying_vector.back()}; task_target_time == target_time)
                    {
                        register_ready(pair);
                        underlying_vector.pop_back();
                    }
                    else
                    {
                        break;
                    }
                }
                wait_queue.replace(::std::move(underlying_vector));
            }
        }

        /**
         * @brief 评估事件队列，将就绪协程放入就绪队列
         *
         * @return 是否有协程就绪
         */
        bool event_queue_eval()
        {
            bool any_coroutine_ready{};
            for(auto index{0zu}; index != event_queue.size();)
            {
                if(auto&& ref{event_queue[index]}; ref.is_ready())
                {
                    register_ready(ref.pair);
                    ref = event_queue.back();
                    event_queue.pop_back();
                    any_coroutine_ready = true;
                }
                else
                {
                    ++index;
                }
            }

            return any_coroutine_ready;
        }

        /**
         * @brief 处理完成的根协程，销毁协程并进行异常传播
         *
         * @param pair 协程状态对
         */
        void handle_finish_coroutine(::verilator_utils::detail::coroutine_pair pair)
        {
            // 存在根协程->子协程->根协程的链式唤醒路径
            // 因此总是要清空finish_entry
            finish_entry = {};
            // 利用raii确保在异常时销毁handle
            constexpr static auto deleter{[](const ::std::coroutine_handle<>* handle) static noexcept { handle->destroy(); }};
            const auto [handle, promise]{pair};
            const ::std::unique_ptr<const ::std::coroutine_handle<>, decltype(deleter)> _{&handle};
            promise->rethrow_exception();
        }

        /**
         * @brief 评估就绪队列，然后清理完成项
         *
         */
        void ready_queue_eval()
        {
            auto i{0zu};
            try
            {
                for(; i != ready_queue.size(); ++i)
                {
                    const auto pair{ready_queue[i]};
                    const auto& [handle, promise]{pair};
                    const auto is_root{promise->parent == nullptr};
                    handle.resume();
                    // 总是积极地进行异常传播，避免调度器在错误状态下继续运行导致数据结构损坏
                    if(is_root)
                    {
                        // 协程为根协程时执行销毁和异常传播
                        if(handle.done()) { handle_finish_coroutine(pair); }
                    }
                    // 若子协程的执行导致根协程完成，也对根协程进行销毁和异常传播
                    else if(finish_entry != nullptr) { handle_finish_coroutine(finish_entry); }
                }
            }
            catch(...)
            {
                const auto begin{ready_queue.begin()};
                ready_queue.erase(begin, begin + static_cast<::std::ptrdiff_t>(i) + 1);
                throw;
            }
            ready_queue.clear();
        }

        /**
         * @brief 评估回调队列
         *
         */
        void eval_end_callback_queue_eval()
        {
            for(auto&& callback: eval_end_callback_queue) { callback(); }
        }

        /**
         * @brief 判断一个挂起条目是否非空
         *
         * @param suspend 挂起条目
         * @return 条目是否非空
         */
        static bool suspend_entry_not_empty(const ::verilator_utils::with_suspend_queue* suspend) noexcept
        { return !suspend->dump_empty(); }

        /**
         * @brief 报告调度器退出时仍存在的挂起条目
         *
         * 挂起条目非空说明存在无法被调度器推进的协程，即死锁。
         * 对每个非空条目调用dump获取挂起队列类型、构造点和挂起协程状态对并输出协程栈回溯；
         * dump的entries为空时说明该条目不支持导出挂起协程状态
         */
        void report_suspend_deadlock() const
        {
            const auto use_color{::verilator_utils::detail::should_colorize_assertion_message()};
            using namespace ::verilator_utils::detail::assertion_color;
            ::std::string message{::std::format("检测到死锁：调度器{}退出时仍有{}个挂起条目\n{}"sv,
                                                static_cast<const void*>(this),
                                                suspend_entry_count(),
                                                use_color ? reset : none)};
            for(const auto* suspend: suspend_entry_queue | ::std::views::filter(suspend_entry_not_empty))
            {
                const auto* const address{static_cast<const void*>(suspend)};
                const auto&& [type, location, entries]{suspend->dump()};
                message += ::std::format("挂起条目{}{}：\n"sv, type.empty() ? ""sv : type + ' ', address);
                // 挂起队列在构造时默认捕获构造点，因此位置总是可用
                message += ::verilator_utils::detail::format_source_location(location, use_color) + '\n';
                message += entries.empty()
                               ? "dump功能不可用\n"sv
                               : ::std::views::enumerate(entries) | ::std::views::transform([use_color](const auto& tuple) {
                                     const auto& [i, pair]{tuple};
                                     const ::verilator_utils::coroutine_stacktrace trace{pair};
                                     return ::std::format("协程{}: {:{}}\n"sv, i + 1, trace, use_color);
                                 }) | ::std::views::join |
                                     ::std::ranges::to<::std::string>();
            }
            message += ::verilator_utils::detail::generate_assertion_trace().to_string(use_color);
            throw ::std::runtime_error{message};
        }

        /**
         * @brief 设置仿真是否结束
         *
         * @param is_finish 仿真是否结束
         */
        void finish(bool is_finish) noexcept { dut_.contextp()->gotFinish(is_finish); }

        /**
         * @brief 设置仿真是否出错
         *
         * @param is_error 仿真是否出错
         */
        void error(bool is_error) noexcept { dut_.contextp()->gotError(is_error); }

    public:
        /**
         * @brief 构造调度器对象
         *
         * @param dut 待测模型对象引用
         * @param dut_eval 回调函数，实现dut状态计算
         * @param error_handle verilator仿真错误处理方式，默认为报告并继续
         * @param error_limit 仿真错误数上限，0表示根据error_handle推导
         * @note 调度器会缓存time precision和time unit，因此在构造时需要确保二者已经设置
         * @throws 时间单位或时间精度超出Verilator支持范围时抛出断言失败异常
         */
        explicit eval_scheduler(::VerilatedModel& dut,
                                dut_eval_t dut_eval,
                                error_handle_enum error_handle = error_handle_enum::report,
                                unsigned error_limit = 0) : dut_{dut}, dut_eval_{dut_eval}, error_handle_{error_handle}
        {
            // NOLINTBEGIN(cppcoreguidelines-prefer-member-initializer)
            auto& context{*dut.contextp()};
            context.fatalOnError(error_handle == error_handle_enum::fatal);

            const auto time_precision{context.timeprecision()};
            const auto time_unit{context.timeunit()};
            // VerilatedContext不校验时间单位与时间精度，越界值会导致时间精度为0或下方单位表匹配失败，因此在此提前检查
            // Verilator支持的时间范围为1s(指数0)到1fs(指数-15)
            constexpr static auto max_time_exponent{0};
            constexpr static auto min_time_exponent{-15};
            ::verilator_utils::check{}(time_unit >= min_time_exponent && time_unit <= max_time_exponent,
                                       "时间单位10^{}超出Verilator支持的范围[1fs, 1s]"sv,
                                       time_unit);
            ::verilator_utils::check{}(time_precision >= min_time_exponent && time_precision <= max_time_exponent,
                                       "时间精度10^{}超出Verilator支持的范围[1fs, 1s]"sv,
                                       time_precision);
            time_precision_fs_ = static_cast<::std::uint64_t>(::std::pow(10, 15 + time_precision));
            time_precision_per_time_unit = ::std::pow(10, time_unit - time_precision);
            set_error_limit(error_limit);
            for(const auto& [unit_exponent, unit_suffix]: ::verilator_utils::detail::time_unit_table)
            {
                if(time_unit >= unit_exponent)
                {
                    // 输出单位与时间精度都是10的幂，用十进制指数差记录换算关系，避免浮点误差
                    output_unit_per_time_precision_exponent_ = time_precision - unit_exponent;
                    output_unit_suffix = unit_suffix;
                    return;
                }
            }
            ::std::unreachable();  // 时间单位已由上方断言限定在单位表覆盖范围内
            // NOLINTEND(cppcoreguidelines-prefer-member-initializer)
        }

        /**
         * @brief 构造调度器对象
         *
         * @tparam dut_t 待测模型类型，必须派生自VerilatedModel
         * @param dut 指向待测模型对象的指针
         * @param error_handle verilator仿真错误处理方式，默认为报告并继续
         * @param error_limit 仿真错误数上限，0表示根据error_handle推导
         * @note 调度器会缓存time precision和time unit，因此在构造时需要确保二者已经设置
         * @throws 时间单位或时间精度超出Verilator支持范围时抛出断言失败异常
         */
        template <::std::derived_from<::VerilatedModel> dut_t>
        explicit eval_scheduler(dut_t& dut,
                                error_handle_enum error_handle = error_handle_enum::report,
                                unsigned error_limit = 0) :
            eval_scheduler{dut, [](::VerilatedModel& dut) { static_cast<dut_t&>(dut).eval(); }, error_handle, error_limit}
        {
        }

        eval_scheduler(const eval_scheduler&) = delete;
        eval_scheduler& operator= (const eval_scheduler&) = delete;
        // 任务会持有调度器指针，移动调度器会导致指针失效
        eval_scheduler(eval_scheduler&&) noexcept = delete;
        eval_scheduler& operator= (eval_scheduler&&) noexcept = delete;

        /**
         * @brief 检查直接由调度器管理的队列是否为空
         *
         * 不考虑在调度器外挂起的协程
         * @return 队列是否为空
         */
        [[nodiscard]] bool empty() const noexcept { return wait_queue.empty() && event_queue.empty() && ready_queue.empty(); }

        /**
         * @brief 获取挂起项队列中的非空挂起条目数
         *
         * 挂起条目由同步体在第一个协程挂起时注册，在调度器析构时移除；
         * 队列为空的条目不计入结果，避免把未注销的空队列当作死锁
         * @return 非空挂起条目数
         */
        [[nodiscard]] ::std::size_t suspend_entry_count() const noexcept
        { return ::std::ranges::count_if(suspend_entry_queue, suspend_entry_not_empty); }

        /**
         * @brief 检查仿真是否结束
         *
         * @return 仿真是否结束
         */
        [[nodiscard]] bool is_finish() const noexcept { return dut_.contextp()->gotFinish(); }

        /**
         * @brief 检查仿真是否存在错误
         *
         * @return 仿真是否存在错误
         */
        [[nodiscard]] bool is_error() const noexcept { return dut_.contextp()->gotError(); }

        /**
         * @brief 标记仿真结束
         *
         */
        void finish() noexcept { finish(true); }

        /**
         * @brief 标记仿真中出现错误
         *
         */
        void error() noexcept { error(true); }

        /**
         * @brief 仿真结束时抛出eval_finish_exception异常
         *
         * @throw eval_finish_exception 若仿真已结束，抛出异常以实现协作式取消
         */
        void throw_if_finish() const
        {
            if(is_finish()) { throw ::verilator_utils::eval_finish_exception{}; }
        }

        /**
         * @brief 获取待测模型对象的引用
         *
         * @tparam dut_t 待测模型类型，必须派生自VerilatedModel
         * @return 待测模型对象的引用
         */
        template <::std::derived_from<::VerilatedModel> dut_t = ::VerilatedModel>
        dut_t& dut() const noexcept
        { return *static_cast<dut_t*>(dut_); }

        /**
         * @brief 获取当前时间，单位为dut时间精度
         *
         * @return 当前时间
         */
        [[nodiscard]] ::std::uint64_t time_in_time_precision() const noexcept { return dut_.contextp()->time(); }

        /**
         * @brief 获取当前时间，单位为dut时间单位
         *
         * @return 当前时间
         */
        [[nodiscard]] double time_in_time_unit() const noexcept
        { return static_cast<double>(time_in_time_precision()) / time_precision_per_time_unit; }

        /**
         * @brief 获取dut时间精度，单位为飞秒
         *
         * @return dut时间精度
         */
        [[nodiscard]] ::std::uint64_t time_precision_fs() const noexcept { return time_precision_fs_; }

        /**
         * @brief 获取当前时间，已根据时间单位转换为字符串格式并添加时间单位后缀
         *
         * 时间精度与输出单位都是10的幂，换算只使用整数运算按十进制位移完成，避免浮点误差；
         * 不足输出单位的部分以小数输出，是输出单位整数倍时不输出小数部分
         * @return 当前时间的字符串表示
         */
        [[nodiscard]] ::std::string time_in_string() const
        {
            const auto current_time{time_in_time_precision()};
            const auto decimal_exponent{output_unit_per_time_precision_exponent_};
            if(decimal_exponent >= 0)
            {
                // 每个时间精度是输出单位的10^decimal_exponent倍，直接补零，避免乘法溢出
                return ::std::format("{}{}{}"sv, current_time, ::std::string(decimal_exponent, '0'), output_unit_suffix);
            }

            // 每个时间精度是输出单位的10^-fractional_digits，整除结果即整数部分，余数即小数部分
            const auto fractional_digits{static_cast<::std::size_t>(-decimal_exponent)};
            // 快速幂计算10^fractional_digits；fractional_digits不超过15，中间结果不会溢出
            ::std::uint64_t divisor{1};
            for(auto exponent{fractional_digits}, factor{10zu}; exponent != 0; exponent >>= 1zu)
            {
                if((exponent & 1zu) != 0) { divisor *= factor; }
                factor *= factor;
            }

            const auto integer_part{current_time / divisor};
            const auto remainder{current_time % divisor};
            if(remainder == 0) { return ::std::format("{}{}"sv, integer_part, output_unit_suffix); }

            // 将余数补齐到fractional_digits位，并去掉末尾多余的0
            auto fraction{::std::format("{:0{}}"sv, remainder, fractional_digits)};
            while(fraction.back() == '0') { fraction.pop_back(); }
            return ::std::format("{}.{}{}"sv, integer_part, fraction, output_unit_suffix);
        }

        /**
         * @brief 析构调度器对象
         *
         */
        ~eval_scheduler() noexcept
        {
            finish();

            for(const auto& [_, pair]: wait_queue) { register_ready(pair); }
            wait_queue.clear();

            for(const auto& [_, pair]: event_queue) { register_ready(pair); }
            event_queue.clear();

            // 在恢复协程执行前先清理挂起项队列
            // 回收后，同步体上不再存在挂起的任务，可以安全地析构同步体
            for(auto* entry: suspend_entry_queue) { entry->release(); }
            suspend_entry_queue.clear();

            // 仿真已结束，被唤醒的协程都会经由协作式取消正常退出，异常不可能从析构函数中传播
            ready_queue_eval();
        }

        /**
         * @brief 获取调度器当前评估阶段
         *
         * @return eval_stage_enum 评估阶段枚举
         */
        [[nodiscard]] eval_stage_enum eval_stage() const noexcept { return eval_stage_; }

        /**
         * @brief 获取verilator仿真错误处理方式
         *
         * @return 错误处理方式
         */
        [[nodiscard]] error_handle_enum error_handle() const noexcept { return error_handle_; }

        /**
         * @brief 设置verilator仿真错误处理方式
         *
         * @param error_handle 错误处理方式
         */
        void set_error_handle(error_handle_enum error_handle) noexcept
        {
            error_handle_ = error_handle;
            auto& context{*dut_.contextp()};
            context.fatalOnError(error_handle == error_handle_enum::fatal);
            if(error_limit_derived)
            {
                context.errorLimit(error_handle == error_handle_enum::fatal ? 1 : static_cast<int>(max_error_limit));
            }
        }

        /**
         * @brief 获取当前上下文的仿真错误数上限
         *
         * @return 仿真错误数上限
         */
        [[nodiscard]] unsigned error_limit() const noexcept { return static_cast<unsigned>(dut_.contextp()->errorLimit()); }

        /**
         * @brief 设置当前上下文的仿真错误数上限
         *
         * @param error_limit 仿真错误数上限，0表示根据error_handle推导
         * @note 传入的值超过max_error_limit时抛出断言失败异常
         */
        void set_error_limit(unsigned error_limit)
        {
            ::verilator_utils::check{}(error_limit <= max_error_limit, "非法的仿真错误数上限{}"sv, error_limit);
            error_limit_derived = error_limit == 0;
            unsigned resolved_limit{};
            if(error_limit_derived) { resolved_limit = error_handle_ == error_handle_enum::fatal ? 1u : max_error_limit; }
            else
            {
                resolved_limit = error_limit;
            }
            dut_.contextp()->errorLimit(static_cast<int>(resolved_limit));
        }

        /**
         * @brief 执行一轮评估
         *
         */
        void loop_once()
        {
            using enum eval_stage_enum;

            eval_stage_ = eval_ready_task;
            // 执行已就绪协程
            ready_queue_eval();

            // 推进时间步，执行新的就绪协程
            eval_stage_ = before_dut_eval;
            wait_queue_eval();
            ready_queue_eval();
            // 循环评估事件队列和就绪队列，直到收敛
            while(event_queue_eval()) { ready_queue_eval(); }

            // 评估电路，该步骤只评估verilator模型，不进行协程调度
            eval_stage_ = on_dut_eval;
            const auto old_error_count{dut_.contextp()->errorCount()};
            dut_eval_(dut_);
            if(const auto error_count{dut_.contextp()->errorCount()}; old_error_count < error_count) [[unlikely]]
            {
                switch(error_handle_)
                {
                    case error_handle_enum::report:
                    {
                        // 此处的栈回溯对调试无用，临时禁用栈回溯
                        struct guard_t  // NOLINT(cppcoreguidelines-special-member-functions)
                        {
                            bool stacktrace{::std::exchange(::verilator_utils::detail::assertion_config_t::stacktrace, false)};

                            ~guard_t() { ::verilator_utils::detail::assertion_config_t::stacktrace = stacktrace; }
                        } const guard;

                        ::verilator_utils::no_fatal_check{}(false,
                                                            "{}时仿真模型内出现{}条错误"sv,
                                                            time_in_string(),
                                                            error_count - old_error_count);
                        break;
                    }
                    case error_handle_enum::stop:
                        error();
                        finish();
                        break;
                    // fatal模式由verilator模型处理错误
                    case error_handle_enum::fatal: break;
                    default: ::std::unreachable();
                }
            }
            if(is_error()) [[unlikely]] { ::verilator_utils::check{}(false, "{}时因仿真模型内错误停止仿真"sv, time_in_string()); }

            // 循环评估事件队列和就绪队列，直到收敛
            eval_stage_ = after_dut_eval;
            while(event_queue_eval()) { ready_queue_eval(); }

            // 结束一轮评估
            eval_stage_ = eval_end;
            eval_end_callback_queue_eval();
        }

        /**
         * @brief 循环直到调度器为空或仿真结束
         *
         * 退出时若仍有挂起条目，说明存在无法被推进的协程，输出死锁诊断信息
         */
        void loop_until_finish()
        {
            while(!empty() && !is_finish()) { loop_once(); }
            // 队列已空但仍有非空挂起条目时，调度器无法再推进任何协程，说明存在死锁
            if(suspend_entry_count() != 0) { report_suspend_deadlock(); }
        }

        /**
         * @brief 循环直到就绪队列为空，用于完成信号初始化
         *
         * @note 用于在仿真开始时给信号设置初始值，只应该执行一次
         */
        void initial_eval()
        {
            using enum eval_stage_enum;
            ::verilator_utils::check{}(eval_stage_ <= after_initial_eval, "已进入仿真循环阶段，不能执行初始化"sv);
            ::verilator_utils::check{}(eval_stage_ == not_begin, "已执行过initial_eval，不应再次执行"sv);
            ready_queue_eval();
            eval_stage_ = after_initial_eval;
        }

        /**
         * @brief 向事件队列中注册事件
         *
         * @param callback 事件回调函数
         * @param pair 协程状态对
         */
        void register_event(::verilator_utils::detail::default_event_callback callback,
                            ::verilator_utils::detail::coroutine_pair pair)
        { event_queue.emplace_back(callback, pair); }

        /**
         * @brief 将等待时间舍入到时间精度
         *
         * @note 不支持delta延迟，等待时间不能为0
         * @note 等待时间不是时间精度的整数倍时按roundToEven向时间精度舍入，并通过warn报告
         * @param time_to_wait 等待时间，单位为飞秒，不能为0
         * @param pair 协程状态对，用于协程栈回溯
         * @return 舍入后的等待时间
         */
        [[nodiscard]] ::std::uint64_t round_to_time_precision(::verilator_utils::femtosecond_t time_to_wait,
                                                              ::verilator_utils::detail::coroutine_pair pair) const
        {
            ::verilator_utils::check{}(time_to_wait != 0_fs, "不支持delta延迟，等待时间不能为0"sv);
            const auto precision_fs{time_precision_fs_};
            const auto quotient{time_to_wait.rep / precision_fs};
            const auto remainder{time_to_wait.rep % precision_fs};
            auto time_to_wait_in_time_precision{quotient};
            if(remainder != 0)
            {
                // roundToEven：余数大于半个时间精度时进位，等于半个时间精度时向偶数舍入
                const auto doubled_remainder{remainder * 2};
                if(doubled_remainder > precision_fs || (doubled_remainder == precision_fs && quotient % 2 != 0))
                {
                    ++time_to_wait_in_time_precision;
                }
                // 关闭栈回溯时既不构造协程栈回溯，也不把它附加到警告消息中
                ::std::string coroutine_trace{};
                if(::verilator_utils::detail::assertion_config_t::stacktrace)
                {
                    coroutine_trace = ::std::format("\n{:{}}"sv,
                                                    ::verilator_utils::coroutine_stacktrace{pair},
                                                    ::verilator_utils::detail::should_colorize_assertion_message());
                }
                ::verilator_utils::warn{}(false,
                                          "等待时长{}fs不是时间精度{}fs的整数倍，已按roundToEven舍入为{}个时间精度{}"sv,
                                          time_to_wait.rep,
                                          precision_fs,
                                          time_to_wait_in_time_precision,
                                          coroutine_trace);
            }
            ::verilator_utils::check{}(time_to_wait_in_time_precision != 0, "等待时长过小，舍入为0"sv);
            return time_to_wait_in_time_precision;
        }

        /**
         * @brief 向等待队列中注册等待时间
         *
         * @note 不支持delta延迟，等待时间不能为0
         * @param time_to_wait 等待时间，单位为时间精度，不能为0
         * @param pair 协程状态对
         */
        void register_wait(::std::uint64_t time_to_wait, ::verilator_utils::detail::coroutine_pair pair)
        {
            ::verilator_utils::check{}(time_to_wait != 0, "不支持delta延迟，等待时间不能为0"sv);
            const auto current_time{dut_.contextp()->time()};
            const auto target_time{time_to_wait + current_time};
            ::verilator_utils::check{}(target_time > current_time, "Verilator仿真计时器溢出"sv);
            wait_queue.emplace(target_time, pair);
        }

        /**
         * @brief 向等待队列中注册等待时间
         *
         * @note 不支持delta延迟，等待时间不能为0
         * @note 等待时间不是时间精度的整数倍时按roundToEven向时间精度舍入，并通过warn报告
         * @param time_to_wait 等待时间，单位为飞秒，不能为0
         * @param pair 协程状态对
         */
        void register_wait(::verilator_utils::femtosecond_t time_to_wait, ::verilator_utils::detail::coroutine_pair pair)
        { register_wait(round_to_time_precision(time_to_wait, pair), pair); }

        /**
         * @brief 向就绪队列中注册协程
         *
         * @param pair 协程状态对
         */
        void register_ready(::verilator_utils::detail::coroutine_pair pair) noexcept
        {
            try
            {
                ready_queue.emplace_back(pair);
            }
            catch(...)
            {
                ::std::unreachable();
            }
        }

        /**
         * @brief 向完成项中注册协程
         *
         * @param pair 协程状态对
         * @note 只能注册根协程
         */
        void register_finish(::verilator_utils::detail::coroutine_pair pair) noexcept
        {
            ::verilator_utils::check{}(::std::nothrow, pair.promise->parent == nullptr, "完成项对只能注册根协程"sv);
            ::verilator_utils::check{}(::std::nothrow, ::std::exchange(finish_entry, pair) == nullptr, "完成项不为空"sv);
        }

        /**
         * @brief 向挂起项队列中注册协程
         *
         * @param entry 带有挂起队列的对象
         */
        void register_suspend_entry(::verilator_utils::with_suspend_queue& entry)
        { suspend_entry_queue.emplace(::std::addressof(entry)); }

        /**
         * @brief 从挂起项队列中移除协程
         *
         * 若entry不存在则不执行任何动作，析构函数总可以调用该函数而无需检查调度器是否已经清理了挂起项队列
         * @param entry 带有挂起队列的对象
         */
        void remove_suspend_entry(::verilator_utils::with_suspend_queue& entry) noexcept
        { suspend_entry_queue.erase(::std::addressof(entry)); }

        /**
         * @brief 注册评估后回调函数，比协程回调高效
         *
         * @note 每轮评估后都会调用，适用于长生命周期的回调任务
         * @param callback 回调函数，内部不得调用register_eval_end_callback
         */
        void register_eval_end_callback(::verilator_utils::detail::eval_end_callback_t callback)
        { eval_end_callback_queue.emplace_back(::std::move(callback)); }

        /**
         * @brief 向调度器中添加任务
         *
         * @param task 要添加的任务
         * @note 任务绑定的调度器必须为空或与当前调度器相同
         * @note 任务必须尚未开始执行
         * @note 普通任务不能已绑定父任务；异步任务在注册前绑定父任务，属于合法的注册路径
         */
        void add_task(::verilator_utils::task<void> task)
        {
            auto& promise{task.promise()};
            ::verilator_utils::check{}(promise.status == ::verilator_utils::task<void>::status_enum::initial_suspend,
                                       "该任务已开始执行，不能添加到调度器"sv);
            ::verilator_utils::check{}(promise.is_async || promise.parent == nullptr,
                                       "该任务已经绑定到父任务，不能添加到调度器"sv);
            // 任务要么尚未绑定调度器，要么已经绑定到当前调度器
            ::verilator_utils::check{}(promise.scheduler == nullptr || promise.scheduler == this,
                                       "任务的调度器({})与目标调度器({})不同"sv,
                                       static_cast<const void*>(promise.scheduler),
                                       static_cast<const void*>(this));
            promise.scheduler = this;
            register_ready(task.detach());
        }
    };

    namespace detail
    {
        void resume_coroutine(::verilator_utils::detail::promise_base& promise)
        {
            using enum ::verilator_utils::detail::status_enum;
            // 不允许未绑定调度器的任务
            // NOLINTNEXTLINE(clang-analyzer-core.UndefinedBinaryOperatorResult)
            if(promise.scheduler == nullptr) [[unlikely]] { ::std::unreachable(); }
            // 协作式取消的优先级更高
            promise.scheduler->throw_if_finish();
            // 检查是否需要取消
            // NOLINTNEXTLINE(clang-analyzer-core.UndefinedBinaryOperatorResult)
            if(promise.status == cancel_requested) { throw ::verilator_utils::task_cancel_exception{}; }
            promise.status = running;
        }

        /**
         * @brief 在恢复父任务执行前检查子任务的状态
         *
         * 会处理aborted和canceled状态，finished状态由await_resume根据需求处理
         * @param sub_pair 子协程状态对
         */
        void check_before_parent_resume(::verilator_utils::detail::promise_base* parent_promise,
                                        ::verilator_utils::detail::coroutine_pair sub_pair)
        {
            ::verilator_utils::check{}(sub_pair.handle.done(), "子任务尚未完成"sv);
            if(sub_pair.promise->with_unhandled_exception())
            {
                parent_promise->stacktrace = ::std::move(sub_pair.promise->stacktrace);  // 传播栈回溯条目
                parent_promise->stacktrace_exception = sub_pair.promise->exception;      // 传播异常指针
                sub_pair.promise->rethrow_exception();                                   // 处理aborted
            }
            if(sub_pair.promise->status == ::verilator_utils::detail::status_enum::canceled)
            {
                throw ::verilator_utils::subtask_cancel_exception{};  // 处理canceled
            }
        }
    }  // namespace detail

    template <typename awaiter_t>
    auto ::verilator_utils::detail::awaiter_wrapper<awaiter_t>::await_resume() -> decltype(auto)
    {
        this->promise().suspend_location = {};
        ::verilator_utils::detail::resume_coroutine(this->promise());
        return awaiter.await_resume();
    }

    void ::verilator_utils::detail::promise_base::initial_awaiter::await_resume()
    { ::verilator_utils::detail::resume_coroutine(promise); }

    auto ::verilator_utils::detail::promise_base::final_awaiter::await_suspend(::std::coroutine_handle<> handle) const noexcept
        -> ::std::coroutine_handle<>
    {
        if(promise.with_unhandled_exception())
        {
            promise.status = status_enum::aborted;
            try
            {
                promise.rethrow_exception();
            }
            catch(const ::verilator_utils::detail::internal_task_cancel_exception&)
            {
                promise.status = status_enum::canceled;
                // 内部异常不再继续传播
                promise.exception = nullptr;
            }
            catch(const ::verilator_utils::coroutine_exception&)  // NOLINT(bugprone-empty-catch)
            {
                // 已经加入协程栈回溯信息，不进行处理
            }
            catch(const ::verilator_utils::eval_timeout_exception&)  // NOLINT(bugprone-empty-catch)
            {
                // 仿真超时异常按原样传播到调度器外，不附加协程栈回溯信息
            }
            catch(...)
            {
                // 栈回溯条目缺失或与当前异常不对应，在当前协程重新捕获
                if(::verilator_utils::detail::assertion_config_t::stacktrace && promise.stacktrace.empty())
                {
                    promise.stacktrace = ::verilator_utils::coroutine_stacktrace{
                        ::std::nothrow,
                        {handle, &promise}
                    };
                }
                // 回溯到根协程时尝试注入协程栈回溯信息
                if(promise.parent == nullptr)
                {
                    promise.exception = ::std::make_exception_ptr(
                        ::verilator_utils::coroutine_exception{promise.exception, ::std::move(promise.stacktrace)});
                }
            }
        }
        else
        {
            promise.status = status_enum::finished;
        }
        // 无父协程则不进行回溯
        if(promise.parent == nullptr)
        {
            promise.scheduler->register_finish({handle, &promise});
            return ::std::noop_coroutine();
        }
        // 异步协程不进行回溯
        if(promise.is_async) { return ::std::noop_coroutine(); }
        // 父协程为非根协程直接回溯
        return promise.parent.handle;
    }

    template <typename promise_type>
    auto ::verilator_utils::detail::subtask_awaiter<promise_type>::await_resume() -> return_type
    {
        ::verilator_utils::detail::check_before_parent_resume(promise, subhandle);
        return subhandle.promise().result();  // 处理finished
    }
}  // namespace verilator_utils

export namespace std
{
    template <>
    struct formatter<::verilator_utils::eval_scheduler::eval_stage_enum>
    {
        constexpr static auto parse(::std::format_parse_context& ctx)
        {
            return ::verilator_utils::detail::format_string::parse_no_flags(
                ctx,
                "无效的verilator_utils::eval_scheduler::eval_stage_enum格式符"sv);
        }

        constexpr static ::std::array table{"not_begin"sv,
                                            "after_initial_eval"sv,
                                            "eval_ready_task"sv,
                                            "before_dut_eval"sv,
                                            "on_dut_eval"sv,
                                            "after_dut_eval"sv,
                                            "eval_end"sv};

        template <typename iter_t>
        static auto format(::verilator_utils::eval_scheduler::eval_stage_enum value,
                           ::std::basic_format_context<iter_t, char>& ctx)
        { return ::std::ranges::copy(table[::std::countr_zero(::std::to_underlying(value))], ctx.out()).out; }
    };
}  // namespace std
