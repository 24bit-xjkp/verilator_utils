#include <doctest_macros.hpp>
import unit_test;

TEST_SUITE("verilator_utils/wrapper")
{
    TEST_CASE("slice concepts identify wrapper types")
    {
        static_assert(::verilator_utils::is_bit_slice<::verilator_utils::bit_slice<::CData>>);
        static_assert(::verilator_utils::is_bit_slice<::verilator_utils::bit_slice<::SData>>);
        static_assert(::verilator_utils::is_bit_slice<::verilator_utils::bit_slice<::IData>>);
        static_assert(::verilator_utils::is_bit_slice<::verilator_utils::bit_slice<::QData>>);
        static_assert(::verilator_utils::is_bit_slice<::verilator_utils::bit_slice<::VlWide<2>>>);
        static_assert(!::verilator_utils::is_bit_slice<::CData>);
        static_assert(!::verilator_utils::is_bit_slice<const ::verilator_utils::bit_slice<::CData>>);

        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::CData>>);
        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::SData>>);
        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::IData>>);
        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::CData>>);
        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::QData>>);
        static_assert(::verilator_utils::is_vector_slice<::verilator_utils::vector_slice<::VlWide<2>>>);
        static_assert(!::verilator_utils::is_vector_slice<::QData>);
        static_assert(!::verilator_utils::is_vector_slice<const ::verilator_utils::vector_slice<::QData>>);

        static_assert(::verilator_utils::is_unpacked_array<::verilator_utils::unpacked_array<::CData, 1>>);
        static_assert(::verilator_utils::is_unpacked_array<::verilator_utils::unpacked_array<::VlWide<2>, 2>>);
        static_assert(!::verilator_utils::is_unpacked_array<::VlUnpacked<::CData, 1>>);
        static_assert(!::verilator_utils::is_unpacked_array<const ::verilator_utils::unpacked_array<::CData, 1>>);

        static_assert(::std::same_as<::verilator_utils::vector_slice<::CData>::cast_type, ::std::uint64_t>);
        static_assert(::std::same_as<::verilator_utils::vector_slice<::SData>::cast_type, ::std::uint64_t>);
        static_assert(::std::same_as<::verilator_utils::vector_slice<::IData>::cast_type, ::std::uint64_t>);
        static_assert(::std::same_as<::verilator_utils::vector_slice<::QData>::cast_type, ::std::uint64_t>);
        static_assert(::verilator_utils::is_format_wrapper<::verilator_utils::format_wrapper<::std::uint64_t>>);
        static_assert(::verilator_utils::is_format_wrapper<::verilator_utils::format_wrapper<::std::int64_t>>);
        static_assert(::verilator_utils::is_format_wrapper<::verilator_utils::format_wrapper<double>>);
        static_assert(::verilator_utils::is_format_wrapper<::verilator_utils::format_wrapper<::VlWide<2>>>);
        static_assert(!::verilator_utils::is_format_wrapper<::std::uint64_t>);
        static_assert(!::verilator_utils::is_format_wrapper<::verilator_utils::bit_slice<::CData>>);
        static_assert(!::verilator_utils::is_format_wrapper<const ::verilator_utils::format_wrapper<::std::uint64_t>>);
    }

    TEST_CASE("format wrapper exposes compile time and runtime metadata")
    {
        constexpr ::verilator_utils::format_wrapper<::std::uint64_t> constant_value{0xa6u,
                                                                                    8,
                                                                                    ::verilator_utils::data_format::hex};
        constexpr ::verilator_utils::packed_format constant_format{8, ::verilator_utils::data_format::bin};
        constexpr ::verilator_utils::format_wrapper<::std::uint64_t> packed_constant_value{0xa6u, constant_format};
        static_assert(constant_value.value() == 0xa6u);
        static_assert(constant_value.width() == 8u);
        static_assert(constant_value.to_verilator() == 0xa6u);
        static_assert(packed_constant_value.value() == 0xa6u);
        static_assert(packed_constant_value.width() == 8u);
        static_assert(::std::holds_alternative<::verilator_utils::data_format::bin_t>(packed_constant_value.format()));

        auto value{
            ::verilator_utils::format_wrapper<::std::uint64_t>{0x2au, 8, ::verilator_utils::data_format::bin}
        };
        CHECK_EQ(value.value(), 0x2au);
        CHECK_EQ(value.width(), 8u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::bin_t>(value.format()));
        CHECK_EQ(value.to_string(), "0b00101010"sv);
        CHECK_EQ(::std::format("{}"sv, value), "0b00101010"sv);
        CHECK_EQ(value.to_verilator(), 0x2au);

        value = 0xau;
        CHECK_EQ(value.value(), 0xau);
        CHECK_EQ(value.to_string(), "0b00001010"sv);
    }

    TEST_CASE("format wrapper reuses packed slice format")
    {
        ::CData data{0xa6u};
        const ::verilator_utils::vector_slice<::CData> source{data, 8, ::verilator_utils::data_format::bin};
        const ::verilator_utils::format_wrapper<::std::uint64_t> value{0x2au, source.dump_format()};

        CHECK_EQ(value.value(), 0x2au);
        CHECK_EQ(value.width(), source.width());
        CHECK(::std::holds_alternative<::verilator_utils::data_format::bin_t>(value.format()));
        CHECK_EQ(value.to_string(), "0b00101010"sv);
    }

    TEST_CASE("format wrapper converts scalar values for every supported format")
    {
        const ::verilator_utils::format_wrapper<::std::uint64_t> unsigned_value{166u,
                                                                                8,
                                                                                ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::format_wrapper<::std::int64_t> signed_value{-90, 8, ::verilator_utils::data_format::dec_signed};
        const ::verilator_utils::format_wrapper<float> float_value{1.5F, 32, ::verilator_utils::data_format::real_float()};
        const ::verilator_utils::format_wrapper<double> double_value{-2.25, 64, ::verilator_utils::data_format::real_double()};
        const ::verilator_utils::format_wrapper<double> unsigned_fixed_point_value{
            1.5,
            4,
            ::verilator_utils::data_format::unsigned_fixed_point(2, 2)};
        const ::verilator_utils::format_wrapper<double> signed_fixed_point_value{
            -1.0,
            4,
            ::verilator_utils::data_format::signed_fixed_point(2, 1)};
        const ::verilator_utils::format_wrapper<double> sign_magnitude_value{
            -2.5,
            4,
            ::verilator_utils::data_format::sign_mag_fixed_point(2, 1)};
        const ::verilator_utils::format_wrapper<::std::uint64_t> enum_value{
            2u,
            2,
            ::verilator_utils::data_format::fsm_enum(
                {::std::string{"idle"sv}, ::std::string{"start"sv}, ::std::string{"run"sv}})};
        ::verilator_utils::format_wrapper<bool> boolean_value{true, 1, ::verilator_utils::data_format::boolean};

        CHECK_EQ(unsigned_value.to_verilator(), 166u);
        CHECK_EQ(unsigned_value.to_string(), "166"sv);
        CHECK_EQ(signed_value.to_verilator(), 0xa6u);
        CHECK_EQ(signed_value.to_string(), "-90"sv);
        CHECK_EQ(float_value.to_verilator(), ::std::bit_cast<::std::uint32_t>(1.5F));
        CHECK_EQ(float_value.to_string(), "1.5"sv);
        CHECK_EQ(double_value.to_verilator(), ::std::bit_cast<::std::uint64_t>(-2.25));
        CHECK_EQ(double_value.to_string(), "-2.25"sv);
        CHECK_EQ(unsigned_fixed_point_value.to_verilator(), 0b0110u);
        CHECK_EQ(unsigned_fixed_point_value.to_string(), "1.5"sv);
        CHECK_EQ(signed_fixed_point_value.to_verilator(), 0b1110u);
        CHECK_EQ(signed_fixed_point_value.to_string(), "-1"sv);
        CHECK_EQ(sign_magnitude_value.to_verilator(), 0b1101u);
        CHECK_EQ(sign_magnitude_value.to_string(), "-2.5"sv);
        CHECK_EQ(enum_value.to_verilator(), 2u);
        CHECK_EQ(enum_value.to_string(), "run"sv);
        CHECK_EQ(boolean_value.to_verilator(), 1u);
        CHECK_EQ(boolean_value.to_string(), "true"sv);
        CHECK_EQ(::std::format("{}"sv, boolean_value), "true"sv);
        boolean_value = false;
        CHECK_EQ(boolean_value.to_verilator(), 0u);
        CHECK_EQ(boolean_value.to_string(), "false"sv);
    }

    TEST_CASE("format wrapper renders hexadecimal floats and positive sign magnitude values")
    {
        // 浮点格式可以选择以十六进制浮点形式输出
        const ::verilator_utils::format_wrapper<float> hex_float{1.5F, 32, ::verilator_utils::data_format::real_float(true)};
        const ::verilator_utils::format_wrapper<double> hex_double{1.5, 64, ::verilator_utils::data_format::real_double(true)};
        CHECK_EQ(hex_float.to_string(), ::std::format("{:a}"sv, 1.5F));
        CHECK_EQ(hex_double.to_string(), ::std::format("{:a}"sv, 1.5));

        // 符号幅值定点数的正数与负数走不同的还原路径
        const ::verilator_utils::format_wrapper<double> positive_sign_magnitude_value{
            2.5,
            4,
            ::verilator_utils::data_format::sign_mag_fixed_point(2, 1)};
        CHECK_EQ(positive_sign_magnitude_value.to_verilator(), 0b0101u);
        CHECK_EQ(positive_sign_magnitude_value.to_string(), "2.5"sv);
    }

    TEST_CASE("format wrapper supports wide values and vector slice comparisons")
    {
        ::VlWide<2> wide_data{0x89ab'cdefu, 0x0000'0123u};
        ::verilator_utils::format_wrapper<::VlWide<2>> wide_value{wide_data, 48};
        const ::verilator_utils::format_wrapper<::VlWide<2>> word_aligned_hex{wide_data, 64};
        wide_data.at(1) = 0;
        const ::verilator_utils::format_wrapper<::VlWide<2>> word_aligned_bin{wide_data, 32, ::verilator_utils::data_format::bin};

        static_assert(::std::same_as<decltype(wide_value.to_verilator()), const ::VlWide<2>&>);
        CHECK_EQ(wide_value.value().at(0), 0x89ab'cdefu);
        CHECK_EQ(wide_value.value().at(1), 0x0000'0123u);
        CHECK_EQ(wide_value.to_string(), "0x012389abcdef"sv);
        CHECK_EQ(::std::format("{}"sv, wide_value), "0x012389abcdef"sv);
        CHECK_EQ(word_aligned_hex.to_string(), "0x0000012389abcdef"sv);
        CHECK_EQ(word_aligned_bin.to_string(), "0b10001001101010111100110111101111"sv);

        ::VlWide<2> slice_data{0x89ab'cdefu, 0x0000'0123u};
        const ::verilator_utils::vector_slice<::VlWide<2>> slice{slice_data, 47, 0};
        CHECK(slice == wide_value);

        ::QData data{0x0000'0123'89ab'cdefu};
        ::verilator_utils::format_wrapper<::std::uint64_t> comparison_value{0x89ab'cdefu,
                                                                            32,
                                                                            ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::QData> low_slice{data, 31, 0, ::verilator_utils::data_format::dec_unsigned};
        CHECK_EQ(low_slice <=> comparison_value, ::std::partial_ordering::equivalent);
        CHECK(low_slice == comparison_value);
    }

    TEST_CASE("format wrapper equality compares values across scalar and wide types")
    {
        const ::verilator_utils::format_wrapper<::std::uint64_t> unsigned_value{166u,
                                                                                8,
                                                                                ::verilator_utils::data_format::dec_unsigned};
        ::verilator_utils::format_wrapper<::std::uint64_t> same_value{166u, 8, ::verilator_utils::data_format::dec_unsigned};
        ::verilator_utils::format_wrapper<::std::uint64_t> different_value{167u, 8, ::verilator_utils::data_format::dec_unsigned};
        CHECK(unsigned_value == same_value);
        CHECK_FALSE(unsigned_value == different_value);

        // 不同底层类型按存储值比较
        ::verilator_utils::format_wrapper<::std::int64_t> signed_value{-90, 8, ::verilator_utils::data_format::dec_signed};
        CHECK_FALSE(unsigned_value == signed_value);
        CHECK(signed_value ==
              ::verilator_utils::format_wrapper<::std::int64_t>{-90, 8, ::verilator_utils::data_format::dec_signed});

        // 宽度不同直接报错
        CHECK_THROWS_AS(
            (void)(unsigned_value ==
                   ::verilator_utils::format_wrapper<::std::uint64_t>{166u, 16, ::verilator_utils::data_format::dec_unsigned}),
            ::verilator_utils::assertion_error);

        // bool与整数按存储值比较
        const ::verilator_utils::format_wrapper<bool> boolean_value{true, 1, ::verilator_utils::data_format::boolean};
        CHECK(boolean_value ==
              ::verilator_utils::format_wrapper<::std::uint64_t>{1u, 1, ::verilator_utils::data_format::dec_unsigned});
        CHECK_FALSE(boolean_value ==
                    ::verilator_utils::format_wrapper<::std::uint64_t>{0u, 1, ::verilator_utils::data_format::dec_unsigned});

        // VlWide之间按存储内容比较
        const ::VlWide<2> wide_low{0x89ab'cdefu, 0x0000'0123u};
        const ::VlWide<2> wide_high_word_different{0x89ab'cdefu, 0x0000'0124u};
        ::verilator_utils::format_wrapper<::VlWide<2>> wide_value{wide_low, 48};
        ::verilator_utils::format_wrapper<::VlWide<2>> same_wide_value{wide_low, 48};
        ::verilator_utils::format_wrapper<::VlWide<2>> different_wide_value{wide_high_word_different, 48};
        CHECK(wide_value == same_wide_value);
        CHECK_FALSE(wide_value == different_wide_value);

        // VlWide与标量双向比较
        ::verilator_utils::format_wrapper<::std::uint64_t> matching_scalar{0x0123'89ab'cdefu,
                                                                           48,
                                                                           ::verilator_utils::data_format::hex};
        ::verilator_utils::format_wrapper<::std::uint64_t> missing_high_word{0x89ab'cdefu,
                                                                             48,
                                                                             ::verilator_utils::data_format::hex};
        CHECK(wide_value == matching_scalar);
        CHECK(matching_scalar == wide_value);
        CHECK_FALSE(wide_value == missing_high_word);
        CHECK_FALSE(missing_high_word == wide_value);

        // 低字非零、高字为零时仍按64位合并值比较
        const ::VlWide<2> low_word_only{0x0000'00a5u, 0u};
        const ::verilator_utils::format_wrapper<::VlWide<2>> low_wide_value{low_word_only, 8};
        CHECK(low_wide_value ==
              ::verilator_utils::format_wrapper<::std::uint64_t>{0xa5u, 8, ::verilator_utils::data_format::hex});
        CHECK_FALSE(low_wide_value ==
                    ::verilator_utils::format_wrapper<::std::uint64_t>{0xa6u, 8, ::verilator_utils::data_format::hex});

        // 单字VlWide与标量比较
        const ::VlWide<1> single_word{0x0000'00a5u};
        const ::verilator_utils::format_wrapper<::VlWide<1>> single_word_value{single_word, 8};
        CHECK(single_word_value ==
              ::verilator_utils::format_wrapper<::std::uint64_t>{0xa5u, 8, ::verilator_utils::data_format::hex});
    }

    TEST_CASE("format wrapper compares integer values with strong ordering")
    {
        constexpr ::verilator_utils::format_wrapper<::std::uint64_t> constant_low{10u,
                                                                                  8,
                                                                                  ::verilator_utils::data_format::dec_unsigned};
        constexpr ::verilator_utils::format_wrapper<::std::uint64_t> constant_high{11u,
                                                                                   8,
                                                                                   ::verilator_utils::data_format::dec_unsigned};
        constexpr static ::VlWide<2> constant_wide{0xabu, 0u};
        static_assert(constant_low == constant_low);  // NOLINT(misc-redundant-expression)
        static_assert(!(constant_low == constant_high));
        static_assert(::verilator_utils::format_wrapper<::VlWide<2>>{constant_wide, 8} ==
                      ::verilator_utils::format_wrapper<::VlWide<2>>{constant_wide, 8});
        static_assert(::verilator_utils::format_wrapper<::VlWide<2>>{constant_wide, 8} ==
                      ::verilator_utils::format_wrapper<::std::uint64_t>{0xabu, 8, ::verilator_utils::data_format::hex});

        const ::verilator_utils::format_wrapper<::std::uint64_t> lower{10u, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::format_wrapper<::std::uint64_t> equal{10u, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::format_wrapper<::std::uint64_t> higher{11u, 8, ::verilator_utils::data_format::dec_unsigned};
        static_assert(::std::same_as<decltype(lower <=> higher), ::std::strong_ordering>);
        CHECK_LT(lower, higher);
        CHECK_LE(lower, equal);
        CHECK_GE(higher, lower);
        CHECK_GT(higher, lower);
        CHECK_EQ(lower <=> higher, ::std::strong_ordering::less);
        CHECK_EQ(lower <=> equal, ::std::strong_ordering::equivalent);

        // 有符号和无符号混合比较按数值语义进行
        const ::verilator_utils::format_wrapper<::std::int64_t> negative{-5, 8, ::verilator_utils::data_format::dec_signed};
        const ::verilator_utils::format_wrapper<::std::uint64_t> positive{5u, 8, ::verilator_utils::data_format::dec_unsigned};
        CHECK_LT(negative, positive);
        CHECK_GT(positive, negative);
        CHECK_EQ(negative <=> positive, ::std::strong_ordering::less);

        // 位相同但数值不同的混合符号值：相等与三路比较必须保持一致
        const ::verilator_utils::format_wrapper<::std::int64_t> negative_one{-1, 64, ::verilator_utils::data_format::dec_signed};
        ::verilator_utils::format_wrapper<::std::uint64_t> all_ones{0xffff'ffff'ffff'ffffu,
                                                                    64,
                                                                    ::verilator_utils::data_format::dec_unsigned};
        CHECK_FALSE(negative_one == all_ones);
        CHECK_EQ(negative_one <=> all_ones, ::std::strong_ordering::less);
    }

    TEST_CASE("format wrapper compares floating point values with partial ordering")
    {
        const ::verilator_utils::format_wrapper<double> finite{1.5, 64, ::verilator_utils::data_format::real_double()};
        const ::verilator_utils::format_wrapper<double> larger{2.5, 64, ::verilator_utils::data_format::real_double()};
        const ::verilator_utils::format_wrapper<double> nan{::std::numeric_limits<double>::quiet_NaN(),
                                                            64,
                                                            ::verilator_utils::data_format::real_double()};

        static_assert(::std::same_as<decltype(finite <=> larger), ::std::partial_ordering>);
        CHECK_LT(finite, larger);
        CHECK_GT(larger, finite);
        CHECK_EQ(finite <=> ::verilator_utils::format_wrapper<double>{1.5, 64, ::verilator_utils::data_format::real_double()},
                 ::std::partial_ordering::equivalent);
        CHECK_EQ(nan <=> finite, ::std::partial_ordering::unordered);

        // float与double互比
        const ::verilator_utils::format_wrapper<float> float_value{1.5F, 32, ::verilator_utils::data_format::real_float()};
        CHECK_EQ(float_value <=> finite, ::std::partial_ordering::equivalent);

        // 整数与浮点互比时整数值提升为浮点数
        const ::verilator_utils::format_wrapper<::std::uint64_t> integer_value{3u,
                                                                               8,
                                                                               ::verilator_utils::data_format::dec_unsigned};
        CHECK_EQ(integer_value <=> finite, ::std::partial_ordering::greater);
        CHECK_EQ(finite <=> integer_value, ::std::partial_ordering::less);
    }

    TEST_CASE("format wrapper rejects three way comparison for unsupported formats")
    {
        const ::verilator_utils::format_wrapper<::std::uint64_t> hex_value{0xau, 8, ::verilator_utils::data_format::hex};
        const ::verilator_utils::format_wrapper<::std::uint64_t> bin_value{0xau, 8, ::verilator_utils::data_format::bin};
        const ::verilator_utils::format_wrapper<bool> boolean_value{true, 1, ::verilator_utils::data_format::boolean};

        CHECK_THROWS_AS((void)(hex_value <=> hex_value), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((void)(bin_value <=> bin_value), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((void)(boolean_value <=> boolean_value), ::verilator_utils::assertion_error);

        // 相等比较不受影响
        CHECK(hex_value == ::verilator_utils::format_wrapper<::std::uint64_t>{0xau, 8, ::verilator_utils::data_format::hex});
        CHECK(boolean_value == ::verilator_utils::format_wrapper<bool>{true, 1, ::verilator_utils::data_format::boolean});
    }

    TEST_CASE("approx stores tolerances and rejects invalid ones")
    {
        static_assert(::std::same_as<::verilator_utils::approx<::std::uint64_t>::value_type, ::std::uint64_t>);

        // 构造函数与访问器一致地保存误差范围
        const ::verilator_utils::approx<::std::uint64_t> unsigned_tolerance{4zu, 0.25};
        CHECK_EQ(unsigned_tolerance.atol(), 4zu);
        CHECK_EQ(unsigned_tolerance.rtol(), 0.25);

        ::verilator_utils::approx<::std::int64_t> signed_tolerance{4z, 0.5};
        CHECK_EQ(signed_tolerance.atol(), 4z);
        CHECK_EQ(signed_tolerance.rtol(), 0.5);

        constexpr ::verilator_utils::approx<double> real_tolerance{0.5, 0.125};
        static_assert(real_tolerance.atol() == 0.5);
        static_assert(real_tolerance.rtol() == 0.125);

        // 误差范围可以修改，修改立即参与比较
        signed_tolerance.set_atol(0z);
        signed_tolerance.set_rtol(0.0);
        CHECK_EQ(signed_tolerance.atol(), 0z);
        CHECK_EQ(signed_tolerance.rtol(), 0.0);
        CHECK(signed_tolerance(10z) == 10z);
        CHECK_FALSE(signed_tolerance(10z) == 11z);
        signed_tolerance.set_atol(1z);
        CHECK(signed_tolerance(10z) == 11z);

        // 越界的误差范围被断言拒绝
        CHECK_THROWS_AS((::verilator_utils::approx<::std::int64_t>{-1z, 0.5}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::approx<::std::int64_t>{0z, -0.5}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::approx<::std::int64_t>{0z, 1.5}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::approx<double>{::std::numeric_limits<double>::quiet_NaN(), 0.5}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::approx<double>{0.0, ::std::numeric_limits<double>::quiet_NaN()}),
                        ::verilator_utils::assertion_error);

        ::verilator_utils::approx<double> mutable_tolerance{1.0, 0.5};
        CHECK_THROWS_AS(mutable_tolerance.set_atol(-1.0), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(mutable_tolerance.set_rtol(-0.1), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(mutable_tolerance.set_rtol(1.1), ::verilator_utils::assertion_error);

        // 边界值0和1合法
        CHECK_EQ(::verilator_utils::approx<::std::uint64_t>{0zu, 0.0}.rtol(), 0.0);
        CHECK_EQ(::verilator_utils::approx<::std::uint64_t>{0zu, 1.0}.rtol(), 1.0);

        // 未携带自定义消息的断言失败使用默认消息
        CHECK_THROWS_WITH_AS((::verilator_utils::approx<::std::int64_t>{-1z, 0.5}),
                             ::doctest::Contains{"断言失败"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("approx compares unsigned values with absolute and relative tolerance")
    {
        // 只配置绝对误差：差值不大于绝对误差即相等
        constexpr ::verilator_utils::approx<::std::uint64_t> absolute{4zu, 0.0};
        static_assert(absolute(10zu) == 10zu);
        static_assert(absolute(10zu) == 14zu);     // 差值恰好等于绝对误差
        static_assert(!(absolute(10zu) == 15zu));  // 超出绝对误差且未配置相对误差
        static_assert(absolute(14zu) == 10zu);     // 交换操作数结论不变
        static_assert(absolute(0zu) == 4zu);
        static_assert(!(absolute(0zu) == 5zu));

        // 只配置相对误差：基准取两个操作数中绝对值较大者
        constexpr ::verilator_utils::approx<::std::uint64_t> relative{0zu, 0.5};
        static_assert(relative(100zu) == 100zu);
        static_assert(relative(100zu) == 50zu);  // 差值恰好为较大值的50%
        static_assert(!(relative(100zu) == 49zu));
        static_assert(relative(0zu) == 0zu);
        static_assert(!(relative(0zu) == 1zu));                                             // 基准与差值相同时相对误差不足以覆盖
        static_assert(::verilator_utils::approx<::std::uint64_t>{0zu, 1.0}(100zu) == 0zu);  // 相对误差为1时容忍100%误差

        // 绝对误差与相对误差取范围更大者
        constexpr ::verilator_utils::approx<::std::uint64_t> combined{10zu, 0.01};
        static_assert(combined(20zu) == 25zu);  // 小值由绝对误差覆盖
        static_assert(!(combined(20zu) == 31zu));
        static_assert(combined(1'000'000zu) == 1'005'000zu);  // 大值由相对误差覆盖
        static_assert(!(combined(1'000'000zu) == 1'020'000zu));

        // 无符号差值不经过减法回绕
        constexpr ::verilator_utils::approx<::std::uint64_t> exact{1zu, 0.0};
        static_assert(exact(::std::numeric_limits<::std::uint64_t>::max()) ==
                      ::std::numeric_limits<::std::uint64_t>::max() - 1zu);
        static_assert(!(exact(::std::numeric_limits<::std::uint64_t>::max()) == 0zu));

        // 运行时路径与常量求值路径结论一致
        CHECK(absolute(10zu) == 14zu);
        CHECK_FALSE(absolute(10zu) == 15zu);
    }

    TEST_CASE("approx compares signed values with absolute and relative tolerance")
    {
        // 绝对误差比较的是差值的绝对值而非有符号结果
        constexpr ::verilator_utils::approx<::std::int64_t> absolute{2z, 0.0};
        static_assert(absolute(-5z) == -5z);
        static_assert(absolute(-5z) == -3z);
        static_assert(absolute(-5z) == -7z);  // 差值方向不影响比较结果
        static_assert(!(absolute(-5z) == -8z));
        static_assert(!(absolute(-5z) == 5z));  // 跨越零点时差值被放大

        // 相对误差以绝对值较大者为基准
        constexpr ::verilator_utils::approx<::std::int64_t> relative{0z, 0.5};
        static_assert(relative(-100z) == -100z);
        static_assert(relative(-100z) == -50z);  // 差值恰好为较大值的50%
        static_assert(relative(-100z) == -150z);
        static_assert(!(relative(-100z) == -49z));
        static_assert(::verilator_utils::approx<::std::int64_t>{0z, 1.0}(-100z) == 0z);  // 跨符号的100%误差

        // 零误差时只有完全相等才成立
        constexpr ::verilator_utils::approx<::std::int64_t> exact{0z, 0.0};
        static_assert(exact(0z) == 0z);
        static_assert(!(exact(0z) == 1z));
        static_assert(!(exact(0z) == -1z));

        // 极值处的差值超出int64表示范围，不能因有符号溢出而误判为相等
        constexpr static auto minimum{::std::numeric_limits<::std::int64_t>::min()};
        constexpr static auto maximum{::std::numeric_limits<::std::int64_t>::max()};
        static_assert(!(exact(minimum) == maximum));
        static_assert(!(exact(maximum) == minimum));
        static_assert(
            !(::verilator_utils::approx<::std::int64_t>{maximum, 0.0}(minimum) == maximum));       // 最大合法绝对误差也不足以覆盖
        static_assert(!(::verilator_utils::approx<::std::int64_t>{0z, 1.0}(minimum) == maximum));  // 100%相对误差也不足以覆盖

        // 极值附近的差值仍然正确；运行时执行以便sanitizer捕获有符号溢出
        constexpr ::verilator_utils::approx<::std::int64_t> unit{1z, 0.0};
        static_assert(unit(minimum) == minimum + 1z);
        static_assert(unit(maximum) == maximum - 1z);
        CHECK_FALSE(exact(minimum) == maximum);
        CHECK_FALSE(exact(maximum) == minimum);
        CHECK(unit(minimum) == minimum + 1z);
        CHECK(unit(maximum) == maximum - 1z);
    }

    TEST_CASE("approx compares floating point values with absolute and relative tolerance")
    {
        // 浮点舍入误差由绝对误差覆盖
        constexpr ::verilator_utils::approx<double> rounded{1e-9, 0.0};
        static_assert(rounded(0.1 + 0.2) == 0.3);
        static_assert(!(::verilator_utils::approx<double>{1e-18, 0.0}(0.1 + 0.2) == 0.3));

        // 相对误差随数值量级放大
        constexpr ::verilator_utils::approx<double> relative{0.0, 1e-6};
        static_assert(relative(1.0) == 1.000'000'5);
        static_assert(!(relative(1.0) == 1.000'002));
        static_assert(relative(1'000'000.0) == 1'000'000.5);
        static_assert(!(relative(1'000'000.0) == 1'000'002.0));

        // 相对误差以绝对值较大者为基准，符号参与绝对值计算
        constexpr ::verilator_utils::approx<double> symmetric{0.0, 0.5};
        static_assert(symmetric(1.0) == 0.5);  // 差值恰好为较大值的50%
        static_assert(!(symmetric(1.0) == 0.4));
        static_assert(symmetric(-1.0) == -0.5);
        static_assert(!(symmetric(1.0) == -0.5));
        static_assert(::verilator_utils::approx<double>{1e-9, 0.0}(-0.0) == 0.0);  // 有符号零

        // NaN不满足任何误差范围，且不能在常量求值中构造NaN，只能运行时检查
        constexpr auto nan{::std::numeric_limits<double>::quiet_NaN()};
        CHECK_FALSE(symmetric(nan) == nan);
        CHECK_FALSE(symmetric(1.0) == nan);
        CHECK_FALSE(symmetric(nan) == 1.0);
        CHECK_EQ(symmetric(nan) <=> nan, ::std::partial_ordering::unordered);

        // 相同无穷大必须相等，此前的实现因inf-inf产生NaN而误判为不等
        constexpr auto infinity{::std::numeric_limits<double>::infinity()};
        constexpr ::verilator_utils::approx<double> exact{0.0, 0.0};
        static_assert(exact(infinity) == infinity);
        static_assert(exact(-infinity) == -infinity);
        static_assert((exact(infinity) <=> infinity) == ::std::partial_ordering::equivalent);

        // 异号无穷大与有限值不能判等，该路径包含NaN算术因此只能运行时检查
        CHECK_FALSE(exact(infinity) == -infinity);
        CHECK_FALSE(exact(1.0) == infinity);
        CHECK_FALSE(exact(infinity) == 1.0);
    }

    TEST_CASE("approx comparison supports three way comparison")
    {
        constexpr ::verilator_utils::approx<::std::uint64_t> unsigned_tolerance{4zu, 0.0};
        static_assert(::std::same_as<decltype(unsigned_tolerance(10zu) <=> 11zu), ::std::strong_ordering>);
        static_assert((unsigned_tolerance(10zu) <=> 11zu) == ::std::strong_ordering::equivalent);  // 容差内视为等价
        static_assert((unsigned_tolerance(10zu) <=> 14zu) == ::std::strong_ordering::equivalent);
        static_assert((unsigned_tolerance(10zu) <=> 15zu) == ::std::strong_ordering::less);
        static_assert((unsigned_tolerance(10zu) <=> 5zu) == ::std::strong_ordering::greater);
        static_assert((15zu <=> unsigned_tolerance(10zu)) == ::std::strong_ordering::greater);  // 反向比较

        constexpr ::verilator_utils::approx<double> real_tolerance{1e-9, 0.0};
        static_assert(::std::same_as<decltype(real_tolerance(1.0) <=> 2.0), ::std::partial_ordering>);
        static_assert((real_tolerance(0.1 + 0.2) <=> 0.3) == ::std::partial_ordering::equivalent);
        static_assert((real_tolerance(1.0) <=> 2.0) == ::std::partial_ordering::less);
        static_assert((real_tolerance(2.0) <=> 1.0) == ::std::partial_ordering::greater);

        // 三路比较与相等比较一致：容差内既不小于也不大于
        static_assert(unsigned_tolerance(10zu) == 14zu);
        static_assert(unsigned_tolerance(10zu) <= 14zu);
        static_assert(unsigned_tolerance(10zu) >= 14zu);
        static_assert(!(unsigned_tolerance(10zu) < 14zu));
        static_assert(!(unsigned_tolerance(10zu) > 14zu));
        static_assert(unsigned_tolerance(10zu) < 15zu);
        static_assert(unsigned_tolerance(10zu) > 5zu);
    }

    TEST_CASE("approx and its comparison objects support formatting")
    {
        ::verilator_utils::approx<::std::uint64_t> unsigned_tolerance{4zu, 0.25};
        CHECK_EQ(::std::format("{}"sv, unsigned_tolerance), "{atol: 4, rtol: 0.25}"sv);
        CHECK_EQ(::std::string{::doctest::StringMaker<decltype(unsigned_tolerance)>::convert(unsigned_tolerance).c_str()},
                 "{atol: 4, rtol: 0.25}"sv);

        auto unsigned_comparison{unsigned_tolerance(10zu)};
        CHECK_EQ(unsigned_comparison.value, 10zu);
        CHECK_EQ(unsigned_comparison.atol, 4zu);
        CHECK_EQ(unsigned_comparison.rtol, 0.25);
        CHECK_EQ(::std::format("{}"sv, unsigned_comparison), "10"sv);
        CHECK_EQ(::std::format("{:#}"sv, unsigned_comparison), "{value: 10, atol: 4, rtol: 0.25}"sv);
        // 嵌套参数动态选择是否输出详细信息
        CHECK_EQ(::std::format("{:{}}"sv, unsigned_comparison, false), "10"sv);
        CHECK_EQ(::std::format("{:{}}"sv, unsigned_comparison, true), "{value: 10, atol: 4, rtol: 0.25}"sv);
        CHECK_EQ(::std::string{::doctest::StringMaker<decltype(unsigned_comparison)>::convert(unsigned_comparison).c_str()},
                 "10"sv);

        ::verilator_utils::approx<::std::int64_t> signed_tolerance{4z, 0.5};
        CHECK_EQ(::std::format("{}"sv, signed_tolerance), "{atol: 4, rtol: 0.5}"sv);
        auto signed_comparison{signed_tolerance(-10z)};
        CHECK_EQ(::std::format("{}"sv, signed_comparison), "-10"sv);
        CHECK_EQ(::std::format("{:#}"sv, signed_comparison), "{value: -10, atol: 4, rtol: 0.5}"sv);

        ::verilator_utils::approx<double> real_tolerance{0.5, 0.125};
        CHECK_EQ(::std::format("{}"sv, real_tolerance), "{atol: 0.5, rtol: 0.125}"sv);
        auto real_comparison{real_tolerance(1.5)};
        CHECK_EQ(::std::format("{}"sv, real_comparison), "1.5"sv);
        CHECK_EQ(::std::format("{:#}"sv, real_comparison), "{value: 1.5, atol: 0.5, rtol: 0.125}"sv);

        // 与doctest断言直接配合使用时，容差对象自身作为比较的右操作数
        CHECK_EQ(unsigned_tolerance(10zu), 11zu);
        CHECK_EQ(real_tolerance(1.5), 1.6);

        // 不支持的格式符被拒绝
        CHECK_THROWS_AS(static_cast<void>(::std::vformat("{:x}"sv, ::std::make_format_args(unsigned_tolerance))),
                        ::std::format_error);
        CHECK_THROWS_AS(static_cast<void>(::std::vformat("{:x}"sv, ::std::make_format_args(unsigned_comparison))),
                        ::std::format_error);
        // 嵌套参数不是bool时被拒绝
        const int non_bool_flag{1};
        CHECK_THROWS_AS(static_cast<void>(::std::vformat("{:{}}"sv, ::std::make_format_args(unsigned_comparison, non_bool_flag))),
                        ::std::format_error);
        // 嵌套参数只支持自动编号的{}，其它写法在解析阶段被拒绝
        CHECK_THROWS_AS(static_cast<void>(::std::vformat("{:{x}}"sv, ::std::make_format_args(unsigned_comparison))),
                        ::std::format_error);
    }

    TEST_CASE("bit slice reads writes and formats a single bit")
    {
        ::CData data{0b1010'1010u};
        ::verilator_utils::bit_slice<::CData> bit_one{data, 1};
        ::verilator_utils::bit_slice<::CData> bit_two{data, 2};

        CHECK_EQ(static_cast<::std::uint64_t>(bit_one), 1u);
        CHECK_EQ(static_cast<::std::uint64_t>(bit_two), 0u);
        CHECK_EQ(bit_one.width(), 1u);
        CHECK_EQ(bit_one.to_string(), "1"sv);
        CHECK_EQ(bit_two.to_string(), "0"sv);

        bit_one = 0;
        CHECK_EQ(data, 0b1010'1000u);
        CHECK_EQ(static_cast<::std::uint64_t>(bit_one), 0u);

        bit_two = 1;
        CHECK_EQ(data, 0b1010'1100u);
        CHECK_EQ(static_cast<::std::uint64_t>(bit_two), 1u);
    }

    TEST_CASE("bit slice formats boolean values with boolean format")
    {
        ::CData data{0u};
        ::verilator_utils::bit_slice<::CData> boolean_bit{data, 0, ::verilator_utils::data_format::boolean};

        CHECK_EQ(boolean_bit.to_string(), "false"sv);
        CHECK_EQ(::std::format("{}"sv, boolean_bit), "false"sv);
        boolean_bit = 1;
        CHECK_EQ(data, 1u);
        CHECK_EQ(boolean_bit.to_string(), "true"sv);
        CHECK(boolean_bit == ::verilator_utils::format_wrapper<bool>{true, 1, ::verilator_utils::data_format::boolean});
    }

    TEST_CASE("bit slice compares bit values across scalar and wide types")
    {
        ::CData cdata{0u};
        ::SData sdata{0u};
        ::QData qdata{0u};
        ::verilator_utils::bit_slice<::CData> cbit{cdata, 0};
        ::verilator_utils::bit_slice<::SData> sbit{sdata, 0};
        ::verilator_utils::bit_slice<::QData> qbit{qdata, 0};

        CHECK(cbit == sbit);
        CHECK(cbit == qbit);
        CHECK_EQ(cbit <=> sbit, ::std::strong_ordering::equivalent);
        CHECK_EQ(cbit <=> qbit, ::std::strong_ordering::equivalent);

        cbit = 1;
        CHECK(cbit != sbit);
        CHECK_EQ(cbit <=> sbit, ::std::strong_ordering::greater);
        CHECK_GT(cbit, sbit);
        CHECK_LT(sbit, cbit);

        // VlWide跨字位比较
        ::VlWide<2> wide_data{0u, 0u};
        ::verilator_utils::bit_slice<::VlWide<2>> wide_bit{wide_data, 33};
        CHECK_EQ(wide_bit <=> cbit, ::std::strong_ordering::less);
        CHECK_LT(wide_bit, cbit);
        wide_bit = 1;
        CHECK_EQ(wide_bit <=> cbit, ::std::strong_ordering::equivalent);
        CHECK(wide_bit == cbit);
    }

    TEST_CASE("bit slice compares with format wrappers")
    {
        ::CData data{1u};
        ::verilator_utils::bit_slice<::CData> bit{data, 0};

        CHECK(bit == ::verilator_utils::format_wrapper<::std::uint64_t>{1u, 1, ::verilator_utils::data_format::dec_unsigned});
        CHECK(::verilator_utils::format_wrapper<::std::uint64_t>{1u, 1, ::verilator_utils::data_format::dec_unsigned} == bit);
        CHECK_FALSE(bit ==
                    ::verilator_utils::format_wrapper<::std::uint64_t>{0u, 1, ::verilator_utils::data_format::dec_unsigned});
        CHECK(bit == ::verilator_utils::format_wrapper<bool>{true, 1, ::verilator_utils::data_format::boolean});

        CHECK_EQ(bit <=> ::verilator_utils::format_wrapper<::std::uint64_t>{0u, 1, ::verilator_utils::data_format::dec_unsigned},
                 ::std::strong_ordering::greater);
        CHECK_EQ(::verilator_utils::format_wrapper<::std::uint64_t>{1u, 1, ::verilator_utils::data_format::dec_unsigned} <=> bit,
                 ::std::strong_ordering::equivalent);
        CHECK_GT(bit, ::verilator_utils::format_wrapper<::std::uint64_t>{0u, 1, ::verilator_utils::data_format::dec_unsigned});

        // 宽度必须为1
        CHECK_THROWS_AS(
            (void)(bit ==
                   ::verilator_utils::format_wrapper<::std::uint64_t>{1u, 2, ::verilator_utils::data_format::dec_unsigned}),
            ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(
            (void)(bit <=>
                   ::verilator_utils::format_wrapper<::std::uint64_t>{1u, 2, ::verilator_utils::data_format::dec_unsigned}),
            ::verilator_utils::assertion_error);

        // 布尔格式的位切片不支持三路比较，但相等比较可用
        ::CData boolean_data{1u};
        const ::verilator_utils::bit_slice<::CData> boolean_bit{boolean_data, 0, ::verilator_utils::data_format::boolean};
        CHECK_THROWS_AS((void)(boolean_bit <=> bit), ::verilator_utils::assertion_error);
        CHECK(boolean_bit == bit);
    }

    TEST_CASE("bit slice dumps current value and format")
    {
        ::CData data{1u};
        const ::verilator_utils::bit_slice<::CData> unsigned_bit{data, 0};
        ::verilator_utils::bit_slice<::CData> boolean_bit{data, 0, ::verilator_utils::data_format::boolean};

        const auto unsigned_dump{unsigned_bit.dump()};
        const auto boolean_dump{boolean_bit.dump<bool>()};
        auto [width, format]{boolean_bit.dump_format()};

        static_assert(::std::same_as<decltype(unsigned_dump), const ::verilator_utils::format_wrapper<::std::uint64_t>>);
        static_assert(::std::same_as<decltype(boolean_dump), const ::verilator_utils::format_wrapper<bool>>);
        CHECK_EQ(unsigned_dump.value(), 1u);
        CHECK_EQ(unsigned_dump.width(), 1u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::dec_unsigned_t>(unsigned_dump.format()));
        CHECK(boolean_dump.value());
        CHECK_EQ(boolean_dump.to_string(), "true"sv);
        CHECK_EQ(width, 1u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::boolean_t>(format));

        boolean_bit = 0;
        CHECK(boolean_dump.value());
        CHECK_EQ(boolean_dump.to_string(), "true"sv);
    }

    TEST_CASE("bit slice reads and writes bits in every scalar data type")
    {
        ::SData sdata{0x00ffu};
        ::IData idata{0xffff'0000u};
        ::QData qdata{0x0000'0001'0000'0000u};

        ::verilator_utils::bit_slice<::SData> sdata_bit{sdata, 8};
        ::verilator_utils::bit_slice<::IData> idata_bit{idata, 16};
        ::verilator_utils::bit_slice<::QData> qdata_bit{qdata, 32};

        CHECK_EQ(static_cast<::std::uint64_t>(sdata_bit), 0u);
        sdata_bit = 1;
        CHECK_EQ(sdata, 0x01ffu);
        CHECK_EQ(static_cast<::std::uint64_t>(sdata_bit), 1u);

        CHECK_EQ(static_cast<::std::uint64_t>(idata_bit), 1u);
        idata_bit = 0;
        CHECK_EQ(idata, 0xfffe'0000u);
        CHECK_EQ(static_cast<::std::uint64_t>(idata_bit), 0u);

        CHECK_EQ(static_cast<::std::uint64_t>(qdata_bit), 1u);
        qdata_bit = 0;
        CHECK_EQ(qdata, 0u);
        CHECK_EQ(qdata_bit.to_string(), "0"sv);
    }

    TEST_CASE("bit slice reads and writes wide data word boundaries")
    {
        ::VlWide<2> data{0x0000'0000u, 0x0000'0002u};
        ::verilator_utils::bit_slice<::VlWide<2>> bit_thirty_one{data, 31};
        ::verilator_utils::bit_slice<::VlWide<2>> bit_thirty_two{data, 32};
        ::verilator_utils::bit_slice<::VlWide<2>> bit_thirty_three{data, 33};

        CHECK_EQ(static_cast<::std::uint64_t>(bit_thirty_one), 0u);
        CHECK_EQ(static_cast<::std::uint64_t>(bit_thirty_two), 0u);
        CHECK_EQ(static_cast<::std::uint64_t>(bit_thirty_three), 1u);

        bit_thirty_one = 1;
        bit_thirty_two = 1;
        bit_thirty_three = 0;

        CHECK_EQ(data.at(0), 0x8000'0000u);
        CHECK_EQ(data.at(1), 0x0000'0001u);
        CHECK_EQ(bit_thirty_one.to_string(), "1"sv);
        CHECK_EQ(bit_thirty_three.to_string(), "0"sv);
    }

    TEST_CASE("vector slice reads scalar ranges and individual bits")
    {
        ::IData data{0x1234'5678u};
        const ::verilator_utils::vector_slice<::IData> byte_slice{data, 15, 8};
        const ::verilator_utils::vector_slice<::IData> low_nibble{data, 3, 0};

        CHECK_EQ(byte_slice.width(), 8u);
        CHECK_EQ(static_cast<::std::uint64_t>(byte_slice), 0x56u);
        CHECK_EQ(byte_slice.to_string(), "0x56"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(low_nibble), 0x8u);
        CHECK_EQ(low_nibble.to_string(), "0x8"sv);

        CHECK_EQ(static_cast<::std::uint64_t>(byte_slice[0]), 0u);
        CHECK_EQ(static_cast<::std::uint64_t>(byte_slice[1]), 1u);
        CHECK_EQ(static_cast<::std::uint64_t>(byte_slice[3, 0]), 0x6u);
    }

    TEST_CASE("vector slice formats binary and integer values")
    {
        ::CData data{0b1010'0110u};
        ::verilator_utils::vector_slice<::CData> binary{data, 8, ::verilator_utils::data_format::bin};
        const ::verilator_utils::vector_slice<::CData> unsigned_value{data, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> signed_value{data, 8, ::verilator_utils::data_format::dec_signed};

        CHECK_EQ(binary.format().index(), 2u);
        CHECK_EQ(binary.to_string(), "0b10100110"sv);
        CHECK_EQ(::std::format("{}"sv, binary), "0b10100110"sv);
        CHECK_EQ(::std::get<::std::uint64_t>(binary.to_underlying()), 0xa6u);
        CHECK_EQ(unsigned_value.to_string(), "166"sv);
        CHECK_EQ(::std::get<::std::uint64_t>(unsigned_value.to_underlying()), 166u);
        CHECK_EQ(signed_value.to_string(), "-90"sv);
        CHECK_EQ(::std::get<::std::int64_t>(signed_value.to_underlying()), -90);
    }

    TEST_CASE("vector slice formats boolean values")
    {
        ::CData data{1u};
        ::verilator_utils::vector_slice<::CData> bool_value{data, 1, ::verilator_utils::data_format::boolean};

        CHECK_EQ(::std::get<bool>(bool_value.to_underlying()), true);
        CHECK_EQ(bool_value.to_string(), "true"sv);
        CHECK_EQ(::std::format("{}"sv, bool_value), "true"sv);

        data = 0;  // NOLINT(clang-analyzer-deadcode.DeadStores)
        CHECK_EQ(bool_value.to_string(), "false"sv);
    }

    TEST_CASE("vector slice formats floating point values")
    {
        ::IData float_data{::std::bit_cast<::std::uint32_t>(1.5F)};
        ::QData double_data{::std::bit_cast<::std::uint64_t>(-2.25)};
        const ::verilator_utils::vector_slice<::IData> float_value{float_data, 32, ::verilator_utils::data_format::real_float()};
        const ::verilator_utils::vector_slice<::QData> double_value{double_data,
                                                                    64,
                                                                    ::verilator_utils::data_format::real_double()};
        const ::verilator_utils::vector_slice<::IData> hex_float_value{float_data,
                                                                       32,
                                                                       ::verilator_utils::data_format::real_float(true)};

        CHECK_EQ(::std::get<float>(float_value.to_underlying()), 1.5F);
        CHECK_EQ(float_value.to_string(), "1.5"sv);
        CHECK_EQ(::std::get<double>(double_value.to_underlying()), -2.25);
        CHECK_EQ(double_value.to_string(), "-2.25"sv);
        CHECK_EQ(hex_float_value.to_string(), "1.8p+0"sv);
    }

    TEST_CASE("vector slice formats fixed point values")
    {
        ::CData unsigned_data{0b0110u};
        ::CData signed_data{0b1110u};
        ::CData sign_magnitude_data{0b1101u};

        const ::verilator_utils::vector_slice<::CData> unsigned_value{unsigned_data,
                                                                      4,
                                                                      ::verilator_utils::data_format::unsigned_fixed_point(2, 2)};
        const ::verilator_utils::vector_slice<::CData> signed_value{signed_data,
                                                                    4,
                                                                    ::verilator_utils::data_format::signed_fixed_point(2, 1)};
        const ::verilator_utils::vector_slice<::CData> sign_magnitude_value{
            sign_magnitude_data,
            4,
            ::verilator_utils::data_format::sign_mag_fixed_point(2, 1)};

        CHECK_EQ(::std::get<double>(unsigned_value.to_underlying()), 1.5);
        CHECK_EQ(unsigned_value.to_string(), "1.5"sv);
        CHECK_EQ(::std::get<double>(signed_value.to_underlying()), -1.0);
        CHECK_EQ(signed_value.to_string(), "-1"sv);
        CHECK_EQ(::std::get<double>(sign_magnitude_value.to_underlying()), -2.5);
        CHECK_EQ(sign_magnitude_value.to_string(), "-2.5"sv);
    }

    TEST_CASE("vector slice dumps values represented by scalar formats")
    {
        ::CData unsigned_data{166u};
        ::CData signed_data{0xa6u};
        ::IData float_data{::std::bit_cast<::std::uint32_t>(1.5F)};
        ::QData double_data{::std::bit_cast<::std::uint64_t>(-2.25)};
        ::CData fixed_point_data{0b0110u};
        ::CData boolean_data{1u};
        const ::verilator_utils::vector_slice<::CData> unsigned_value{unsigned_data,
                                                                      8,
                                                                      ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> signed_value{signed_data, 8, ::verilator_utils::data_format::dec_signed};
        const ::verilator_utils::vector_slice<::IData> float_value{float_data, 32, ::verilator_utils::data_format::real_float()};
        const ::verilator_utils::vector_slice<::QData> double_value{double_data,
                                                                    64,
                                                                    ::verilator_utils::data_format::real_double()};
        const ::verilator_utils::vector_slice<::CData> fixed_point_value{
            fixed_point_data,
            4,
            ::verilator_utils::data_format::unsigned_fixed_point(2, 2)};
        const ::verilator_utils::vector_slice<::CData> boolean_value{boolean_data, 1, ::verilator_utils::data_format::boolean};

        const auto unsigned_dump{unsigned_value.dump()};
        const auto signed_dump{signed_value.dump<::std::int64_t>()};
        const auto float_dump{float_value.dump<float>()};
        const auto double_dump{double_value.dump<double>()};
        const auto fixed_point_dump{fixed_point_value.dump<double>()};
        const auto boolean_dump{boolean_value.dump<bool>()};

        CHECK_EQ(unsigned_dump.value(), 166u);
        CHECK_EQ(unsigned_dump.to_string(), "166"sv);
        CHECK_EQ(signed_dump.value(), -90);
        CHECK_EQ(signed_dump.to_string(), "-90"sv);
        CHECK_EQ(float_dump.value(), 1.5F);
        CHECK_EQ(float_dump.to_string(), "1.5"sv);
        CHECK_EQ(double_dump.value(), -2.25);
        CHECK_EQ(double_dump.to_string(), "-2.25"sv);
        CHECK_EQ(fixed_point_dump.value(), 1.5);
        CHECK_EQ(fixed_point_dump.to_string(), "1.5"sv);
        CHECK(boolean_dump.value());
        CHECK_EQ(boolean_dump.to_string(), "true"sv);

        unsigned_data = 0;  // NOLINT(clang-analyzer-deadcode.DeadStores)
        CHECK_EQ(unsigned_dump.value(), 166u);
        CHECK_EQ(unsigned_dump.to_string(), "166"sv);
    }

    TEST_CASE("vector slice formats FSM enum values and reports invalid states")
    {
        using enum_format = ::verilator_utils::data_format::fsm_enum_t;
        enum_format format{
            {::std::string{"idle"sv}, ::std::string{"start"sv}, ::std::string{"run"sv}}
        };
        ::CData valid_data{0b10u};
        ::CData invalid_data{0b11u};
        ::verilator_utils::vector_slice<::CData> valid_value{valid_data, 2, format};
        const ::verilator_utils::vector_slice<::CData> invalid_value{invalid_data, 2, format};

        CHECK_EQ(::std::get<::std::uint64_t>(valid_value.to_underlying()), 2u);
        CHECK(valid_value.is_valid());
        CHECK_EQ(valid_value.to_string(), "run"sv);
        CHECK_EQ(::std::format("{}"sv, valid_value), "run"sv);
        CHECK_FALSE(invalid_value.is_valid());
        CHECK_EQ(invalid_value.to_string(), "\"invalid enum: 3\""sv);
    }

    TEST_CASE("FSM enum accepts minimum width for power of two state counts")
    {
        using enum_format = ::verilator_utils::data_format::fsm_enum_t;
        enum_format format{
            {::std::string{"idle"sv}, ::std::string{"read"sv}, ::std::string{"write"sv}, ::std::string{"done"sv}}
        };
        ::CData data{0b11u};
        const ::verilator_utils::vector_slice<::CData> value{data, 2, format};

        CHECK_EQ(format.min_width(), 2u);
        CHECK(value.is_valid());
        CHECK_EQ(value.to_string(), "done"sv);
    }

    TEST_CASE("FSM enum format is preserved by narrower nested slices")
    {
        using enum_format = ::verilator_utils::data_format::fsm_enum_t;
        ::CData data{0b101u};
        const ::verilator_utils::vector_slice<::CData> value{
            data,
            3,
            enum_format{{::std::string{"idle"sv}, ::std::string{"read"sv}, ::std::string{"write"sv}, ::std::string{"done"sv}}}};
        const auto nested{value[1, 0]};

        CHECK_EQ(nested.width(), 2u);
        CHECK(nested.is_valid());
        CHECK_EQ(nested.to_string(), "read"sv);
    }

    TEST_CASE("vector slice compares integer formats with underlying values")
    {
        ::CData unsigned_data{42u};
        ::CData signed_data{0xf6u};
        const ::verilator_utils::vector_slice<::CData> unsigned_value{unsigned_data,
                                                                      8,
                                                                      ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> signed_value{signed_data, 8, ::verilator_utils::data_format::dec_signed};

        CHECK_LT(unsigned_value, ::std::uint64_t{43});
        CHECK_LE(unsigned_value, ::std::uint64_t{42});
        CHECK_GE(unsigned_value, ::std::uint64_t{42});
        CHECK_GT(unsigned_value, ::std::uint64_t{41});
        CHECK_LT(signed_value, ::std::int64_t{-9});
        CHECK_GT(signed_value, ::std::int64_t{-11});
    }

    TEST_CASE("vector slice compares floating point formats with partial ordering")
    {
        ::IData finite_data{::std::bit_cast<::std::uint32_t>(1.5F)};
        ::IData nan_data{::std::bit_cast<::std::uint32_t>(::std::numeric_limits<float>::quiet_NaN())};
        const ::verilator_utils::vector_slice<::IData> finite_value{finite_data,
                                                                    32,
                                                                    ::verilator_utils::data_format::real_float()};
        const ::verilator_utils::vector_slice<::IData> nan_value{nan_data, 32, ::verilator_utils::data_format::real_float()};

        CHECK_LT(finite_value, 2.0F);
        CHECK_GT(finite_value, 1.0F);
        CHECK_EQ(finite_value <=> 1.5F, ::std::partial_ordering::equivalent);
        CHECK_EQ(nan_value <=> 0.0F, ::std::partial_ordering::unordered);
    }

    TEST_CASE("vector slices compare values represented by their formats")
    {
        ::CData lower_data{10u};
        ::CData equal_data{10u};
        ::CData higher_data{11u};
        ::CData signed_data{0xffu};
        const ::verilator_utils::vector_slice<::CData> lower{lower_data, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> equal{equal_data, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> higher{higher_data, 8, ::verilator_utils::data_format::dec_unsigned};
        const ::verilator_utils::vector_slice<::CData> signed_value{signed_data, 8, ::verilator_utils::data_format::dec_signed};

        CHECK_LT(lower, higher);
        CHECK_GT(higher, lower);
        CHECK_EQ(lower <=> equal, ::std::partial_ordering::equivalent);
        CHECK_LT(signed_value, lower);
    }

    TEST_CASE("vector slice compares with bit slices")
    {
        ::CData vector_data{0b0001u};
        ::CData zero_data{0u};
        ::CData one_data{1u};
        ::verilator_utils::vector_slice<::CData> one_value{vector_data, 4, ::verilator_utils::data_format::dec_unsigned};
        ::verilator_utils::bit_slice<::CData> zero_bit{zero_data, 0, ::verilator_utils::data_format::dec_unsigned};
        ::verilator_utils::bit_slice<::CData> one_bit{one_data, 0, ::verilator_utils::data_format::dec_unsigned};

        CHECK(one_value == one_bit);
        CHECK(one_bit == one_value);
        CHECK_FALSE(one_value == zero_bit);
        CHECK_EQ(one_value <=> one_bit, ::std::partial_ordering::equivalent);
        CHECK_EQ(one_bit <=> one_value, ::std::partial_ordering::equivalent);
        CHECK_EQ(one_value <=> zero_bit, ::std::partial_ordering::greater);
        CHECK_EQ(zero_bit <=> one_value, ::std::partial_ordering::less);
        CHECK_GT(one_value, zero_bit);

        // VlWide向量切片与位切片比较
        ::VlWide<2> wide_vector_data{0x0000'0001u, 0u};
        const ::verilator_utils::vector_slice<::VlWide<2>> wide_one_value{wide_vector_data,
                                                                          64,
                                                                          ::verilator_utils::data_format::dec_unsigned};
        CHECK_EQ(wide_one_value <=> one_bit, ::std::partial_ordering::equivalent);
        CHECK(wide_one_value == one_bit);

        // 布尔格式不能用于三路比较，但相等比较可用
        ::CData boolean_data{1u};
        const ::verilator_utils::vector_slice<::CData> boolean_value{boolean_data, 1, ::verilator_utils::data_format::boolean};
        ::verilator_utils::bit_slice<::CData> boolean_bit{boolean_data, 0, ::verilator_utils::data_format::boolean};
        CHECK_THROWS_AS((void)(boolean_value <=> one_bit), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((void)(one_value <=> boolean_bit), ::verilator_utils::assertion_error);
        CHECK(boolean_value == boolean_bit);
    }

    TEST_CASE("vector slice rejects three way comparison for unsupported formats")
    {
        ::CData data{0xau};
        ::CData boolean_data{1u};
        const ::verilator_utils::vector_slice<::CData> hex_value{data, 4, ::verilator_utils::data_format::hex};
        const ::verilator_utils::vector_slice<::CData> bin_value{data, 4, ::verilator_utils::data_format::bin};
        const ::verilator_utils::vector_slice<::CData> boolean_value{boolean_data, 1, ::verilator_utils::data_format::boolean};

        CHECK_THROWS_AS((void)(hex_value <=> ::std::uint64_t{10}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((void)(bin_value <=> ::std::uint64_t{10}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((void)(boolean_value <=> ::std::uint64_t{1}), ::verilator_utils::assertion_error);

        // 相等比较不受影响
        CHECK(hex_value == ::std::uint64_t{10});
        CHECK(boolean_value == ::std::uint64_t{1});
    }

    TEST_CASE("vector slice conversion changes format and preserves range")
    {
        ::IData data{0x0000'00a6u};
        const ::verilator_utils::vector_slice<::IData> value{data, 7, 0};
        const auto converted{value.convert(::verilator_utils::data_format::dec_unsigned)};
        const auto nested{value[3, 0]};
        const auto nested_with_format{value[3, 0, ::verilator_utils::data_format::dec_unsigned]};

        CHECK_EQ(converted.width(), 8u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::dec_unsigned_t>(converted.format()));
        CHECK_EQ(converted.to_string(), "166"sv);
        CHECK_EQ(nested.width(), 4u);
        CHECK_EQ(nested.to_string(), "0x6"sv);
        CHECK_EQ(nested_with_format.to_string(), "6"sv);
    }

    TEST_CASE("vector slice reads ranges from every scalar data type")
    {
        ::CData cdata{0xabu};
        ::SData sdata{0x12abu};
        ::QData qdata{0x0123'4567'89ab'cdefu};

        const ::verilator_utils::vector_slice<::CData> cdata_slice{cdata, 7, 4};
        const ::verilator_utils::vector_slice<::SData> sdata_slice{sdata, 11, 4};
        const ::verilator_utils::vector_slice<::QData> qdata_slice{qdata, 39, 8};

        CHECK_EQ(cdata_slice.width(), 4u);
        CHECK_EQ(static_cast<::std::uint64_t>(cdata_slice), 0xau);
        CHECK_EQ(cdata_slice.to_string(), "0xa"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(sdata_slice), 0x2au);
        CHECK_EQ(sdata_slice.to_string(), "0x2a"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(qdata_slice), 0x67'89ab'cdu);
        CHECK_EQ(qdata_slice.to_string(), "0x6789abcd"sv);
    }

    TEST_CASE("vector slice reads wide ranges across words")
    {
        ::VlWide<3> data{0x89ab'cdefu, 0x0123'4567u, 0x0000'00f0u};
        const ::verilator_utils::vector_slice<::VlWide<3>> full_slice{data, 72};
        const ::verilator_utils::vector_slice<::VlWide<3>> cross_word_slice{data, 39, 28};
        const ::verilator_utils::vector_slice<::VlWide<3>> high_slice{data, 71, 64};

        auto full_value{static_cast<::VlWide<3>>(full_slice)};
        auto cross_word_value{static_cast<::VlWide<3>>(cross_word_slice)};
        auto high_value{static_cast<::VlWide<3>>(high_slice)};

        CHECK_EQ(full_slice.width(), 72u);
        CHECK_EQ(full_slice.to_string(), "0xf00123456789abcdef"sv);
        CHECK_EQ(full_value.at(0), 0x89ab'cdefu);
        CHECK_EQ(full_value.at(1), 0x0123'4567u);
        CHECK_EQ(full_value.at(2), 0x0000'00f0u);
        CHECK_EQ(cross_word_value.at(0), 0x678u);
        CHECK_EQ(cross_word_value.at(1), 0u);
        CHECK_EQ(cross_word_slice.to_string(), "0x678"sv);
        CHECK_EQ(high_value.at(0), 0xf0u);
        CHECK_EQ(high_slice.to_string(), "0xf0"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(full_slice[32]), 1u);
        CHECK_EQ(static_cast<::VlWide<3>>(full_slice[35, 32]).at(0), 0x7u);
    }

    TEST_CASE("wide vector slice dumps aligned value and format")
    {
        ::VlWide<3> data{0x89ab'cdefu, 0x0123'4567u, 0x0000'00f0u};
        const ::verilator_utils::vector_slice<::VlWide<3>> value{data, 67, 12, ::verilator_utils::data_format::bin};

        const auto dump{value.dump()};
        auto [width, format]{value.dump_format()};

        static_assert(::std::same_as<decltype(dump), const ::verilator_utils::format_wrapper<::VlWide<3>>>);
        CHECK_EQ(dump.value().at(0), 0x5678'9abcu);
        CHECK_EQ(dump.value().at(1), 0x0000'1234u);
        CHECK_EQ(dump.value().at(2), 0u);
        CHECK_EQ(dump.width(), 56u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::bin_t>(dump.format()));
        CHECK_EQ(width, 56u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::bin_t>(format));
    }

    TEST_CASE("vector slice assigns scalar values without touching surrounding bits")
    {
        ::IData data{0xffff'0000u};
        ::verilator_utils::vector_slice<::IData> byte_slice{data, 15, 8};

        byte_slice = 0xabu;
        CHECK_EQ(data, 0xffff'ab00zu);
        CHECK_EQ(static_cast<::std::uint64_t>(byte_slice), 0xabu);
        CHECK_EQ(byte_slice, 0xabzu);
        CHECK_EQ(byte_slice.to_string(), "0xab"sv);

        byte_slice = 0x00u;
        CHECK_EQ(data, 0xffff'0000u);
        CHECK_EQ(byte_slice, 0x00zu);
    }

    TEST_CASE("vector slice assigns scalar values up to sixty four bits")
    {
        ::QData data{0xffff'ffff'0000'0000u};
        ::verilator_utils::vector_slice<::QData> lower_bits{data, 47, 16};

        lower_bits = 0x89ab'cdefu;
        CHECK_EQ(data, 0xffff'89ab'cdef'0000u);
        CHECK_EQ(lower_bits, 0x89ab'cdefzu);
        CHECK_EQ(lower_bits.to_string(), "0x89abcdef"sv);

        ::verilator_utils::vector_slice<::QData> full_value{data, 64};
        full_value = 0x0123'4567'89ab'cdefu;
        CHECK_EQ(data, 0x0123'4567'89ab'cdefu);
        CHECK_EQ(full_value, 0x0123'4567'89ab'cdefzu);
    }

    TEST_CASE("vector slice rejects scalar values wider than its slice width")
    {
        ::IData data{0xffff'0000u};
        ::verilator_utils::vector_slice<::IData> byte_slice{data, 15, 8};

        // 赋值与比较共用同一宽度校验：高位不为零时拒绝，且失败不修改目标数据
        CHECK_THROWS_WITH_AS(byte_slice = 0x100u, ::doctest::Contains{"值宽度超出向量宽度"}, ::verilator_utils::assertion_error);
        CHECK_THROWS_WITH_AS(static_cast<void>(byte_slice == 0x100zu),
                             ::doctest::Contains{"值宽度超出向量宽度"},
                             ::verilator_utils::assertion_error);
        CHECK_EQ(data, 0xffff'0000u);
        CHECK_EQ(byte_slice, 0x00zu);

        // 标量赋值只支持不超过64位的切片
        ::VlWide<3> wide_data{};
        ::verilator_utils::vector_slice<::VlWide<3>> wide_slice{wide_data, 65, 0};
        CHECK_THROWS_WITH_AS(wide_slice = 0u, ::doctest::Contains{"不能超过64位"}, ::verilator_utils::assertion_error);
    }

    TEST_CASE("vector slice assigns wide value without touching surrounding bits")
    {
        ::VlWide<3> data{0xffff'ffffu, 0xffff'ffffu, 0x0000'00ffu};
        const ::VlWide<3> value{0x89ab'cdefu, 0x0000'0123u, 0u};
        ::verilator_utils::vector_slice<::VlWide<3>> middle_bits{data, 67, 12};

        middle_bits = value;

        CHECK_EQ(data.at(0), 0xbcde'ffffu);
        CHECK_EQ(data.at(1), 0x0012'389au);
        CHECK_EQ(data.at(2), 0x0000'00f0u);
        CHECK_EQ(middle_bits.to_string(), "0x00012389abcdef"sv);
    }

    TEST_CASE("vector slice assigns from another scalar slice")
    {
        ::IData destination{0xffff'0000u};
        ::SData source{0x12abu};
        ::verilator_utils::vector_slice<::IData> destination_byte{destination, 15, 8};
        const ::verilator_utils::vector_slice<::SData> source_byte{source, 7, 0};

        destination_byte = source_byte;
        CHECK_EQ(destination, 0xffff'ab00u);
        CHECK_EQ(destination_byte, source_byte);
    }

    TEST_CASE("vector slice and unpacked array handle self assignment")
    {
        ::IData data{0xffff'0000u};
        ::IData source_data{0xabu};
        ::verilator_utils::vector_slice<::IData> slice{data, 15, 8};
        const ::verilator_utils::vector_slice<::IData> source{source_data, 7, 0};

        // 同类型切片之间的复制赋值走非模板重载
        slice = source;
        CHECK_EQ(data, 0xffff'ab00u);

        // 通过别名绕过编译器的自赋值警告，验证运行期的自赋值保护
        const auto& slice_alias{slice};
        slice = slice_alias;
        CHECK_EQ(data, 0xffff'ab00u);
        CHECK_EQ(slice, 0xabzu);

        ::VlUnpacked<::CData, 2> array_data{};
        array_data[0] = 0x10u;
        array_data[1] = 0x20u;
        ::verilator_utils::unpacked_array<::CData, 2> array{array_data, 8};
        const auto& array_alias{array};
        array = array_alias;
        CHECK_EQ(array_data[0], 0x10u);
        CHECK_EQ(array_data[1], 0x20u);
        CHECK_EQ(array.span().size(), 2u);
        CHECK_EQ(static_cast<::std::uint64_t>(array[0]), 0x10u);
        CHECK_EQ(static_cast<::std::uint64_t>(array[1]), 0x20u);
    }

    TEST_CASE("wide vector slice assigns a narrow value at a non word aligned position")
    {
        ::VlWide<2> data{0u, 0xffff'ffffu};
        ::verilator_utils::vector_slice<::VlWide<2>> slice{data, 11, 8};

        // 写入位置非字对齐但不足一个字宽，只应修改第一个字中的目标位段
        slice = 0x0fu;

        CHECK_EQ(data.at(0), 0x0000'0f00u);
        CHECK_EQ(data.at(1), 0xffff'ffffu);
        CHECK_EQ(static_cast<::VlWide<2>>(slice).at(0), 0x0fu);

        // 64位满宽赋值需要同时写入两个存储字
        ::VlWide<2> full_data{};
        ::verilator_utils::vector_slice<::VlWide<2>> full_slice{full_data, 64};
        full_slice = ::std::numeric_limits<::std::uint64_t>::max();
        CHECK_EQ(full_data.at(0), 0xffff'ffffu);
        CHECK_EQ(full_data.at(1), 0xffff'ffffu);
        CHECK(full_slice == ::std::numeric_limits<::std::uint64_t>::max());
    }

    TEST_CASE("vector slice assigns scalar slice into wide slice")
    {
        ::VlWide<2> destination{0xffff'ffffu, 0xffff'ffffu};
        ::QData source{0x0000'0123'89ab'cdefu};
        ::verilator_utils::vector_slice<::VlWide<2>> destination_bits{destination, 55, 8};
        const ::verilator_utils::vector_slice<::QData> source_bits{source, 47, 0};

        destination_bits = source_bits;

        CHECK_EQ(destination.at(0), 0xabcd'efffu);
        CHECK_EQ(destination.at(1), 0xff01'2389u);
        CHECK_EQ(destination_bits, source_bits);
        CHECK_EQ(destination_bits.to_string(), "0x012389abcdef"sv);
    }

    TEST_CASE("vector slice assigns wide slice into scalar slice")
    {
        ::QData destination{0xffff'ffff'ffff'ffffu};
        ::VlWide<2> source{0x89ab'cdefu, 0x0000'0123u};
        ::verilator_utils::vector_slice<::QData> destination_bits{destination, 47, 0};
        const ::verilator_utils::vector_slice<::VlWide<2>> source_bits{source, 47, 0};

        destination_bits = source_bits;

        CHECK_EQ(destination, 0xffff'0123'89ab'cdefu);
        CHECK_EQ(destination_bits, source_bits);
        CHECK_EQ(destination_bits.to_string(), "0x012389abcdef"sv);
    }

    TEST_CASE("unpacked array exposes sliced elements as span and supports assignment")
    {
        ::VlUnpacked<::CData, 3> data{};
        data[0] = 0x10u;
        data[1] = 0x20u;
        data[2] = 0x30u;
        ::verilator_utils::unpacked_array<::CData, 3> wrapper{data, 8};

        CHECK_EQ(wrapper.size(), 3u);
        CHECK_EQ(wrapper.width(), 8u);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[0]), 0x10u);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[1]), 0x20u);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[2]), 0x30u);

        ::std::array<::std::uint64_t, 3> values{0xabu, 0xcdu, 0xefu};
        wrapper = ::std::span<::std::uint64_t, 3>{values};

        CHECK_EQ(data[0], 0xabu);
        CHECK_EQ(data[1], 0xcdu);
        CHECK_EQ(data[2], 0xefu);
        CHECK_EQ(wrapper.span().size(), 3u);
        CHECK_EQ(wrapper, ::std::span<::std::uint64_t, 3>{values});
        CHECK_EQ(wrapper.to_string(), "[0xab, 0xcd, 0xef]"sv);
        static_assert(::std::formattable<::verilator_utils::vector_slice<unsigned char>, char>);
        CHECK_EQ(::std::format("{}"sv, wrapper), "[0xab, 0xcd, 0xef]"sv);
    }

    TEST_CASE("unpacked array propagates element format")
    {
        ::VlUnpacked<::CData, 3> data{0xau, 0xbu, 0xcu};
        ::verilator_utils::unpacked_array<::CData, 3> wrapper{data, 8, ::verilator_utils::data_format::dec_unsigned};
        auto [width, format]{wrapper.dump_format()};

        CHECK(::std::holds_alternative<::verilator_utils::data_format::dec_unsigned_t>(wrapper.format()));
        CHECK(::std::holds_alternative<::verilator_utils::data_format::dec_unsigned_t>(wrapper[0].format()));
        CHECK_EQ(width, 8u);
        CHECK(::std::holds_alternative<::verilator_utils::data_format::dec_unsigned_t>(format));
        CHECK_EQ(wrapper.to_string(), "[10, 11, 12]"sv);
        CHECK_EQ(::std::format("{}"sv, wrapper), "[10, 11, 12]"sv);
    }

    TEST_CASE("unpacked array supports wide elements and wrapper copy")
    {
        ::VlUnpacked<::VlWide<2>, 2> destination_data{};
        ::VlUnpacked<::VlWide<2>, 2> source_data{};
        source_data[0] = ::VlWide<2>{0x89ab'cdefu, 0x0000'0123u};
        source_data[1] = ::VlWide<2>{0x7654'3210u, 0x0000'fedcu};
        ::verilator_utils::unpacked_array<::VlWide<2>, 2> destination{destination_data, 48};
        const ::verilator_utils::unpacked_array<::VlWide<2>, 2> source{source_data, 48};

        destination = source;

        CHECK_EQ(destination_data[0].at(0), 0x89ab'cdefu);
        CHECK_EQ(destination_data[0].at(1), 0x0000'0123u);
        CHECK_EQ(destination_data[1].at(0), 0x7654'3210u);
        CHECK_EQ(destination_data[1].at(1), 0x0000'fedcu);
        CHECK_EQ(destination, source);
        CHECK_EQ(destination.to_string(), "[0x012389abcdef, 0xfedc76543210]"sv);
        CHECK_EQ(::std::format("{}"sv, destination), "[0x012389abcdef, 0xfedc76543210]"sv);
    }

    TEST_CASE("make unpacked array recursively wraps multidimensional arrays")
    {
        ::VlUnpacked<::CData, 4> one_dimensional_data{};
        const auto one_dimensional_wrapper{::verilator_utils::make_unpacked_array(one_dimensional_data, 8)};
        static_assert(::std::same_as<decltype(one_dimensional_wrapper), const ::verilator_utils::unpacked_array<::CData, 4>>);

        ::VlUnpacked<::VlUnpacked<::VlUnpacked<::CData, 4>, 3>, 2> data{};
        data[0][0][0] = 0x12u;
        data[1][2][3] = 0x34u;

        auto wrapper{::verilator_utils::make_unpacked_array(data, 8)};
        using expected_type = ::std::array<::std::array<::verilator_utils::unpacked_array<::CData, 4>, 3>, 2>;
        static_assert(::std::same_as<decltype(wrapper), expected_type>);

        CHECK_EQ(wrapper.size(), 2u);
        CHECK_EQ(wrapper[0].size(), 3u);
        CHECK_EQ(wrapper[1][2].size(), 4u);
        CHECK_EQ(wrapper[1][2].width(), 8u);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[0][0][0]), 0x12u);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[1][2][3]), 0x34u);

        wrapper[1][2][3] = 0x5au;

        CHECK_EQ(data[1][2][3], 0x5au);
        CHECK_EQ(static_cast<::std::uint64_t>(wrapper[1][2][3]), 0x5au);

        ::VlUnpacked<::VlUnpacked<::CData, 2>, 2> data2{
            {{1, 2}, {3, 4}}
        };
        auto wrapper2{::verilator_utils::make_unpacked_array(data2, 4)};
        CHECK_EQ(::std::format("{}"sv, wrapper2), "[[0x1, 0x2], [0x3, 0x4]]"sv);
    }

    TEST_CASE("format wrapper rejects width exceeding storage capacity")
    {
        // 数据宽度不能超过 value_type 的存储位宽（sizeof * CHAR_BIT）
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::uint64_t>{0u, 65, ::verilator_utils::data_format::hex}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::int64_t>{0, 65, ::verilator_utils::data_format::dec_signed}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<float>{0.0F, 33, ::verilator_utils::data_format::real_float()}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<double>{0.0, 65, ::verilator_utils::data_format::real_double()}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<bool>{false, 9, ::verilator_utils::data_format::boolean}),
                        ::verilator_utils::assertion_error);

        const ::VlWide<2> two_words{};
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::VlWide<2>>{two_words, 65, ::verilator_utils::data_format::hex}),
                        ::verilator_utils::assertion_error);
        const ::VlWide<3> three_words{};
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::VlWide<3>>{three_words, 97, ::verilator_utils::data_format::hex}),
                        ::verilator_utils::assertion_error);

        // 边界值：宽度恰好等于存储位宽仍然合法
        CHECK_EQ(::verilator_utils::format_wrapper<::std::uint64_t>{0u, 64, ::verilator_utils::data_format::hex}.width(), 64u);
        CHECK_EQ(::verilator_utils::format_wrapper<float>{0.0F, 32, ::verilator_utils::data_format::real_float()}.width(), 32u);
        CHECK_EQ(::verilator_utils::format_wrapper<::VlWide<3>>{three_words, 96, ::verilator_utils::data_format::hex}.width(),
                 96u);

        // 打包格式构造路径同样执行宽度检查
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::uint64_t>{
                            0u,
                            {65, ::verilator_utils::data_format::hex}
        }),
                        ::verilator_utils::assertion_error);

        // 错误消息携带宽度和上限
        CHECK_THROWS_WITH_AS((::verilator_utils::format_wrapper{0zu, 65, ::verilator_utils::data_format::hex}),
                             ::doctest::Contains{"数据宽度65超出上限64"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("bit slice rejects index exceeding storage capacity")
    {
        ::CData cdata{0u};
        ::SData sdata{0u};
        ::IData idata{0u};
        ::QData qdata{0u};

        // 位索引必须严格小于 value_type 的存储位宽
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::CData>{cdata, 8}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::SData>{sdata, 16}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::IData>{idata, 32}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::QData>{qdata, 64}), ::verilator_utils::assertion_error);

        ::VlWide<2> wide_data{};
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::VlWide<2>>{wide_data, 64}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::bit_slice<::VlWide<2>>{wide_data, 1024}), ::verilator_utils::assertion_error);

        // 边界值：最大合法位索引仍然可以构造和读写
        ::verilator_utils::bit_slice<::CData> highest_cdata_bit{cdata, 7};
        CHECK_EQ(static_cast<::std::uint64_t>(highest_cdata_bit), 0u);
        highest_cdata_bit = 1;
        CHECK_EQ(cdata, 0x80u);
        const ::verilator_utils::bit_slice<::VlWide<2>> highest_wide_bit{wide_data, 63};
        CHECK_EQ(static_cast<::std::uint64_t>(highest_wide_bit), 0u);

        // 错误消息携带位索引和上限
        CHECK_THROWS_WITH_AS((::verilator_utils::bit_slice{cdata, 8}),
                             ::doctest::Contains{"位索引8超出上限8"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("vector slice rejects upper bound exceeding storage capacity")
    {
        ::CData cdata{};
        ::QData qdata{};

        // 切片上界必须严格小于 value_type 的存储位宽
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::CData>{cdata, 8, 0}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::CData>{cdata, 64, 0}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::QData>{qdata, 64, 0}), ::verilator_utils::assertion_error);

        ::VlWide<3> wide_data{};
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::VlWide<3>>{wide_data, 96, 0}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::VlWide<3>>{wide_data, 1024, 0}), ::verilator_utils::assertion_error);

        // 边界值：上界恰好为存储位宽减一时仍然合法
        const ::verilator_utils::vector_slice<::CData> full_cdata{cdata, 7, 0};
        CHECK_EQ(full_cdata.width(), 8u);
        CHECK_EQ(static_cast<::std::uint64_t>(full_cdata), 0u);
        const ::verilator_utils::vector_slice<::VlWide<3>> full_wide{wide_data, 95, 0};
        CHECK_EQ(full_wide.width(), 96u);
        CHECK_EQ(static_cast<::VlWide<3>>(full_wide) == ::VlWide<3>{}, true);

        // 错误消息携带切片上界和上限
        CHECK_THROWS_WITH_AS((::verilator_utils::vector_slice{cdata, 8, 0}),
                             ::doctest::Contains{"切片上界8超出上限8"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("vector slice rejects width exceeding storage capacity")
    {
        ::CData cdata{};
        ::IData idata{};
        ::QData qdata{};

        // 按宽度构造的切片同样不能超过 value_type 的存储位宽
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::CData>{cdata, 9}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::IData>{idata, 33}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::QData>{qdata, 65}), ::verilator_utils::assertion_error);

        ::VlWide<1> one_word{};
        ::VlWide<3> three_words{};
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::VlWide<1>>{one_word, 33}), ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::VlWide<3>>{three_words, 97}), ::verilator_utils::assertion_error);

        // 边界值：宽度恰好等于存储位宽仍然合法
        CHECK_EQ(::verilator_utils::vector_slice<::CData>{cdata, 8}.width(), 8u);
        CHECK_EQ(::verilator_utils::vector_slice<::VlWide<3>>{three_words, 96}.width(), 96u);

        // 打包格式构造路径同样执行宽度检查
        CHECK_THROWS_AS((::verilator_utils::vector_slice<::CData>{
                            cdata,
                            {9, ::verilator_utils::data_format::hex}
        }),
                        ::verilator_utils::assertion_error);

        // 错误消息携带切片宽度和上限
        CHECK_THROWS_WITH_AS((::verilator_utils::vector_slice{idata, 33}),
                             ::doctest::Contains{"切片宽度33超出上限32"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("format wrapper rejects signed values wider than the data width")
    {
        // 正数需要额外一位符号位：90在7位二进制补码中会读回-38
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::int64_t>{90, 7, ::verilator_utils::data_format::dec_signed}),
                        ::verilator_utils::assertion_error);
        // 负数的幅值位宽不足以表示该值：-3在2位二进制补码中会读回1
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::int64_t>{-3, 2, ::verilator_utils::data_format::dec_signed}),
                        ::verilator_utils::assertion_error);
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<::std::int64_t>{-5, 3, ::verilator_utils::data_format::dec_signed}),
                        ::verilator_utils::assertion_error);
        // 恰好需要的位数仍然合法，且打包表示可以无损还原
        const ::verilator_utils::format_wrapper<::std::int64_t> positive{90, 8, ::verilator_utils::data_format::dec_signed};
        CHECK_EQ(positive.to_verilator(), 90u);
        CHECK_EQ(::verilator_utils::data_format::dec_signed_t::to_underlying(positive.to_verilator(), 8), 90);
        const ::verilator_utils::format_wrapper<::std::int64_t> negative{-4, 3, ::verilator_utils::data_format::dec_signed};
        CHECK_EQ(negative.to_verilator(), 0b100u);
        CHECK_EQ(::verilator_utils::data_format::dec_signed_t::to_underlying(negative.to_verilator(), 3), -4);
        // 最小值需要全部64位
        const ::verilator_utils::format_wrapper<::std::int64_t> minimum{::std::numeric_limits<::std::int64_t>::min(),
                                                                        64,
                                                                        ::verilator_utils::data_format::dec_signed};
        CHECK_EQ(minimum.to_verilator(), 0x8000'0000'0000'0000u);

        // 错误消息携带数据位宽与数据宽度
        CHECK_THROWS_WITH_AS(
            (::verilator_utils::format_wrapper<::std::int64_t>{90, 7, ::verilator_utils::data_format::dec_signed}),
            ::doctest::Contains{"数据宽度8过大，不能超过7"},
            ::verilator_utils::assertion_error);
    }

    TEST_CASE("fixed point formats require the data width to match the format width")
    {
        // 定点数的整数位与小数位决定定标：数据宽度与格式宽度不一致时必须拒绝，
        // 否则格式宽度（而非数据宽度）会进入转换，宽度超过64位时产生未定义行为
        CHECK_THROWS_WITH_AS(
            (::verilator_utils::format_wrapper<double>{1.0, 8, ::verilator_utils::data_format::unsigned_fixed_point(2, 2)}),
            ::doctest::Contains{"数据宽度8与格式宽度4不同"},
            ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(
            (::verilator_utils::format_wrapper<double>{-1.0, 5, ::verilator_utils::data_format::signed_fixed_point(60, 60)}),
            ::verilator_utils::assertion_error);

        ::CData data{0b0110u};
        CHECK_THROWS_AS(
            (::verilator_utils::vector_slice<::CData>{data, 7, ::verilator_utils::data_format::sign_mag_fixed_point(2, 1)}),
            ::verilator_utils::assertion_error);

        // 宽度与格式一致时仍然合法
        const ::verilator_utils::format_wrapper<double> matched{1.5,
                                                                4,
                                                                ::verilator_utils::data_format::unsigned_fixed_point(2, 2)};
        CHECK_EQ(matched.to_verilator(), 0b0110u);

        // 超过格式允许的最大宽度时在格式检查阶段被拒绝
        CHECK_THROWS_WITH_AS(
            (::verilator_utils::format_wrapper<double>{1.0, 55, ::verilator_utils::data_format::signed_fixed_point(1, 52)}),
            ::doctest::Contains{"数据宽度55超出格式允许范围[2, 54]"},
            ::verilator_utils::assertion_error);
    }

    TEST_CASE("fixed point formats reject values that cannot be stored exactly")
    {
        // 定点数转换对超范围数据使用饱和转换，由往返检查拒绝，不产生未定义行为
        CHECK_THROWS_AS(
            (::verilator_utils::format_wrapper<double>{1e300, 5, ::verilator_utils::data_format::unsigned_fixed_point(1, 4)}),
            ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(
            (::verilator_utils::format_wrapper<double>{1e300, 5, ::verilator_utils::data_format::signed_fixed_point(1, 3)}),
            ::verilator_utils::assertion_error);
        // 低于int64下限的负值经定标后饱和到最小值，同样被往返检查拒绝
        CHECK_THROWS_WITH_AS(
            (::verilator_utils::format_wrapper<double>{-1e300, 54, ::verilator_utils::data_format::signed_fixed_point(1, 52)}),
            ::doctest::Contains{"不能无修改的保存给定数据"},
            ::verilator_utils::assertion_error);
        CHECK_THROWS_AS(
            (::verilator_utils::format_wrapper<double>{1e300, 5, ::verilator_utils::data_format::sign_mag_fixed_point(1, 3)}),
            ::verilator_utils::assertion_error);
        // 负数不能用无符号定点数保存
        CHECK_THROWS_AS(
            (::verilator_utils::format_wrapper<double>{-1.5, 5, ::verilator_utils::data_format::unsigned_fixed_point(1, 4)}),
            ::verilator_utils::assertion_error);
        // 非数不能保存
        CHECK_THROWS_AS((::verilator_utils::format_wrapper<double>{::std::numeric_limits<double>::quiet_NaN(),
                                                                   5,
                                                                   ::verilator_utils::data_format::unsigned_fixed_point(1, 4)}),
                        ::verilator_utils::assertion_error);
    }

    TEST_CASE("hex format uses the packed representation without conversion")
    {
        // 十六进制格式的打包表示就是std::uint64_t本身，转换应当是无操作的
        const ::verilator_utils::format_wrapper<::std::uint64_t> wrapped{0x2au, 8, ::verilator_utils::data_format::hex};
        CHECK_EQ(wrapped.to_verilator(), 0x2au);
        CHECK_EQ(wrapped.to_string(), "0x2a"sv);

        ::CData data{0xa6u};
        const ::verilator_utils::vector_slice<::CData> slice{data, 7, 0};
        CHECK(::std::holds_alternative<::verilator_utils::data_format::hex_t>(slice.format()));
        CHECK_EQ(::std::get<::std::uint64_t>(slice.to_underlying()), 0xa6u);
    }

    TEST_CASE("bit slice formats hexadecimal and binary values")
    {
        ::CData data{1u};
        const ::verilator_utils::bit_slice<::CData> hex_bit{data, 0, ::verilator_utils::data_format::hex};
        const ::verilator_utils::bit_slice<::CData> bin_bit{data, 0, ::verilator_utils::data_format::bin};

        CHECK_EQ(hex_bit.to_string(), "0x1"sv);
        CHECK_EQ(bin_bit.to_string(), "0b1"sv);
        CHECK_EQ(::std::format("{}"sv, hex_bit), "0x1"sv);

        // 位值为0时同样渲染进制前缀
        ::CData zero_data{0u};
        const ::verilator_utils::bit_slice<::CData> zero_hex_bit{zero_data, 0, ::verilator_utils::data_format::hex};
        const ::verilator_utils::bit_slice<::CData> zero_bin_bit{zero_data, 0, ::verilator_utils::data_format::bin};
        CHECK_EQ(zero_hex_bit.to_string(), "0x0"sv);
        CHECK_EQ(zero_bin_bit.to_string(), "0b0"sv);
    }

    TEST_CASE("wide binary format renders every word below the most significant one")
    {
        // 宽度超过两个字：除最高字外的其余字按完整字宽渲染
        const ::VlWide<3> wide_data{0x89ab'cdefu, 0x0123'4567u, 0x0000'00f0u};
        const ::verilator_utils::format_wrapper<::VlWide<3>> value{wide_data, 80, ::verilator_utils::data_format::bin};

        CHECK_EQ(value.to_string(), ::std::format("0b{:016b}{:032b}{:032b}"sv, 0x00f0u, 0x0123'4567u, 0x89ab'cdefu));
        CHECK_EQ(::std::format("{}"sv, value), value.to_string());
    }

    TEST_CASE("vector slice rejects a differently sized nested slice for fixed width formats")
    {
        ::CData data{0b1010'0110u};
        const ::verilator_utils::vector_slice<::CData> fixed{data,
                                                             3,
                                                             0,
                                                             ::verilator_utils::data_format::unsigned_fixed_point(2, 2)};
        CHECK_EQ(fixed.width(), 4u);
        // 宽度一致的子切片沿用当前格式
        CHECK_EQ(static_cast<::std::uint64_t>(fixed[3, 0]), 0b0110u);
        CHECK_EQ((fixed[3, 0].width()), 4u);
        // 宽度不同的子切片必须显式传入新的格式，否则触发断言
        CHECK_THROWS_WITH_AS((fixed[2, 0]), ::doctest::Contains{"必须传入新的格式"}, ::verilator_utils::assertion_error);
        CHECK_EQ((fixed[2, 0, ::verilator_utils::data_format::hex].width()), 3u);
    }

    TEST_CASE("vector slice rejects an unset data format")
    {
        ::CData data{0xau};
        CHECK_THROWS_WITH_AS((::verilator_utils::vector_slice<::CData>{data, 4zu, ::verilator_utils::data_format::format{}}),
                             ::doctest::Contains{"必须设置数据类型"},
                             ::verilator_utils::assertion_error);
    }

    TEST_CASE("vector slice reports every non enum value as valid")
    {
        ::CData data{0b1010'0110u};
        const ::verilator_utils::vector_slice<::CData> hex_slice{data, 7, 0};
        const ::verilator_utils::vector_slice<::CData> unsigned_slice{data, 8, ::verilator_utils::data_format::dec_unsigned};

        // 非枚举格式的取值总是有效的
        CHECK(hex_slice.is_valid());
        CHECK(unsigned_slice.is_valid());
    }

    TEST_CASE("slices and unpacked arrays can be stringified by the test framework")
    {
        ::CData data{0xabu};
        const ::verilator_utils::bit_slice<::CData> bit{data, 3};
        const ::verilator_utils::vector_slice<::CData> range{data, 7, 0};
        const ::verilator_utils::format_wrapper<::std::uint64_t> wrapped{0x2au, 8, ::verilator_utils::data_format::bin};
        ::VlUnpacked<::CData, 3> array_data{0x1u, 0x2u, 0x3u};
        const ::verilator_utils::unpacked_array<::CData, 3> array{array_data, 8};

        CHECK_EQ(::std::string{::doctest::StringMaker<::std::remove_cvref_t<decltype(bit)>>::convert(bit).c_str()},
                 bit.to_string());
        CHECK_EQ(::std::string{::doctest::StringMaker<::std::remove_cvref_t<decltype(range)>>::convert(range).c_str()},
                 range.to_string());
        CHECK_EQ(::std::string{::doctest::StringMaker<::std::remove_cvref_t<decltype(wrapped)>>::convert(wrapped).c_str()},
                 wrapped.to_string());
        CHECK_EQ(::std::string{::doctest::StringMaker<::std::remove_cvref_t<decltype(array)>>::convert(array).c_str()},
                 array.to_string());

        // doctest的断言上下文同样通过该特化输出切片内容
        CAPTURE(bit);
        CAPTURE(range);
        CAPTURE(wrapped);
        CAPTURE(array);
    }

    TEST_CASE("const qualified wrappers expose read only access")
    {
        using bit_t = ::verilator_utils::bit_slice<::CData>;
        using vector_t = ::verilator_utils::vector_slice<::CData>;
        using wide_vector_t = ::verilator_utils::vector_slice<::VlWide<2>>;
        using wide_bit_t = ::verilator_utils::bit_slice<::VlWide<2>>;
        using array_t = ::verilator_utils::unpacked_array<::CData, 3>;
        using format_t = ::verilator_utils::format_wrapper<::std::uint64_t>;
        using approx_t = ::verilator_utils::approx<::std::uint64_t>;

        // const对象的返回值带有顶层const，直接访问纯右值也保持只读
        static_assert(::std::same_as<decltype(::std::declval<const bit_t&>().dump()), const format_t>);
        static_assert(::std::same_as<decltype(::std::declval<const vector_t&>().dump()), const format_t>);
        static_assert(::std::same_as<decltype(::std::declval<const vector_t&>()[0zu]), const bit_t>);
        static_assert(::std::same_as<decltype(::std::declval<const vector_t&>()[7zu, 0zu]), const vector_t>);
        static_assert(::std::same_as<decltype(::std::declval<const vector_t&>().convert(::verilator_utils::data_format::hex)),
                                     const vector_t>);
        static_assert(::std::same_as<decltype(::std::declval<const wide_vector_t&>()[0zu]), const wide_bit_t>);

        // 非const对象仍返回可写类型
        static_assert(::std::same_as<decltype(::std::declval<bit_t&>().dump()), format_t>);
        static_assert(::std::same_as<decltype(::std::declval<vector_t&>().dump()), format_t>);
        static_assert(::std::same_as<decltype(::std::declval<vector_t&>()[0zu]), bit_t>);
        static_assert(::std::same_as<decltype(::std::declval<vector_t&>()[7zu, 0zu]), vector_t>);
        static_assert(
            ::std::same_as<decltype(::std::declval<vector_t&>().convert(::verilator_utils::data_format::hex)), vector_t>);

        // unpacked_array按引用传播const
        static_assert(::std::same_as<decltype(::std::declval<const array_t&>()[0zu]), const vector_t&>);
        static_assert(::std::same_as<decltype(::std::declval<const array_t&>().span()), ::std::span<const vector_t, 3>>);

        static_assert(::std::is_convertible_v<const bit_t&, ::std::uint64_t>);
        static_assert(::std::is_convertible_v<const vector_t&, ::std::uint64_t>);
        static_assert(::std::formattable<const bit_t, char>);
        static_assert(::std::formattable<const vector_t, char>);
        static_assert(::std::formattable<const array_t, char>);
        static_assert(::std::formattable<const format_t, char>);
        static_assert(::std::formattable<const approx_t, char>);

        ::CData bit_data{0b1010'1010u};
        const bit_t bit{bit_data, 1, ::verilator_utils::data_format::bin};
        CHECK_EQ(static_cast<::std::uint64_t>(bit), 1u);
        CHECK_EQ(bit.to_string(), "0b1"sv);
        CHECK_EQ(bit.dump().value(), 1u);
        CHECK_EQ(bit.dump_format().first, 1u);

        ::CData vector_data{0x5au};
        const vector_t vector{vector_data, 8, ::verilator_utils::data_format::hex};
        CHECK_EQ(static_cast<::std::uint64_t>(vector), 0x5au);
        CHECK_EQ(vector.to_string(), "0x5a"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(vector[1zu]), 1u);
        CHECK_EQ(vector[3zu, 0zu].to_string(), "0xa"sv);
        CHECK_EQ(vector.convert(::verilator_utils::data_format::dec_unsigned).to_string(), "90"sv);
        CHECK_EQ(vector.dump().value(), 0x5au);

        ::VlWide<2> wide_data{0x89ab'cdefu, 0x0000'0123u};
        const wide_vector_t wide{wide_data, 47, 0};
        CHECK_EQ(static_cast<::std::uint64_t>(wide[0zu]), 1u);
        CHECK_EQ(wide[7zu, 0zu].to_underlying<::std::uint64_t>(), 0xefu);

        ::VlUnpacked<::CData, 3> array_data{0x10u, 0x20u, 0x30u};
        const array_t array{array_data, 8};
        CHECK_EQ(array.width(), 8u);
        CHECK_EQ(static_cast<::std::uint64_t>(array[0zu]), 0x10u);
        CHECK_EQ(array[1zu].to_string(), "0x20"sv);
        CHECK_EQ(static_cast<::std::uint64_t>(array[0zu][4zu]), 1u);
        CHECK_EQ(array.to_string(), "[0x10, 0x20, 0x30]"sv);
        const auto view{array.span()};
        CHECK_EQ(view.size(), 3u);
        CHECK_EQ(static_cast<::std::uint64_t>(view[2zu]), 0x30u);

        const format_t wrapped{0x2au, 8, ::verilator_utils::data_format::bin};
        CHECK_EQ(wrapped.value(), 0x2au);
        CHECK_EQ(wrapped.to_verilator(), 0x2au);
        CHECK_EQ(wrapped.to_string(), "0b00101010"sv);

        const approx_t tolerance{4zu, 0.25};
        CHECK_EQ(tolerance.atol(), 4zu);
        CHECK_EQ(tolerance.rtol(), 0.25);
        CHECK(tolerance(10zu) == 14zu);
    }

    TEST_CASE("const qualified wrappers reject writes at compile time")
    {
        using bit_t = ::verilator_utils::bit_slice<::CData>;
        using vector_t = ::verilator_utils::vector_slice<::CData>;
        using wide_vector_t = ::verilator_utils::vector_slice<::VlWide<2>>;
        using array_t = ::verilator_utils::unpacked_array<::CData, 3>;
        using format_t = ::verilator_utils::format_wrapper<::std::uint64_t>;
        using bool_format_t = ::verilator_utils::format_wrapper<bool>;
        using approx_t = ::verilator_utils::approx<::std::uint64_t>;

        // const对象自身不可写入
        static_assert(!::std::is_assignable_v<const bit_t&, ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<const bit_t&, bool_format_t>);
        static_assert(!::std::is_assignable_v<const vector_t&, ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<const vector_t&, const vector_t&>);
        static_assert(!::std::is_assignable_v<const vector_t&, format_t>);
        static_assert(!::std::is_assignable_v<const array_t&, const array_t&>);
        static_assert(!::std::is_assignable_v<const array_t&, ::std::span<::std::uint64_t, 3>>);
        static_assert(!::std::is_assignable_v<const format_t&, ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<const format_t&, const format_t&>);
        static_assert(!::std::is_assignable_v<const approx_t&, const approx_t&>);
        static_assert(!::std::is_invocable_v<decltype(&approx_t::set_atol), const approx_t&, ::std::uint64_t>);
        static_assert(!::std::is_invocable_v<decltype(&approx_t::set_rtol), const approx_t&, double>);

        // const对象返回的纯右值带顶层const，直接写入失败
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const vector_t&>()[0zu]), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const vector_t&>()[0zu]), bool_format_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const vector_t&>()[7zu, 0zu]), ::std::uint64_t>);
        static_assert(
            !::std::is_assignable_v<decltype(::std::declval<const vector_t&>().convert(::verilator_utils::data_format::hex)),
                                    ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const bit_t&>().dump()), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const vector_t&>().dump()), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const wide_vector_t&>()[0zu]), ::std::uint64_t>);

        // const unpacked_array的元素、span和嵌套位索引不可写
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const array_t&>()[0zu]), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const array_t&>()[0zu][0zu]), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const array_t&>().span()[0zu]), ::std::uint64_t>);
        static_assert(!::std::is_assignable_v<decltype(::std::declval<const array_t&>().span()[0zu][0zu]), ::std::uint64_t>);

        // auto复制纯右值会主动移除顶层const，const auto保持只读
        using indexed_bit_t = ::std::remove_const_t<decltype(::std::declval<const vector_t&>()[0zu])>;
        using indexed_vector_t = ::std::remove_const_t<decltype(::std::declval<const vector_t&>()[7zu, 0zu])>;
        static_assert(::std::same_as<indexed_bit_t, bit_t>);
        static_assert(::std::same_as<indexed_vector_t, vector_t>);
        static_assert(::std::is_assignable_v<indexed_bit_t&, ::std::uint64_t>);
        static_assert(::std::is_assignable_v<indexed_vector_t&, ::std::uint64_t>);

        // 可写对象返回非const值，写入可行
        static_assert(::std::is_assignable_v<bit_t&, ::std::uint64_t>);
        static_assert(::std::is_assignable_v<vector_t&, const vector_t&>);
        static_assert(::std::is_assignable_v<array_t&, const array_t&>);
        static_assert(::std::is_assignable_v<format_t&, ::std::uint64_t>);
        static_assert(::std::is_assignable_v<decltype(::std::declval<vector_t&>()[0zu]), ::std::uint64_t>);
        static_assert(::std::is_assignable_v<decltype(::std::declval<vector_t&>()[7zu, 0zu]), ::std::uint64_t>);
        static_assert(::std::is_assignable_v<decltype(::std::declval<vector_t&>().convert(::verilator_utils::data_format::hex)),
                                             ::std::uint64_t>);
        static_assert(::std::is_assignable_v<decltype(::std::declval<bit_t&>().dump()), ::std::uint64_t>);
        static_assert(::std::is_assignable_v<decltype(::std::declval<vector_t&>().dump()), ::std::uint64_t>);
    }
}
