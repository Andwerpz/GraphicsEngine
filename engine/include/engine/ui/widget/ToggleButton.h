#pragma once
#include <engine/ui/node/Label.h>
#include <engine/ui/node/Button.h>
#include <engine/ui/NodeStateColor.h>
#include <engine/util/Signal.h>

namespace engine::ui {

class ToggleButton : public Button, public engine::util::SignalHandler {
    using Font = engine::asset::Font;
    static inline constexpr glm::vec4 TOGGLED_TINT = {1.0, 1.0, 1.0, 0.08};
    static inline constexpr glm::vec4 TOGGLED_HOVERED_TINT = {1.0, 1.0, 1.0, 0.36};
    static inline constexpr glm::vec4 TOGGLED_CAPTURED_TINT = {1.0, 1.0, 1.0, 0.48};

public:
    ToggleButton(
        UIContext& context,
        std::string text,
        std::string_view font_addr = "engine://res/fonts/consolas.ttf",
        float font_size = 12.0f
    ) : Button(context),
        label(emplace_child<Label>(context, text, font_addr, font_size)),
        color(NodeStateColor::create_default(*this))
    {
        label.set_anchor(glm::vec2(0), glm::vec2(1));
        label.do_vertical_centering(true);
        label.do_horizontal_centering(true);

        color.add_state({"toggled", [&]() -> bool { return toggled; }});
        color.add_tint_rule({{"toggled"}, TOGGLED_TINT});
        color.add_tint_rule({{"toggled", "captured"}, TOGGLED_CAPTURED_TINT});
        color.add_tint_rule({{"toggled", "hovered"}, TOGGLED_HOVERED_TINT});
        bind(
            get_click_signal(),
            [&]() { set_toggled(!toggled); }
        );
    }

    void set_text(std::string text) {
        label.set_text(text);
    }

    void set_toggled(bool val) {
        toggled = val;
        toggle_signal.invoke(toggled);
    }
    bool is_toggled() const {
        return toggled;
    }

    engine::util::Signal<bool>& get_toggle_signal() {
        return toggle_signal;
    }

private:
    void render_content(UIRenderer& renderer) override {
        renderer.draw_rect({{0, 0}, get_dim()}, color.get_color());
    }

    bool toggled = false;

    // invoked whenever toggled changes
    engine::util::Signal<bool> toggle_signal;

    Label& label;
    NodeStateColor color;
};

}