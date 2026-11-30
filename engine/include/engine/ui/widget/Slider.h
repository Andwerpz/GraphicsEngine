#pragma once

#include <glm/glm.hpp>

#include <engine/ui/NodeStateColor.h>
#include <engine/ui/UINode.h>
#include <engine/ui/node/DragHandle.h>
#include <engine/ui/node/NumberLabel.h>
#include <engine/util/Signal.h>
#include <engine/util/error.h>

#include <iostream>

namespace engine::ui {

template <typename T>
class Slider : public UINode, public engine::util::SignalHandler {
    static_assert(
        std::is_arithmetic_v<T> && !std::is_same_v<T, bool>,
        "Slider<T> requires a numeric type"
    );

    // foreground is slightly brighter than background
    static inline constexpr glm::vec4 FOREGROUND_COLOR = {0.3, 0.3, 0.3, 0.4};

    static inline constexpr glm::vec4 VALUE_TEXT_COLOR = glm::vec4(1);
    static inline constexpr float TEXT_MARGIN = 3.0f;

public:
    Slider(
        UIContext& context
    ) : UINode(context),
        engine::util::SignalHandler(),
        background_color(NodeStateColor::create_default(*this)),
        foreground_color(NodeStateColor::create_default(*this, FOREGROUND_COLOR)),
        drag_handle(emplace_child<DragHandle>(context)),
        value_text(emplace_child<NumberLabel<T>>(context, value, "engine://res/fonts/consolas.ttf", 12.0))
    {
        // drag handle
        drag_handle.set_anchor(glm::vec2(0), glm::vec2(1));
        bind(
            drag_handle.get_drag_begin_signal(),
            [&]() {
                glm::vec2 mouse_pos = get_mouse_pos();
                double width = get_dim().x;
                set_fraction(mouse_pos.x / width);
            }
        );
        bind(
            drag_handle.get_move_signal(),
            [&](glm::vec2 delta) {
                glm::vec2 mouse_pos = get_mouse_pos();
                double width = get_dim().x;
                set_fraction(mouse_pos.x / width);
            }
        );

        // value text
        value_text.set_anchor(glm::vec2(0), glm::vec2(1));
        value_text.set_margin_min(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_margin_max(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_color(VALUE_TEXT_COLOR);
        value_text.set_should_clip(true);
        value_text.do_right_alignment(true);
        value_text.do_horizontal_centering(false);
        value_text.do_vertical_centering(true);
    }

    double get_fraction() const {
        return fraction;
    }
    void set_fraction(double _fraction) {
        fraction = glm::clamp(_fraction, 0.0, 1.0);
        double v = double(min) + (double(max) - double(min)) * fraction;
        if constexpr(std::is_integral_v<T>) v = std::round(v);
        value = std::clamp(static_cast<T>(v), min, max);
        value_text.set_value(value);
        move_signal.invoke(value);
    }

    void set_value(T val) {
        val = glm::clamp(val, min, max);
        if(val == value) return;
        double span = double(max) - double(min);
        fraction = span == 0.0 ? 0.0 : glm::clamp((double(val) - double(min)) / span, 0.0, 1.0);
        value = val;
        value_text.set_value(value);
    }

    T get_min() const {
        return min;
    }
    T get_max() const {
        return max;
    }
    void set_bounds(T _min, T _max) {
        if(_min > _max) {
            engine::util::throw_error("slider min must be less than max");
        }
        min = _min;
        max = _max;
        set_fraction(fraction);
    }
    void set_min(T val) {
        set_bounds(val, max);
    }
    void set_max(T val) {
        set_bounds(min, val);
    }

    engine::util::Signal<T>& get_move_signal() {
        return move_signal;
    }

private:
    void render_content(UIRenderer& renderer) override {
        // draw background
        renderer.draw_rect(
            {
                {0, 0}, 
                get_dim()
            }, 
            background_color.get_color()
        );

        // draw bar
        renderer.draw_rect(
            {
                {0, 0}, 
                {get_dim().x * fraction, get_dim().y}
            }, 
            foreground_color.get_color()
        );
    }

    // how full is the slider? in range [0, 1]
    double fraction = 0.0f;

    // min/max bounds on the value
    T min = 0;
    T max = 1;

    // linearly interpolated on fraction between [min, max] 
    T value = 0;

    // invoked when the slider gets moved by some mouse drag
    engine::util::Signal<T> move_signal;

    // the background on the slider bar
    NodeStateColor background_color;

    // the slider bar itself
    NodeStateColor foreground_color;

    // node used to handle cursor drags
    DragHandle& drag_handle;

    // text used to display the current value
    NumberLabel<T>& value_text;
};

}
