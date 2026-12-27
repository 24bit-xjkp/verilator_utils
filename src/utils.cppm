module;
#if _WIN32
    #include <wincon.h>
#endif
export module verilator_utils:utils;
import :verilator;
import :internal;
import :assert;

namespace
{
    using namespace ::std::string_view_literals;
}

export namespace verilator_utils
{
    /**
     * @brief Verilator 时间单位枚举类
     *
     * 枚举值为时间单位相对秒的十进制指数的绝对值，例如ns表示10^-9秒
     * @note Verilator支持1s(10^0秒)到1fs(10^-15秒)之间的全部时间单位，本枚举只列出其中常用的取值
     */
    enum class verilator_time_unit : ::std::uint8_t
    {
        /// 秒
        s = 0,
        /// 毫秒
        ms = 3,
        /// 微秒
        us = 6,
        /// 100纳秒
        ns_100 = 7,
        /// 10纳秒
        ns_10 = 8,
        /// 纳秒
        ns = 9,
        /// 100皮秒
        ps_100 = 10,
        /// 10皮秒
        ps_10 = 11,
        /// 皮秒
        ps = 12,
        /// 100飞秒
        fs_100 = 13,
        /// 10飞秒
        fs_10 = 14,
        /// 飞秒
        fs = 15,
    };

    /**
     * @brief 飞秒时间类型
     *
     */
    struct femtosecond_t
    {
    private:
        constexpr static auto max{::std::numeric_limits<::std::uint64_t>::max()};

        /**
         * @brief 检查乘法是否发生溢出
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return 乘法结果
         * @throws 溢出时抛出断言失败异常
         */
        constexpr static ::std::uint64_t check_mul_overflow(::std::uint64_t lhs, ::std::uint64_t rhs)
        {
            ::verilator_utils::check{}(lhs == 0 || rhs <= max / lhs, "发生上溢"sv);
            return lhs * rhs;
        }

        /**
         * @brief 将浮点数舍入到最近整数
         *
         * @param value 浮点输入，应当不小于0
         * @return 舍入结果
         */
        constexpr static ::std::uint64_t round(double value) noexcept
        {
            if consteval
            {
                return static_cast<::std::uint64_t>(value + .5);  // NOLINT(bugprone-incorrect-roundings)
            }
            else
            {
                return static_cast<::std::uint64_t>(::std::round(value));
            }
        }

        /**
         * @brief 检查乘法是否发生溢出
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @throws 溢出时抛出断言失败异常
         */
        constexpr static ::std::uint64_t check_mul_overflow(::std::uint64_t lhs, double rhs)
        {
            const auto result{static_cast<double>(lhs) * rhs};
            ::verilator_utils::check{}(result < static_cast<double>(max), "发生上溢"sv);
            return round(result);
        }

    public:
        /// 飞秒数
        ::std::uint64_t rep{};

        /**
         * @brief 构造一个飞秒时间对象
         *
         * @param rep 飞秒数
         */
        constexpr explicit femtosecond_t(::std::uint64_t rep) noexcept : rep{rep} {}

        /**
         * @brief 构造一个飞秒时间对象
         *
         * @param rep 飞秒数
         */
        constexpr explicit femtosecond_t(double rep)
        {
            ::verilator_utils::check{}(rep >= 0., "发生下溢"sv);
            ::verilator_utils::check{}(rep < static_cast<double>(max), "发生上溢"sv);
            // NOLINTNEXTLINE(cppcoreguidelines-prefer-member-initializer)
            this->rep = round(rep);
        }

        /**
         * @brief 类型转换运算符，将飞秒时间对象转换为std::uint64_t
         *
         * @return std::uint64_t 飞秒数
         */
        constexpr explicit operator ::std::uint64_t () const noexcept { return rep; }

        /**
         * @brief 加法运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 加法结果
         */
        constexpr friend femtosecond_t operator+ (femtosecond_t lhs, femtosecond_t rhs)
        {
            auto rep{lhs.rep + rhs.rep};
            ::verilator_utils::check{}(rep >= lhs.rep, "发生上溢"sv);
            return femtosecond_t{rep};
        }

        /**
         * @brief 减法运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 减法结果
         */
        constexpr friend femtosecond_t operator- (femtosecond_t lhs, femtosecond_t rhs)
        {
            auto rep{lhs.rep - rhs.rep};
            ::verilator_utils::check{}(rep <= lhs.rep, "发生下溢"sv);
            return femtosecond_t{rep};
        }

        /**
         * @brief 数乘运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 乘法结果
         */
        constexpr friend femtosecond_t operator* (femtosecond_t lhs, ::std::uint64_t rhs)
        { return femtosecond_t{check_mul_overflow(lhs.rep, rhs)}; }

        /**
         * @brief 数乘运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 乘法结果
         */
        constexpr friend femtosecond_t operator* (femtosecond_t lhs, double rhs)
        {
            ::verilator_utils::check{}(rhs >= 0, "非法乘数: {}"sv, rhs);
            return femtosecond_t{check_mul_overflow(lhs.rep, rhs)};
        }

        /**
         * @brief 数除运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 除法结果
         */
        constexpr friend femtosecond_t operator/ (femtosecond_t lhs, ::std::uint64_t rhs)
        {
            ::verilator_utils::check{}(rhs != 0, "发生除0"sv);
            return femtosecond_t{lhs.rep / rhs};
        }

        /**
         * @brief 数除运算
         *
         * @param lhs 左操作数
         * @param rhs 右操作数
         * @return femtosecond_t 除法结果
         */
        constexpr friend femtosecond_t operator/ (femtosecond_t lhs, double rhs)
        {
            ::verilator_utils::check{}(rhs > 0., "非法除数: {}"sv, rhs);
            const auto rep{static_cast<double>(lhs.rep) / rhs};
            // static_cast<double>(max)为max + 1
            ::verilator_utils::check{}(rep < static_cast<double>(max), "发生上溢"sv);
            return femtosecond_t{round(rep)};
        }

        // 模块、隐藏友元函数和=default一起会导致GCC ICE，参见https://gcc.gnu.org/bugzilla/show_bug.cgi?id=126223

        constexpr friend ::std::strong_ordering operator<=> (femtosecond_t lhs, femtosecond_t rhs) noexcept
        { return lhs.rep <=> rhs.rep; }

        constexpr friend bool operator== (femtosecond_t lhs, femtosecond_t rhs) noexcept { return lhs.rep == rhs.rep; }
    };
}  // namespace verilator_utils

export namespace verilator_utils::inline literals
{
    /**
     * @brief 飞秒时间字面值运算符
     *
     * @param rep 飞秒数
     * @return femtosecond_t 对应的飞秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_fs (unsigned long long rep) noexcept
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)}; }

    /**
     * @brief 飞秒时间字面值运算符
     *
     * @param rep 飞秒数
     * @return femtosecond_t 对应的飞秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_fs (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep)}; }

    /**
     * @brief 皮秒时间字面值运算符
     *
     * @param rep 皮秒数
     * @return femtosecond_t 对应的皮秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ps (unsigned long long rep)
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)} * 1'000zu; }

    /**
     * @brief 皮秒时间字面值运算符
     *
     * @param rep 皮秒数
     * @return femtosecond_t 对应的皮秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ps (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep * 1e3)}; }

    /**
     * @brief 纳秒时间字面值运算符
     *
     * @param rep 纳秒数
     * @return femtosecond_t 对应的纳秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ns (unsigned long long rep)
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)} * 1'000'000zu; }

    /**
     * @brief 纳秒时间字面值运算符
     *
     * @param rep 纳秒数
     * @return femtosecond_t 对应的纳秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ns (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep * 1e6)}; }

    /**
     * @brief 微秒时间字面值运算符
     *
     * @param rep 微秒数
     * @return femtosecond_t 对应的微秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_us (unsigned long long rep)
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)} * 1'000'000'000zu; }

    /**
     * @brief 微秒时间字面值运算符
     *
     * @param rep 微秒数
     * @return femtosecond_t 对应的微秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_us (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep * 1e9)}; }

    /**
     * @brief 毫秒时间字面值运算符
     *
     * @param rep 毫秒数
     * @return femtosecond_t 对应的毫秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ms (unsigned long long rep)
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)} * 1'000'000'000'000zu; }

    /**
     * @brief 毫秒时间字面值运算符
     *
     * @param rep 毫秒数
     * @return femtosecond_t 对应的毫秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_ms (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep * 1e12)}; }

    /**
     * @brief 秒时间字面值运算符
     *
     * @param rep 秒数
     * @return femtosecond_t 对应的秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_s (unsigned long long rep)
    { return ::verilator_utils::femtosecond_t{static_cast<::std::uint64_t>(rep)} * 1'000'000'000'000'000zu; }

    /**
     * @brief 秒时间字面值运算符
     *
     * @param rep 秒数
     * @return femtosecond_t 对应的秒时间类型
     */
    consteval ::verilator_utils::femtosecond_t operator""_s (long double rep)
    { return ::verilator_utils::femtosecond_t{static_cast<double>(rep * 1e15)}; }
}  // namespace verilator_utils::inline literals

export namespace verilator_utils
{
    /**
     * @brief 判断类型type是否是VlWide
     *
     * @tparam type 要判断的类型
     */
    template <typename type>
    concept is_vl_wide = ::VlIsVlWide<type>::value;

    /**
     * @brief 检查类型是否为Verilator数据类型
     *
     * @tparam type 要检查的类型
     * @note VlUnpacked不在此列，使用unpacked array应当首先解引用
     */
    template <typename type>
    concept is_verilator_data_type =
        ::verilator_utils::same_as_any<type, ::CData, ::SData, ::IData, ::QData> || ::verilator_utils::is_vl_wide<type>;

    /**
     * @brief 检查类型是否为VlUnpacked类型
     *
     * @tparam type 要检查的类型
     */
    template <typename type>
    concept is_vl_unpacked_type = ::IsVlUnpacked<type>::value;

    /**
     * @brief 检查类型是否为verilator数据格式可转换到的C++基本数据类型
     *
     * @tparam type 要检查的类型
     */
    template <typename type>
    concept is_cpp_underlying_type = ::verilator_utils::same_as_any<type, ::std::uint64_t, ::std::int64_t, float, double, bool>;

    template <typename type>
    struct verilator_unpacked_array_type_traits
    {
    };

    template <typename type, ::std::size_t size>
    struct verilator_unpacked_array_type_traits<::VlUnpacked<type, size>>
    {
        using value_type = type;
        constexpr static ::std::size_t n{size};
    };
}  // namespace verilator_utils

namespace verilator_utils
{
    namespace detail
    {
        struct double_format_to_impl_t
        {
            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(this const auto& self, iter_t iter, double data)
            {
                if(self.format_as_hex) { return ::std::format_to(iter, "{:a}"sv, data); }
                return ::std::format_to(iter, "{}"sv, data);
            }
        };

        /**
         * @brief 检查类型是否为数字
         *
         * @tparam type 要检查的类型
         */
        template <typename type>
        concept is_number_type = ::std::integral<type> || ::std::floating_point<type>;

        /**
         * @brief 计算绝对值
         *
         * @param value 要计算的值
         * @return 绝对值
         */
        constexpr auto abs(::verilator_utils::detail::is_number_type auto value) noexcept
        {
            using value_t = decltype(value);
            if constexpr(::std::unsigned_integral<value_t>) { return value; }
            else if constexpr(::std::signed_integral<value_t>)
            {
                using unsigned_t = ::std::make_unsigned_t<value_t>;
                auto unsigned_value{static_cast<unsigned_t>(value)};
                return value < 0 ? -unsigned_value : unsigned_value;
            }
            else
            {
                if consteval { return value < 0.0 ? -value : value; }
                else
                {
                    return ::std::abs(value);
                }
            }
        }

        /**
         * @brief 加载指数到浮点数，运行时转发到std::ldexp
         *
         * @note <cmath>尚不支持编译时计算，因此实现该包装函数
         * @param value 要计算的值
         *
         * @return 加载指数后的浮点数
         */
        constexpr auto ldexp(::verilator_utils::detail::is_number_type auto value, int exp) noexcept
        {
            if consteval
            {
                using value_t = decltype(value);
                if constexpr(::std::integral<value_t>)
                {
                    return ::verilator_utils::detail::ldexp(static_cast<double>(value), exp);
                }
                else
                {
                    constexpr value_t radix{::std::numeric_limits<value_t>::radix};
                    value_t scale{exp < 0 ? 1 / radix : radix};
                    value_t total_scale{1.0};
                    auto abs_exp{static_cast<::std::size_t>(exp < 0 ? -exp : exp)};
                    while(abs_exp != 0)
                    {
                        if((abs_exp & 1zu) == 1) { total_scale *= scale; }
                        scale *= scale;
                        abs_exp >>= 1zu;
                    }
                    return value * total_scale;
                }
            }
            else
            {
                return ::std::ldexp(value, exp);
            }
        }

        /**
         * @brief 获取符号位，运行时转发到std::signbit，编译时使用简易实现
         *
         * @note <cmath>尚不支持编译时计算，因此实现该包装函数
         * @param value 要计算的值
         * @return 符号位
         */
        constexpr bool signbit(::verilator_utils::detail::is_number_type auto value) noexcept
        {
            if consteval
            {
                if constexpr(::std::integral<decltype(value)>) { return value < 0; }
                else
                {
                    using array_t = ::std::array<::std::uint8_t, sizeof(value) / sizeof(::std::uint8_t)>;
                    return ::std::bit_cast<array_t>(value).back() >> 7zu;
                }
            }
            else
            {
                return ::std::signbit(value);
            }
        }

        /**
         * @brief 计算VlWide的宽度
         *
         * @tparam n VlWide元素个数
         * @param value VlWide数据
         * @return 宽度
         */
        template <::std::size_t n>
        constexpr ::std::size_t vl_wide_width(const ::VlWide<n>& value) noexcept
        {
            constexpr static ::std::size_t word_width{::std::numeric_limits<::EData>::digits};
            constexpr static auto total_bits{n * word_width};
            ::std::size_t leading_zeros{};
            for(auto word: value.m_storage | ::std::views::reverse)
            {
                if(word == 0) { leading_zeros += word_width; }
                else
                {
                    leading_zeros += ::std::countl_zero(word);
                    break;
                }
            }
            return total_bits - leading_zeros;
        }

        /**
         * @brief 计算有符号数的宽度
         *
         * @param value 数据
         * @return 宽度，即以二进制补码表示该值所需的最少位数
         */
        constexpr ::std::size_t signed_integral_width(::std::int64_t value) noexcept
        {
            // 二进制补码表示需要一位符号位：非负数的幅值为value，负数的幅值范围比正数大一个数，
            // 因此负数用|value| - 1计算幅值位宽
            const auto magnitude{value < 0 ? -(value + 1) : value};
            return ::std::bit_width(static_cast<::std::uint64_t>(magnitude)) + 1zu;
        }

        /**
         * @brief 把浮点数转换为无符号整数，超出范围或非数时饱和到边界值
         *
         * 标准规定浮点数超出整数表示范围时转换行为未定义，这里用饱和转换替代，
         * 使调用方可以通过比较往返结果检测数据能否无损保存
         * @param value 浮点输入
         * @return 转换结果
         */
        constexpr ::std::uint64_t saturating_uint64_cast(double value) noexcept
        {
            // 非数与非正值一律归零
            if(!(value > 0.)) { return 0; }
            // static_cast<double>(max)为max + 1
            if(value >= static_cast<double>(::std::numeric_limits<::std::uint64_t>::max()))
            {
                return ::std::numeric_limits<::std::uint64_t>::max();
            }
            return static_cast<::std::uint64_t>(value);
        }

        /**
         * @brief 把浮点数转换为有符号整数，超出范围或非数时饱和到边界值
         *
         * @param value 浮点输入
         * @return 转换结果
         */
        constexpr ::std::int64_t saturating_int64_cast(double value) noexcept
        {
            if(!(value >= static_cast<double>(::std::numeric_limits<::std::int64_t>::min())))
            {
                return ::std::numeric_limits<::std::int64_t>::min();
            }
            // static_cast<double>(max)为max + 1
            if(value >= static_cast<double>(::std::numeric_limits<::std::int64_t>::max()))
            {
                return ::std::numeric_limits<::std::int64_t>::max();
            }
            return static_cast<::std::int64_t>(value);
        }

        /**
         * @brief 格式串解析辅助
         *
         * 集中实现formatter共用的格式串解析逻辑，包括对不带格式符、带#和{}详细说明格式符的解析，
         * 以及在格式化阶段解析嵌套参数中的详细说明标志
         */
        struct format_string
        {
            /**
             * @brief 嵌套参数编号的非法值
             *
             * 嵌套参数编号由next_arg_id()给出，合法编号总是小于参数个数，
             * 因此std::size_t的最大值不可能成为合法编号，可用作未设置标记
             */
            constexpr static ::std::size_t npos{::std::numeric_limits<::std::size_t>::max()};

            /**
             * @brief 解析不带格式符的格式串
             *
             * @param ctx 格式串上下文
             * @param message 解析失败时的消息
             * @return 解析后的迭代器
             */
            constexpr static const char* parse_no_flags(::std::format_parse_context& ctx, ::std::string_view message)
            {
                const char* iter{ctx.begin()};
                if(iter != ctx.end() && *iter != '}') { throw ::std::format_error{::std::string{message}}; }
                return iter;
            }

            /**
             * @brief 解析带详细说明格式符的格式串
             *
             * 支持的格式符：
             * - #：强制输出详细说明
             * - {}：由嵌套参数动态选择是否输出详细说明，参数类型须为bool
             *
             * @param ctx 格式串上下文
             * @param message 解析失败时的消息
             * @param with_detail 是否带有详细说明
             * @param detail_argument_id 嵌套参数编号，未使用嵌套参数时为npos
             * @return 解析后的迭代器
             */
            constexpr static const char* parse_detail_flag(::std::format_parse_context& ctx,
                                                           ::std::string_view message,
                                                           bool& with_detail,
                                                           ::std::size_t& detail_argument_id)
            {
                const char* iter{ctx.begin()};
                const char* end{ctx.end()};

                while(iter != end)
                {
                    switch(*iter)
                    {
                        case '#':
                            ::std::advance(iter, 1);
                            with_detail = true;
                            break;
                        case '{':
                            // 嵌套参数只支持自动编号的{}，其编号在格式化阶段用于取回实际标志
                            ::std::advance(iter, 1);
                            if(iter == end || *iter != '}') { throw ::std::format_error{::std::string{message}}; }
                            ::std::advance(iter, 1);
                            detail_argument_id = ctx.next_arg_id();
                            break;
                        case '}': return iter;
                        default: throw ::std::format_error{::std::string{message}};
                    }
                }
                return iter;
            }

            /**
             * @brief 解析嵌套参数中的详细说明标志
             *
             * @tparam context_t 格式化上下文类型
             * @param ctx 格式化上下文
             * @param with_detail 是否带有详细说明
             * @param detail_argument_id 嵌套参数编号，未使用嵌套参数时为npos
             * @return 是否输出详细说明
             * @throws 嵌套参数不是bool时抛出format_error
             */
            template <typename context_t>
            [[nodiscard]] static bool
                resolve_detail_flag(const context_t& ctx, bool with_detail, ::std::size_t detail_argument_id)
            {
                if(detail_argument_id == npos) { return with_detail; }
                const auto dynamic_detail{ctx.arg(detail_argument_id).visit([]<typename type>(const type& value) static -> bool {
                    if constexpr(::std::same_as<type, bool>) { return value; }
                    throw ::std::format_error{"详细说明标志必须是bool"};
                })};
                return with_detail || dynamic_detail;
            }
        };
    }  // namespace detail

    export namespace data_format
    {
        /**
         * @brief 十六进制
         *
         */
        struct hex_t
        {
            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 1; }

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return -1zu; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @param width 宽度
             * @return 更新后的迭代器
             */
            template <typename iter_t, ::verilator_utils::is_verilator_data_type type>
            [[nodiscard]] iter_t format_to(iter_t iter, const type& data, ::std::size_t width) const
            {
                ::verilator_utils::check{}(width != 0, "数据宽度不能为0，实际为{}"sv, width);
                /// 每个字的位宽
                constexpr static ::std::size_t word_width{::std::numeric_limits<::EData>::digits};
                /// 每个十六进制位的位宽
                constexpr static ::std::size_t digit_width{4zu};
                // 0x前缀长度
                constexpr static auto prefix_size{2zu};
                if constexpr(::verilator_utils::is_vl_wide<type>)
                {
                    // 最高字中信号宽度
                    auto left_word_width{width % word_width};
                    if(left_word_width == 0) { left_word_width = word_width; }
                    auto begin{data.data()};
                    auto end{data.data() + (width + word_width - 1) / word_width};
                    auto left_word{end - 1};
                    iter = ::std::format_to(iter,
                                            "{:#0{}x}"sv,
                                            *left_word,  // NOLINT(clang-analyzer-security.ArrayBound)
                                            (left_word_width + digit_width - 1) / digit_width + prefix_size);
                    for(auto value: ::std::ranges::subrange{begin, left_word} | ::std::views::reverse)
                    {
                        iter = ::std::format_to(iter, "{:0{}x}"sv, value, word_width / digit_width);
                    }
                    return iter;
                }
                else
                {
                    return ::std::format_to(iter, "{:#0{}x}"sv, data, (width + digit_width - 1) / digit_width + prefix_size);
                }
            }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_underlying(::std::uint64_t packed_value) noexcept
            { return packed_value; }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(::std::uint64_t underlying_value) noexcept
            { return underlying_value; }
        };

        /**
         * @brief 二进制
         *
         */
        struct bin_t
        {
            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 1; }

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return -1zu; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @param width 宽度
             * @return 更新后的迭代器
             */
            template <typename iter_t, ::verilator_utils::is_verilator_data_type type>
            [[nodiscard]] iter_t format_to(iter_t iter, const type& data, ::std::size_t width) const
            {
                ::verilator_utils::check{}(width != 0, "数据宽度不能为0，实际为{}"sv, width);
                /// 每个字的位宽
                constexpr static ::std::size_t word_width{::std::numeric_limits<::EData>::digits};
                // 0b前缀长度
                constexpr static auto prefix_size{2zu};
                if constexpr(::verilator_utils::is_vl_wide<type>)
                {
                    // 最高字中信号宽度
                    auto left_word_width{width % word_width};
                    if(left_word_width == 0) { left_word_width = word_width; }
                    auto begin{data.data()};
                    auto end{data.data() + (width + word_width - 1) / word_width};
                    auto left_word{end - 1};
                    // NOLINTNEXTLINE(clang-analyzer-security.ArrayBound)
                    iter = ::std::format_to(iter, "{:#0{}b}"sv, *left_word, left_word_width + prefix_size);
                    for(auto value: ::std::ranges::subrange{begin, left_word} | ::std::views::reverse)
                    {
                        iter = ::std::format_to(iter, "{:0{}b}"sv, value, word_width);
                    }
                    return iter;
                }
                else
                {
                    return ::std::format_to(iter, "{:#0{}b}"sv, data, width + prefix_size);
                }
            }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_underlying(::std::uint64_t packed_value) noexcept
            { return packed_value; }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(::std::uint64_t underlying_value) noexcept
            { return underlying_value; }
        };

        /**
         * @brief 有符号十进制
         * 存储在std::uint64_t中，格式为[前导0][二进制补码]
         */
        struct dec_signed_t
        {
            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 2; }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return 64; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象，要求经过符号扩展
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(iter_t iter, ::std::int64_t data) const
            { return ::std::format_to(iter, "{}"sv, data); }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @param width 数据宽度
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static ::std::int64_t to_underlying(::std::uint64_t packed_value,
                                                                        ::std::size_t width) noexcept
            {
                const auto shift{64zu - width};
                // NOLINTNEXTLINE(*-signed-bitwise)
                return static_cast<::std::int64_t>(packed_value << shift) >> shift;
            }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @param width 数据宽度
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(::std::int64_t underlying_value,
                                                                        ::std::size_t width) noexcept
            {
                const auto shift{64zu - width};
                return static_cast<::std::uint64_t>(underlying_value) << shift >> shift;
            }
        };

        /**
         * @brief 无符号十进制
         * 存储在std::uint64_t中，格式为[前导0][数据]
         */
        struct dec_unsigned_t
        {
            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 1; }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return 64; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象，要求经过零扩展
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(iter_t iter, ::std::uint64_t data) const
            { return ::std::format_to(iter, "{}"sv, data); }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_underlying(::std::uint64_t packed_value) noexcept
            { return packed_value; }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(::std::uint64_t underlying_value) noexcept
            { return underlying_value; }
        };

        /**
         * @brief 单精度浮点数
         * 存储在std::uint64_t中，格式为[前导0][float格式数据]
         */
        struct real_float_t
        {
            /// 格式化时使用十六进制浮点格式，而不是十进制浮点格式
            bool format_as_hex{};

            /**
             * @brief 获取数据宽度
             *
             * @return 数据宽度
             */
            [[nodiscard]] constexpr static ::std::size_t width() noexcept { return 32; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(iter_t iter, float data) const
            {
                if(format_as_hex) { return ::std::format_to(iter, "{:a}"sv, data); }
                return ::std::format_to(iter, "{}"sv, data);
            }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static float to_underlying(::std::uint64_t packed_value) noexcept
            { return ::std::bit_cast<float>(static_cast<::std::uint32_t>(packed_value)); }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(float underlying_value) noexcept
            { return ::std::bit_cast<::std::uint32_t>(underlying_value); }
        };

        /**
         * @brief 双精度浮点数
         * 存储在std::uint64_t中，格式为[double格式数据]
         */
        struct real_double_t : ::verilator_utils::detail::double_format_to_impl_t
        {
            /// 格式化时使用十六进制浮点格式，而不是十进制浮点格式
            bool format_as_hex{};

            /**
             * @brief 获取数据宽度
             *
             * @return 数据宽度
             */
            [[nodiscard]] constexpr static ::std::size_t width() noexcept { return 64; }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static double to_underlying(::std::uint64_t packed_value) noexcept
            { return ::std::bit_cast<double>(packed_value); }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(double underlying_value) noexcept
            { return ::std::bit_cast<::std::uint64_t>(underlying_value); }
        };

        /**
         * @brief 无符号定点数
         * 存储在std::uint64_t中，格式为[前导0][整数部分][小数部分]
         */
        struct unsigned_fixed_point_t : ::verilator_utils::detail::double_format_to_impl_t
        {
            /// 整数位数
            ::std::uint8_t integer_bit;
            /// 小数位数
            ::std::uint8_t fractional_bit;
            /// 格式化时使用十六进制浮点格式，而不是十进制浮点格式
            bool format_as_hex;

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 1; }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return ::std::numeric_limits<double>::digits; }

            /**
             * @brief 获取定点数宽度
             *
             * @return 定点数宽度
             */
            [[nodiscard]] constexpr ::std::size_t width() const noexcept { return integer_bit + fractional_bit; }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr double to_underlying(::std::uint64_t packed_value) const noexcept
            { return ::verilator_utils::detail::ldexp(packed_value, -fractional_bit); }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr ::std::uint64_t to_verilator(double underlying_value) const noexcept
            {
                return ::verilator_utils::detail::saturating_uint64_cast(
                    ::verilator_utils::detail::ldexp(underlying_value, fractional_bit));
            }
        };

        /**
         * @brief 有符号定点数，即补码表示
         * 存储在std::uint64_t中，格式为[前导0][符号][整数部分，补码][小数部分，补码]
         */
        struct signed_fixed_point_t : ::verilator_utils::detail::double_format_to_impl_t
        {
            /// 整数位数
            ::std::uint8_t integer_bit;
            /// 小数位数
            ::std::uint8_t fractional_bit;
            /// 格式化时使用十六进制浮点格式，而不是十进制浮点格式
            bool format_as_hex;

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 2; }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept
            { return ::std::numeric_limits<double>::digits + 1; }

            /**
             * @brief 获取定点数宽度
             *
             * @return 定点数宽度
             */
            [[nodiscard]] constexpr ::std::size_t width() const noexcept { return integer_bit + fractional_bit + 1; }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr double to_underlying(::std::uint64_t packed_value) const noexcept
            {
                auto signed_value{::verilator_utils::data_format::dec_signed_t::to_underlying(packed_value, width())};
                return ::verilator_utils::detail::ldexp(signed_value, -fractional_bit);
            }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr ::std::uint64_t to_verilator(double underlying_value) const noexcept
            {
                // 超出表示范围时饱和，由调用方的往返检查拒绝该数据
                auto signed_value{::verilator_utils::detail::saturating_int64_cast(
                    ::verilator_utils::detail::ldexp(underlying_value, fractional_bit))};
                return ::verilator_utils::data_format::dec_signed_t::to_verilator(signed_value, width());
            }
        };

        /**
         * @brief 采用符号-幅值表示的定点数，即原码表示
         * 存储在std::uint64_t中，格式为[前导0][符号][整数部分，原码][小数部分，原码]
         */
        struct sign_mag_fixed_point_t : ::verilator_utils::detail::double_format_to_impl_t
        {
            /// 整数位数
            ::std::uint8_t integer_bit;
            /// 小数位数
            ::std::uint8_t fractional_bit;
            /// 格式化时使用十六进制浮点格式，而不是十进制浮点格式
            bool format_as_hex;

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr static ::std::size_t min_width() noexcept { return 2; }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept
            { return ::std::numeric_limits<double>::digits + 1; }

            /**
             * @brief 获取定点数宽度
             *
             * @return 定点数宽度
             */
            [[nodiscard]] constexpr ::std::size_t width() const noexcept { return integer_bit + fractional_bit + 1; }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr double to_underlying(::std::uint64_t packed_value) const noexcept
            {
                const auto sign_bit_index{width() - 1};
                const auto sign{packed_value >> sign_bit_index};
                const auto magnitude_mask{(1zu << sign_bit_index) - 1zu};
                const auto magnitude{::verilator_utils::detail::ldexp(packed_value & magnitude_mask, -fractional_bit)};
                return sign == 0 ? magnitude : -magnitude;
            }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr ::std::uint64_t to_verilator(double underlying_value) const noexcept
            {
                const auto sign{static_cast<::std::uint64_t>(::verilator_utils::detail::signbit(underlying_value))};
                // 超出表示范围时饱和，由调用方的往返检查拒绝该数据
                const auto magnitude{::verilator_utils::detail::saturating_uint64_cast(
                    ::verilator_utils::detail::ldexp(::verilator_utils::detail::abs(underlying_value), fractional_bit))};
                return sign << (width() - 1) | magnitude;
            }
        };

        /**
         * @brief 枚举类型，采用自然二进制编码，从0开始编码
         *
         */
        struct fsm_enum_t
        {
            /// 枚举项名称列表，按枚举顺序排列
            ::std::vector<::std::string> enum_string;

            /**
             * @brief 获取格式支持的最小宽度
             *
             * @return 最小宽度
             */
            [[nodiscard]] constexpr ::std::size_t min_width() const noexcept
            { return enum_string.size() <= 1 ? 1 : ::std::bit_width(enum_string.size() - 1); }

            /**
             * @brief 获取格式支持的最大宽度
             *
             * @return 最大宽度
             */
            [[nodiscard]] constexpr static ::std::size_t max_width() noexcept { return 64; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(iter_t iter, ::std::uint64_t data) const
            {
                return ::std::format_to(iter,
                                        "{}"sv,
                                        data < enum_string.size() ? enum_string[data]
                                                                  : ::std::format("\"invalid enum: {}\""sv, data));
            }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_underlying(::std::uint64_t packed_value) noexcept
            { return packed_value; }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(::std::uint64_t underlying_value) noexcept
            { return underlying_value; }
        };

        /**
         * @brief 布尔型
         *
         */
        struct boolean_t
        {
            /**
             * @brief 获取布尔型宽度
             *
             * @return 布尔型宽度
             */
            [[nodiscard]] constexpr static ::std::size_t width() noexcept { return 1; }

            /**
             * @brief 转换verilator数据对象为字符串表示，写入到缓冲区上
             *
             * @tparam iter_t 输出迭代器类型
             * @tparam type 数据类型
             * @param iter 输出缓冲区迭代器
             * @param data 数据对象
             * @return 更新后的迭代器
             */
            template <typename iter_t>
            [[nodiscard]] iter_t format_to(iter_t iter, bool data) const
            { return ::std::format_to(iter, "{}"sv, data); }

            /**
             * @brief 将打包储存在std::uint64_t中的数据转换为C++底层数据类型
             *
             * @param packed_value 打包储存的数据
             * @return 转换后的数据
             */
            [[nodiscard]] constexpr static bool to_underlying(::std::uint64_t packed_value) noexcept
            { return static_cast<bool>(packed_value); }

            /**
             * @brief 将C++底层数据转换为打包储存在std::uint64_t中的数据
             *
             * @param underlying_value C++底层数据
             * @return 打包储存的数据
             */
            [[nodiscard]] constexpr static ::std::uint64_t to_verilator(bool underlying_value) noexcept
            { return static_cast<::std::uint64_t>(underlying_value); }
        };

        inline namespace interface
        {
            /// 数据格式类型
            using format = ::std::variant<::std::monostate,
                                          ::verilator_utils::data_format::hex_t,
                                          ::verilator_utils::data_format::bin_t,
                                          ::verilator_utils::data_format::dec_unsigned_t,
                                          ::verilator_utils::data_format::dec_signed_t,
                                          ::verilator_utils::data_format::real_float_t,
                                          ::verilator_utils::data_format::real_double_t,
                                          ::verilator_utils::data_format::unsigned_fixed_point_t,
                                          ::verilator_utils::data_format::signed_fixed_point_t,
                                          ::verilator_utils::data_format::sign_mag_fixed_point_t,
                                          ::verilator_utils::data_format::fsm_enum_t,
                                          ::verilator_utils::data_format::boolean_t>;
            /// 十六进制
            constexpr ::verilator_utils::data_format::format hex{::verilator_utils::data_format::hex_t{}};
            /// 二进制
            constexpr ::verilator_utils::data_format::format bin{::verilator_utils::data_format::bin_t{}};
            /// 无符号十进制
            constexpr ::verilator_utils::data_format::format dec_unsigned{::verilator_utils::data_format::dec_unsigned_t{}};
            /// 有符号十进制
            constexpr ::verilator_utils::data_format::format dec_signed{::verilator_utils::data_format::dec_signed_t{}};

            /**
             * @brief 单精度浮点数
             *
             * @param format_as_hex 格式化时使用十六进制浮点格式，而不是十进制浮点格式
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format real_float(bool format_as_hex = false)
            { return ::verilator_utils::data_format::real_float_t{format_as_hex}; }

            /**
             * @brief 双精度浮点数
             *
             * @param format_as_hex 格式化时使用十六进制浮点格式，而不是十进制浮点格式
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format real_double(bool format_as_hex = false)
            { return ::verilator_utils::data_format::real_double_t{.format_as_hex = format_as_hex}; }

            /**
             * @brief 无符号定点数
             *
             * @param integer_bit 整数位数
             * @param fractional_bit 小数位数
             * @param format_as_hex 格式化时使用十六进制浮点格式，而不是十进制浮点格式
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format
                unsigned_fixed_point(::std::uint8_t integer_bit, ::std::uint8_t fractional_bit, bool format_as_hex = false)
            {
                return ::verilator_utils::data_format::unsigned_fixed_point_t{
                    .integer_bit = integer_bit,
                    .fractional_bit = fractional_bit,
                    .format_as_hex = format_as_hex,
                };
            }

            /**
             * @brief 有符号定点数
             *
             * @param integer_bit 整数位数
             * @param fractional_bit 小数位数
             * @param format_as_hex 格式化时使用十六进制浮点格式，而不是十进制浮点格式
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format
                signed_fixed_point(::std::uint8_t integer_bit, ::std::uint8_t fractional_bit, bool format_as_hex = false)
            {
                return ::verilator_utils::data_format::signed_fixed_point_t{
                    .integer_bit = integer_bit,
                    .fractional_bit = fractional_bit,
                    .format_as_hex = format_as_hex,
                };
            }

            /**
             * @brief 符号-幅值定点数
             *
             * @param integer_bit 整数位数
             * @param fractional_bit 小数位数
             * @param format_as_hex 格式化时使用十六进制浮点格式，而不是十进制浮点格式
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format
                sign_mag_fixed_point(::std::uint8_t integer_bit, ::std::uint8_t fractional_bit, bool format_as_hex = false)
            {
                return ::verilator_utils::data_format::sign_mag_fixed_point_t{
                    .integer_bit = integer_bit,
                    .fractional_bit = fractional_bit,
                    .format_as_hex = format_as_hex,
                };
            }

            /**
             * @brief 枚举，常用于FSM状态变量，采用从0开始的自然二进制编码
             *
             * @param enum_string 枚举项名称列表，按枚举顺序排列
             * @return 数据格式对象
             */
            constexpr ::verilator_utils::data_format::format fsm_enum(::std::vector<::std::string> enum_string)
            {
                ::verilator_utils::check{}(!enum_string.empty(), "枚举列表不能为空"sv);
                return ::verilator_utils::data_format::fsm_enum_t{::std::move(enum_string)};
            }

            /// 布尔型
            constexpr ::verilator_utils::data_format::format boolean{::verilator_utils::data_format::boolean_t{}};
        }  // namespace interface
    }  // namespace data_format

    namespace data_format
    {
        /**
         * @brief 检查数据格式是否合法
         *
         * @param format 要检查的数据格式
         * @param width 数据宽度
         */
        constexpr void check_format(const ::verilator_utils::data_format::format& format, ::std::size_t width)
        {
            format.visit([width]<typename format_t>(const format_t& format) -> void {
                if constexpr(::std::same_as<format_t, ::std::monostate>)
                {
                    ::verilator_utils::check{}(false, "必须设置数据类型"sv);
                }
                else if constexpr(requires() {
                                      format.min_width();
                                      format.max_width();
                                  })
                {
                    if constexpr(::std::same_as<format_t, ::verilator_utils::data_format::fsm_enum_t>)
                    {
                        ::verilator_utils::check{}(!format.enum_string.empty(), "枚举列表不能为空"sv);
                    }

                    auto min_width{format.min_width()};
                    auto max_width{format.max_width()};

                    ::verilator_utils::check{}(width >= min_width && width <= max_width,
                                               "数据宽度{}超出格式允许范围[{}, {}]"sv,
                                               width,
                                               min_width,
                                               max_width);

                    // 定点数格式的整数位与小数位决定数据的定标，因此数据宽度必须与格式宽度一致
                    if constexpr(requires() { format.width(); })
                    {
                        ::verilator_utils::check{}(width == format.width(),
                                                   "数据宽度{}与格式宽度{}不同"sv,
                                                   width,
                                                   format.width());
                    }
                }
                else
                {
                    ::verilator_utils::check{}(width == format.width(), "数据宽度{}与格式宽度{}不同"sv, width, format.width());
                }
            });
        }
    }  // namespace data_format

    export using ::verilator_utils::data_format::format;
    export using ::verilator_utils::data_format::hex;
    export using ::verilator_utils::data_format::bin;
    export using ::verilator_utils::data_format::dec_unsigned;
    export using ::verilator_utils::data_format::dec_signed;
    export using ::verilator_utils::data_format::real_float;
    export using ::verilator_utils::data_format::real_double;
    export using ::verilator_utils::data_format::unsigned_fixed_point;
    export using ::verilator_utils::data_format::signed_fixed_point;
    export using ::verilator_utils::data_format::sign_mag_fixed_point;
    export using ::verilator_utils::data_format::fsm_enum;
    export using ::verilator_utils::data_format::boolean;

    namespace detail
    {
        /**
         * @brief 判断是否是宽度可变的数据格式
         *
         * 可变宽度格式为：
         * - hex
         * - bin
         * - signed
         * - unsigned
         * - enum
         * @param format 要判断的格式
         * @return 是否宽度可变
         */
        bool is_variable_width_format(const ::verilator_utils::data_format::format& format) noexcept
        {
            constexpr static auto hex_index{::verilator_utils::variant_type_index<::verilator_utils::data_format::hex_t,
                                                                                  ::verilator_utils::data_format::format>};
            constexpr static auto unsigned_index{
                ::verilator_utils::variant_type_index<::verilator_utils::data_format::dec_unsigned_t,
                                                      ::verilator_utils::data_format::format>};
            return (format.index() >= hex_index && format.index() <= unsigned_index) ||
                   ::std::holds_alternative<::verilator_utils::data_format::fsm_enum_t>(format);
        }
    }  // namespace detail
}  // namespace verilator_utils

export namespace verilator_utils
{
    /**
     * @brief 协程生成器
     *
     * 由于libc++尚未支持std::generator，因此添加该简易实现
     * @note 为了可以优化掉堆分配，不支持生成器嵌套
     * @tparam type 生成器值类型
     */
    template <typename type>
    struct generator : ::std::ranges::view_interface<generator<type>>
    {
        struct promise_type;
        using yielded = type&&;

    private:
        using handle_t = ::std::coroutine_handle<promise_type>;

        struct iterator
        {
            using difference_type = ::std::ptrdiff_t;
            using value_type = type;
            handle_t handle{};

            iterator& operator++ ()
            {
                handle.resume();
                handle.promise().rethrow_exception();
                return *this;
            }

            void operator++ (int) { ++(*this); }

            type& operator* () const noexcept { return *handle.promise().ptr; }

            friend bool operator== (iterator iter, ::std::default_sentinel_t /* unused */) noexcept { return iter.handle.done(); }
        };

        handle_t handle{};

    public:
        struct promise_type
        {
            type* ptr{};
            ::std::exception_ptr exception{};

            /**
             * @brief 获取返回对象
             *
             * @return 生成器对象
             */
            generator get_return_object() noexcept { return generator{handle_t::from_promise(*this)}; }

            /**
             * @brief 初始挂起
             *
             * @return 可等待体，总是挂起协程
             */
            ::std::suspend_always initial_suspend() noexcept { return ::std::suspend_always{}; }

            /**
             * @brief 最终挂起
             *
             * @return 可等待体，总是挂起协程
             */
            ::std::suspend_always final_suspend() noexcept { return ::std::suspend_always{}; }

            /**
             * @brief 生产值
             *
             * @param value 要生产的值
             */
            ::std::suspend_always yield_value(yielded value) noexcept
            {
                ptr = ::std::addressof(value);
                return ::std::suspend_always{};
            }

            /**
             * @brief 生产值
             *
             * @param value 要生产的值
             */
            auto yield_value(const ::std::remove_reference_t<yielded>& ref) noexcept
                requires (::std::constructible_from<std::remove_cvref_t<yielded>, const ::std::remove_reference_t<yielded>&>)
            {
                struct awaiter
                {
                    ::std::remove_cvref_t<yielded> value;

                    static bool await_ready() noexcept { return false; }

                    void await_suspend(handle_t handle) noexcept { handle.ptr = ::std::addressof(value); }

                    static void await_resume() noexcept {}
                };

                return awaiter{ref};
            }

            /**
             * @brief 退出生成器
             *
             */
            void return_void() noexcept {}

            /**
             * @brief 处理未捕获异常
             *
             */
            void unhandled_exception() noexcept { exception = ::std::current_exception(); }

            /**
             * @brief 重新抛出协程中抛出的异常
             *
             */
            void rethrow_exception() const
            {
                if(exception) { ::std::rethrow_exception(exception); }
            }
        };

        /**
         * @brief 构造函数
         *
         * @param handle 协程句柄
         */
        explicit generator(handle_t handle) noexcept : ::std::ranges::view_interface<generator>{}, handle{handle} {}

        /**
         * @brief 析构函数
         *
         */
        ~generator() noexcept
        {
            if(handle) { handle.destroy(); }
        }

        generator(const generator&) = delete;
        generator& operator= (const generator&) = delete;

        /**
         * @brief 移动构造函数
         *
         * @param other 要移动的生成器
         */
        generator(generator&& other) noexcept : handle{::std::exchange(other.handle, nullptr)} {}

        /**
         * @brief 移动赋值函数
         *
         * @param other 要移动的生成器
         */
        generator& operator= (generator&& other) noexcept
        {
            if(handle) { handle.destroy(); }
            handle = ::std::exchange(other.handle, nullptr);
        }

        /**
         * @brief 获取迭代器
         *
         * @return 迭代器对象
         */
        iterator begin() const
        {
            // 启动生成器
            handle.resume();
            handle.promise().rethrow_exception();
            return {handle};
        }

        /**
         * @brief 获取哨位
         *
         * @return 哨位对象
         */
        static ::std::default_sentinel_t end() noexcept { return ::std::default_sentinel; }
    };
}  // namespace verilator_utils

export namespace verilator_utils
{
    /**
     * @brief 对数据的宽度进行转换
     *
     * @param value 值，必须为整数
     * @param width 目标宽度，范围为[1, 64]
     * @return 截断后的值
     */
    constexpr ::std::uint64_t width_cast(::std::integral auto value, ::std::size_t width)
    {
        ::verilator_utils::check{}(width >= 1 && width <= 64, "宽度{}超出范围[1, 64]"sv, width);
        if constexpr(::std::signed_integral<decltype(value)>)
        {
            ::verilator_utils::check{}(width >= 2, "有符号数宽度至少为2"sv);
            const auto ext_value{static_cast<::std::int64_t>(value)};
            using limit_t = ::std::numeric_limits<::std::int64_t>;
            const auto shift{64zu - width};
            const auto min{limit_t::min() >> shift};  // NOLINT(bugprone-signed-bitwise)
            const auto max{limit_t::max() >> shift};  // NOLINT(bugprone-signed-bitwise)
            ::verilator_utils::check{}(ext_value >= min && ext_value <= max, "{}超出int{}的表示范围"sv, value, width);
            const auto mask{-1zu >> shift};
            return static_cast<::std::uint64_t>(ext_value) & mask;
        }
        else
        {
            const auto ext_value{static_cast<::std::uint64_t>(value)};
            if(width == 64) { return ext_value; }
            const auto mask{(1zu << width) - 1zu};
            ::verilator_utils::check{}(ext_value >> width == 0, "{}超出uint{}的表示范围"sv, value, width);
            return ext_value & mask;
        }
    }
}  // namespace verilator_utils

export namespace verilator_utils::detail
{

#if _WIN32
    /**
     * @brief 用于在Windows平台下设置控制台编码为 UTF-8
     *
     */
    struct set_console_utf8
    {
    private:
        ::UINT origin_console_cp;
        ::UINT origin_console_output_cp;

    public:
        /**
         * @brief 构造函数，保存原始控制台编码，然后设置控制台编码为 UTF-8
         *
         */
        set_console_utf8() noexcept : origin_console_cp{::GetConsoleCP()}, origin_console_output_cp{::GetConsoleOutputCP()}
        {
            ::SetConsoleCP(CP_UTF8);
            ::SetConsoleOutputCP(CP_UTF8);
        }

        /**
         * @brief 析构函数，恢复原始控制台编码
         *
         */
        ~set_console_utf8() noexcept
        {
            ::SetConsoleCP(origin_console_cp);
            ::SetConsoleOutputCP(origin_console_output_cp);
        }

        set_console_utf8(const set_console_utf8&) = delete;
        set_console_utf8& operator= (const set_console_utf8&) = delete;
        set_console_utf8(set_console_utf8&&) = delete;
        set_console_utf8& operator= (set_console_utf8&&) = delete;
    };
#else
    /**
     * @brief 用于在Windows平台下设置控制台编码为 UTF-8
     *
     * @note 在非Windows下实现为空
     */
    struct set_console_utf8
    {
    };
#endif
}  // namespace verilator_utils::detail

namespace verilator_utils::detail
{
    /**
     * @brief 引用语义的回调函数包装器
     *
     * @tparam callable 可调用类型
     */
    template <bool const_ptr, typename callable>
    struct callback_wrapper
    {
        using ptr_t = ::std::conditional_t<const_ptr, const void*, void*>;
        ptr_t ptr;
        callable* callback;

        template <typename... args_t>
            requires (::std::invocable<callable, ptr_t, args_t...>)::std::invoke_result_t<callable, ptr_t, args_t...>
        operator() (args_t&&... args) noexcept(
            noexcept(::std::invoke(*callback, ::std::declval<ptr_t>(), ::std::declval<args_t>()...)))
        { return ::std::invoke(*callback, ptr, ::std::forward<args_t>(args)...); }
    };
}  // namespace verilator_utils::detail
