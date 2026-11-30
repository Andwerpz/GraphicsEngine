#pragma once
#include <charconv>
#include <optional>
#include <string_view>
#include <system_error>
#include <type_traits>

#include <engine/ui/widget/TextField.h>

namespace engine::ui {

namespace {

// parses the entire string as the type T
// if the text is invalid, then returns std::nullopt
template <typename T>
std::optional<T> parse_number(std::string_view text) {
    if(text.empty()) return std::nullopt;

    const char* first = text.data();
    const char* last = first + text.size();

    T value{};
    std::from_chars_result result;
    if constexpr(std::is_floating_point_v<T>) {
        result = std::from_chars(first, last, value, std::chars_format::fixed);
    } else {
        result = std::from_chars(first, last, value);
    }

    if(result.ec != std::errc{} || result.ptr != last) return std::nullopt;
    return value;
}

} // namespace

// a TextField that only accepts text that parses as some numeric type T
template <typename T>
class NumberField : public TextField {
    static_assert(
        std::is_arithmetic_v<T> && !std::is_same_v<T, bool>,
        "NumberField<T> requires a numeric type"
    );

public:
    NumberField(UIContext& context) : TextField(context) {
        set_hint_text("enter a number");
        set_validator([](const std::string& text) { return parse_number<T>(text).has_value(); });
    }

    // get the parsed number, if it is valid
    std::optional<T> get_number() const {
        return parse_number<T>(get_input_text());
    }
};

}