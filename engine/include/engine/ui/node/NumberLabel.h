#pragma once
#include <engine/ui/node/Label.h>

namespace engine::ui {

template <typename T>
class NumberLabel : public Label {
    static_assert(
        std::is_arithmetic_v<T> && !std::is_same_v<T, bool>,
        "NumberLabel<T> requires a numeric type"
    );

public:
    NumberLabel(
        UIContext& context,
        T value,
        std::string_view font_addr,
        float font_size
    ) : Label(context, format_value(value), font_addr, font_size) {
        // do nothing
    }

    NumberLabel(
        UIContext& context,
        T value
    ) : Label(context, format_value(value)) {
        // do nothing
    }

    void set_value(T val) {
        value = val;
        set_text(format_value(value));
    }
    T get_value() const {
        return value;
    }

private:
    // returns a formatted string that reflects the given numeric value
    static std::string format_value(T value) {
        std::string text;
        if constexpr(std::is_floating_point_v<T>) {
            static constexpr int FLOAT_DECIMALS = 3;

            // convert large enough values into scientific notation
            if(std::abs(value) >= 1e9) {
                text = std::format("{:.{}e}", value, FLOAT_DECIMALS);
            }
            else {
                text = std::format("{:.{}f}", value, FLOAT_DECIMALS);
            }
        }
        else {
            text = std::format("{}", value);
        }
        return text;
    }

    // underlying numeric value
    T value;
};

}