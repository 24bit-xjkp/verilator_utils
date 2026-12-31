#include <version>

// 语言功能特性

#if !defined(__cpp_concepts) || __cpp_concepts < 202002L
#error "编译器不支持特性__cpp_concepts"
#endif

#if !defined(__cpp_consteval) || __cpp_consteval < 201811L
#error "编译器不支持特性__cpp_consteval"
#endif

#if !defined(__cpp_constexpr) || __cpp_constexpr < 201907L
#error "编译器不支持特性__cpp_constexpr"
#endif

#if !defined(__cpp_constexpr_dynamic_alloc) || __cpp_constexpr_dynamic_alloc < 201907L
#error "编译器不支持特性__cpp_constexpr_dynamic_alloc"
#endif

#if !defined(__cpp_constinit) || __cpp_constinit < 201907L
#error "编译器不支持特性__cpp_constinit"
#endif

#if !defined(__cpp_deleted_function) || __cpp_deleted_function < 202403L
#error "编译器不支持特性__cpp_deleted_function"
#endif

#if !defined(__cpp_designated_initializers) || __cpp_designated_initializers < 201707L
#error "编译器不支持特性__cpp_designated_initializers"
#endif

#if !defined(__cpp_explicit_this_parameter) || __cpp_explicit_this_parameter < 202110L
#error "编译器不支持特性__cpp_explicit_this_parameter"
#endif

#if !defined(__cpp_generic_lambdas) || __cpp_generic_lambdas < 201707L
#error "编译器不支持特性__cpp_generic_lambdas"
#endif

#if !defined(__cpp_if_consteval) || __cpp_if_consteval < 202106L
#error "编译器不支持特性__cpp_if_consteval"
#endif

#if !defined(__cpp_impl_coroutine) || __cpp_impl_coroutine < 201902L
#error "编译器不支持特性__cpp_impl_coroutine"
#endif

#if !defined(__cpp_impl_three_way_comparison) || __cpp_impl_three_way_comparison < 201907L
#error "编译器不支持特性__cpp_impl_three_way_comparison"
#endif

#if !defined(__cpp_multidimensional_subscript) || __cpp_multidimensional_subscript < 202211L
#error "编译器不支持特性__cpp_multidimensional_subscript"
#endif

#if !defined(__cpp_pack_indexing) || __cpp_pack_indexing < 202311L
#error "编译器不支持特性__cpp_pack_indexing"
#endif

#if !defined(__cpp_size_t_suffix) || __cpp_size_t_suffix < 202011L
#error "编译器不支持特性__cpp_size_t_suffix"
#endif

#if !defined(__cpp_static_call_operator) || __cpp_static_call_operator < 202207L
#error "编译器不支持特性__cpp_static_call_operator"
#endif

#if !defined(__cpp_structured_bindings) || __cpp_structured_bindings < 202411L
#error "编译器不支持特性__cpp_structured_bindings"
#endif

#if !defined(__cpp_using_enum) || __cpp_using_enum < 201907L
#error "编译器不支持特性__cpp_using_enum"
#endif

// 库特性

#if !defined(__cpp_lib_bit_cast) || __cpp_lib_bit_cast < 201806L
#error "标准库不支持特性__cpp_lib_bit_cast"
#endif

#if !defined(__cpp_lib_bitops) || __cpp_lib_bitops < 201907L
#error "标准库不支持特性__cpp_lib_bitops"
#endif

#if !defined(__cpp_lib_concepts) || __cpp_lib_concepts < 202002L
#error "标准库不支持特性__cpp_lib_concepts"
#endif

#if !defined(__cpp_lib_constexpr_charconv) || __cpp_lib_constexpr_charconv < 202207L
#error "标准库不支持特性__cpp_lib_constexpr_charconv"
#endif

#if !defined(__cpp_lib_constexpr_string) || __cpp_lib_constexpr_string < 201907L
#error "标准库不支持特性__cpp_lib_constexpr_string"
#endif

#if !defined(__cpp_lib_constexpr_string_view) || __cpp_lib_constexpr_string_view < 201811L
#error "标准库不支持特性__cpp_lib_constexpr_string_view"
#endif

#if !defined(__cpp_lib_constexpr_vector) || __cpp_lib_constexpr_vector < 201907L
#error "标准库不支持特性__cpp_lib_constexpr_vector"
#endif

#if !defined(__cpp_lib_coroutine) || __cpp_lib_coroutine < 201902L
#error "标准库不支持特性__cpp_lib_coroutine"
#endif

#if !defined(__cpp_lib_flat_set) || __cpp_lib_flat_set < 202207L
#error "标准库不支持特性__cpp_lib_flat_set"
#endif

#if !defined(__cpp_lib_format) || __cpp_lib_format < 202110L
#error "标准库不支持特性__cpp_lib_format"
#endif

#if !defined(__cpp_lib_format_ranges) || __cpp_lib_format_ranges < 202207L
#error "标准库不支持特性__cpp_lib_format_ranges"
#endif

#if !defined(__cpp_lib_function_ref) || __cpp_lib_function_ref < 202306L
#error "标准库不支持特性__cpp_lib_function_ref"
#endif

#if !defined(__cpp_lib_integer_comparison_functions) || __cpp_lib_integer_comparison_functions < 202002L
#error "标准库不支持特性__cpp_lib_integer_comparison_functions"
#endif

#if !defined(__cpp_lib_ranges) || __cpp_lib_ranges < 202110L
#error "标准库不支持特性__cpp_lib_ranges"
#endif

#if !defined(__cpp_lib_ranges_contains) || __cpp_lib_ranges_contains < 202207L
#error "标准库不支持特性__cpp_lib_ranges_contains"
#endif

#if !defined(__cpp_lib_ranges_enumerate) || __cpp_lib_ranges_enumerate < 202302L
#error "标准库不支持特性__cpp_lib_ranges_enumerate"
#endif

#if !defined(__cpp_lib_ranges_iota) || __cpp_lib_ranges_iota < 202202L
#error "标准库不支持特性__cpp_lib_ranges_iota"
#endif

#if !defined(__cpp_lib_ranges_join_with) || __cpp_lib_ranges_join_with < 202202L
#error "标准库不支持特性__cpp_lib_ranges_join_with"
#endif

#if !defined(__cpp_lib_ranges_repeat) || __cpp_lib_ranges_repeat < 202207L
#error "标准库不支持特性__cpp_lib_ranges_repeat"
#endif

#if !defined(__cpp_lib_ranges_to_container) || __cpp_lib_ranges_to_container < 202202L
#error "标准库不支持特性__cpp_lib_ranges_to_container"
#endif

#if !defined(__cpp_lib_ranges_zip) || __cpp_lib_ranges_zip < 202110L
#error "标准库不支持特性__cpp_lib_ranges_zip"
#endif

#if !defined(__cpp_lib_source_location) || __cpp_lib_source_location < 201907L
#error "标准库不支持特性__cpp_lib_source_location"
#endif

#if !defined(__cpp_lib_span) || __cpp_lib_span < 202002L
#error "标准库不支持特性__cpp_lib_span"
#endif

#if !defined(__cpp_lib_three_way_comparison) || __cpp_lib_three_way_comparison < 201907L
#error "标准库不支持特性__cpp_lib_three_way_comparison"
#endif

#if !defined(__cpp_lib_to_underlying) || __cpp_lib_to_underlying < 202102L
#error "标准库不支持特性__cpp_lib_to_underlying"
#endif

#if !defined(__cpp_lib_unreachable) || __cpp_lib_unreachable < 202202L
#error "标准库不支持特性__cpp_lib_unreachable"
#endif

#if !defined(__cpp_lib_variant) || __cpp_lib_variant < 202106L
#error "标准库不支持特性__cpp_lib_variant"
#endif

// 以下特性在受支持工具链上缺少一致的 feature-test 宏，直接以编译期检查确认

namespace
{
    // 测试代码使用了类类型非类型模板参数
    struct class_nttp_argument_t
    {
        int value;
    };

    template <class_nttp_argument_t value>
    struct class_nttp_probe_t
    {
    };

    using class_nttp_probe = class_nttp_probe_t<class_nttp_argument_t{0}>;
}  // namespace
