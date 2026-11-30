#pragma once
#include <engine/ui/UINode.h>
#include <engine/ui/node/Label.h>
#include <engine/ui/NodeStateColor.h>
#include <engine/ui/node/TextInput.h>

#include <engine/util/Signal.h>

namespace engine::ui {

// a TextField is just a TextInput with some rendering
class TextField : public TextInput, public engine::util::SignalHandler {
    static inline constexpr glm::vec4 HINT_TEXT_COLOR = {0.6, 0.6, 0.6, 0.5};
    static inline constexpr glm::vec4 VALID_TEXT_COLOR = {1.0, 1.0, 1.0, 1.0};
    static inline constexpr glm::vec4 INVALID_TEXT_COLOR = {1.0, 0.5, 0.5, 1.0};
    static inline constexpr float TEXT_MARGIN = 3.0f;

public:
    TextField(
        UIContext& context
    ) : TextInput(context),
        engine::util::SignalHandler(
            get_input_changed_signal(),
            [&](const std::string& input) {
                update_text();
            }
        ),
        text(emplace_child<Label>(context, "", "engine://res/fonts/consolas.ttf", 12.0)),
        color(NodeStateColor::create_default(*this))
    {
        // text
        text.set_anchor(glm::vec2(0), glm::vec2(1));
        text.set_margin_min(glm::vec2(TEXT_MARGIN, 0));
        text.set_margin_max(glm::vec2(TEXT_MARGIN, 0));
        text.set_should_clip(true);
        text.do_horizontal_centering(false);
        text.do_vertical_centering(true);
        update_text();
    }

    void set_hint_text(std::string _text) {
        hint_text = _text;
        update_text();
    }

private:
    // updates the rendered text Label to match the current state of the text field
    void update_text() {
        if(get_input_text().size() == 0) {
            // render hint text
            text.set_text(hint_text);
            text.set_color(HINT_TEXT_COLOR);
            text.do_right_alignment(false);
        }
        else {
            // render input text
            text.set_text(get_input_text());
            text.set_color(is_input_valid() ? VALID_TEXT_COLOR : INVALID_TEXT_COLOR);
            text.do_right_alignment(text.get_text_width() >= text.get_dim().x);
        }
    }

    void render_content(UIRenderer& renderer) override {
        // background rect
        renderer.draw_rect({{0, 0}, get_dim()}, color.get_color());
    }

    void render_overlay(UIRenderer& renderer) override {
        // cursor
        if(is_focused()) {
            float text_width = get_input_text().size() == 0 ? 0 : text.get_text_width();
            float cursor_xoff = TEXT_MARGIN + text_width;
            cursor_xoff = std::min(cursor_xoff, get_dim().x - TEXT_MARGIN * 2);
            cursor_xoff += 1;
            float cursor_yoff = TEXT_MARGIN;
            float cursor_width = 2.0f;
            float cursor_height = get_dim().y - TEXT_MARGIN * 2;
            renderer.draw_rect(Rect2 {{cursor_xoff, cursor_yoff}, {cursor_width, cursor_height}}, glm::vec4(1));
        }
    }

    // text rendered when there is no input text 
    std::string hint_text = "write something";

    // rendered text
    Label& text;

    // background color
    NodeStateColor color;
};

}