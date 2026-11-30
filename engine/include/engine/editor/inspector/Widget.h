#pragma once
#include <algorithm>
#include <engine/editor/inspector/Inspector.h>
#include <engine/util/Signal.h>
#include <engine/ui/widget/Slider.h>
#include <engine/ui/widget/TextField.h>
#include <engine/ui/widget/TextButton.h>
#include <engine/ui/widget/ToggleButton.h>
#include <engine/ui/node/DragHandle.h>
#include <engine/ui/node/NumberLabel.h>
#include <engine/ui/NodeStateColor.h>
#include <iostream>

namespace engine::editor {

// a Widget should have a reference to some externally owned value
//   and a corresponding Lifetime for that value
// it should throw away the reference to the value in the case the Lifetime dies
template<>
class Inspector::Widget<void> : public Node, public engine::ui::UINode, public engine::util::Endpoint<> {
public:
    Widget(
        Inspector& inspector,
        UIContext& context,
        Lifetime& lifetime
    ) : Node(inspector),
        engine::ui::UINode(context)
    {
        link(lifetime);
    }

    // sets the height of this node and does a relayout
    void request_height(uint32_t _height) {
        height = _height;
        get_inspector().relayout();
    }

private:
    void relayout() override {
        // this widget is visible if the search query is a substring of the path
        // make the match case insensitive
        const std::string& query = inspector.search.get_input_text();
        visible = std::search(
            get_path().begin(), get_path().end(),
            query.begin(), query.end(),
            [](unsigned char a, unsigned char b) {
                return std::tolower(a) == std::tolower(b);
            }
        ) != get_path().end();
        set_hidden(!visible);
    }
};

template <typename T>
class Inspector::Widget : public Widget<void> {
public:
    Widget(
        Inspector& inspector,
        UIContext& context,
        Lifetime& lifetime,
        T& _value
    ) : Widget<void>(inspector, context, lifetime),
        value(&_value)
    {
        // do nothing
    }

    // should throw away reference to value
    void deactivate() {
        value = nullptr;
    }

    // returns whether or not the value is alive
    bool is_value_alive() const {
        return value != nullptr;
    }

    const T& get_value() const {
        assert(is_value_alive());
        return *value;
    }
    void set_value(T val) {
        assert(is_value_alive());
        *value = val;
    }

    void on_unlink(engine::util::Link* link) override {
        deactivate();
    }

private:
    // nullptr when deactivated
    T* value;
};

template <typename T>
class Inspector::SliderWidget : public Inspector::Widget<T>, public engine::util::SignalHandler {
public:
    SliderWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        T& value,
        T min, T max
    ) : Inspector::Widget<T>(inspector, context, lifetime, value),
        slider(this->template emplace_child<engine::ui::Slider<T>>(context))
    {
        slider.set_anchor(glm::vec2(0), glm::vec2(1));
        slider.set_bounds(min, max);
        slider.set_value(value);
        bind(
            slider.get_move_signal(),
            [&](T val) {
                if(this->is_value_alive()) {
                    this->set_value(val);
                }
            }
        );
    }

private:
    void update_impl(float dt) override {
        if(!this->is_value_alive()) return;
        slider.set_value(this->get_value());
    }

    engine::ui::Slider<T>& slider;
};

template <typename T>
class Inspector::DragWidget : public Inspector::Widget<T>, public engine::util::SignalHandler {
    static inline constexpr glm::vec4 VALUE_TEXT_COLOR = glm::vec4(1);
    static inline constexpr float TEXT_MARGIN = 3.0f;

public:
    DragWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        T& value,
        float speed
    ) : Inspector::Widget<T>(inspector, context, lifetime, value),
        speed(speed),
        drag_handle(this->template emplace_child<engine::ui::DragHandle>(context)),
        value_text(this->template emplace_child<engine::ui::NumberLabel<T>>(context, value)),
        background_color(engine::ui::NodeStateColor::create_default(*this))
    {
        this->drag_handle.set_anchor(glm::vec2(0), glm::vec2(1));
        bind(
            this->drag_handle.get_drag_begin_signal(),
            [&]() {
                if(this->is_value_alive()) {
                    drag_start_value = this->get_value();
                    value_text.set_value(this->get_value());
                }
            }
        );
        bind(
            this->drag_handle.get_move_signal(),
            [&](glm::vec2 delta) {
                if(this->is_value_alive()) {
                    this->set_value(drag_start_value + delta.x * this->speed);
                    value_text.set_value(this->get_value());
                }
            }
        );

        value_text.set_anchor(glm::vec2(0), glm::vec2(1));
        value_text.set_margin_min(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_margin_max(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_color(VALUE_TEXT_COLOR);
        value_text.set_should_clip(true);
        value_text.do_right_alignment(true);
        value_text.do_horizontal_centering(false);
        value_text.do_vertical_centering(true);
    }

private:
    void update_impl(float dt) override {
        if(!this->is_value_alive()) return;
        value_text.set_value(this->get_value());
    }

    void render_content(engine::ui::UIRenderer& renderer) override {
        renderer.draw_rect(
            {
                {0, 0},
                this->get_dim()
            },
            background_color.get_color()
        );
    }

    engine::ui::DragHandle& drag_handle;
    engine::ui::NumberLabel<T>& value_text;

    engine::ui::NodeStateColor background_color;

    float speed;
    T drag_start_value;
};

template <typename T>
class Inspector::WatchWidget : public Inspector::Widget<const T>, public engine::util::SignalHandler {
    static inline constexpr glm::vec4 VALUE_TEXT_COLOR = glm::vec4(1);
    static inline constexpr float TEXT_MARGIN = 3.0f;

public:
    WatchWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        const T& value
    ) : Inspector::Widget<const T>(inspector, context, lifetime, value),
        value_text(this->template emplace_child<engine::ui::NumberLabel<T>>(context, value))
    {
        value_text.set_anchor(glm::vec2(0), glm::vec2(1));
        value_text.set_margin_min(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_margin_max(glm::vec2(TEXT_MARGIN, 0));
        value_text.set_color(VALUE_TEXT_COLOR);
        value_text.set_should_clip(true);
        value_text.do_right_alignment(true);
        value_text.do_horizontal_centering(false);
        value_text.do_vertical_centering(true);
    }

private:
    void update_impl(float dt) override {
        value_text.set_value(this->get_value());
    }

    engine::ui::NumberLabel<T>& value_text;
};

class Inspector::TextWidget : public Inspector::Widget<std::string>, public engine::util::SignalHandler {
public:
    TextWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        std::string& value
    ) : Inspector::Widget<std::string>(inspector, context, lifetime, value),
        field(this->emplace_child<engine::ui::TextField>(context))
    {
        field.set_anchor(glm::vec2(0), glm::vec2(1));
        field.set_hint_text("");
        field.set_input_text(value);
        bind(
            field.get_commit_signal(),
            [&](const std::string& text) {
                if(this->is_value_alive()) {
                    this->set_value(text);
                }
            }
        );
    }

private:
    void update_impl(float dt) override {
        if(!this->is_value_alive()) {
            field.set_editable(false);
            return;
        }
        field.set_input_text(this->get_value());
    }

    engine::ui::TextField& field;
};

class Inspector::ToggleWidget : public Inspector::Widget<bool>, public engine::util::SignalHandler {
public:
    ToggleWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        bool& value
    ) : Widget<bool>(inspector, context, lifetime, value),
        button(this->emplace_child<engine::ui::ToggleButton>(context, "toggle!"))
    {
        button.set_anchor(glm::vec2(0), glm::vec2(1));
        button.set_toggled(value);
        bind(
            button.get_toggle_signal(),
            [&](bool toggled) {
                if(this->is_value_alive()) {
                    this->set_value(toggled);
                }
            }
        );
    }

private:
    void update_impl(float dt) override {
        if(!this->is_value_alive()) return;
        button.set_toggled(this->get_value());
    }

    engine::ui::ToggleButton& button;
};

class Inspector::ButtonWidget : public Widget<void> {
public:
    ButtonWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime
    ) : Widget<void>(inspector, context, lifetime),
        button(this->emplace_child<engine::ui::TextButton>(context, "click!"))
    {
        button.set_anchor(glm::vec2(0), glm::vec2(1));
    }

    engine::util::Signal<>& get_click_signal() {
        return button.get_click_signal();
    }

private:
    engine::ui::TextButton& button;
};

template<glm::length_t L>
class Inspector::ColorWidget : public Inspector::Widget<glm::vec<L, float, glm::defaultp>>, public engine::util::SignalHandler {
    // color preview checkerboard
    static inline constexpr float CHECKER_SIZE = 10.0f;
    static inline constexpr glm::vec4 CHECKER_DARK = {0.15f, 0.15f, 0.15f, 1.0f};
    static inline constexpr glm::vec4 CHECKER_LIGHT = {0.30f, 0.30f, 0.30f, 1.0f};

    // channel slider colors
    static inline constexpr glm::vec4 CHANNEL_COLORS[4] = {
        {1, 0, 0, 0.4},
        {0, 1, 0, 0.4},
        {0, 0, 1, 0.4},
        {1, 1, 1, 0.4},
    };

    // gap between channel sliders and preview checkerboard
    static inline constexpr float GAP = 4.0f;

    class ChannelSlider : public engine::ui::Slider<float> {
        static inline constexpr float COLOR_RECT_WIDTH = 4.0f;
    public:
        ChannelSlider(
            engine::ui::UIContext& context,
            glm::vec4 channel_color
        ) : engine::ui::Slider<float>(context),
            channel_color(channel_color)
        {}

    private:
        void render_overlay(engine::ui::UIRenderer& renderer) override {
            renderer.draw_rect({{0, 0}, {COLOR_RECT_WIDTH, get_dim().y}}, channel_color);
        }
        glm::vec4 channel_color;
    };

public:
    ColorWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        glm::vec<L, float, glm::defaultp>& value
    ) : Inspector::Widget<glm::vec<L, float, glm::defaultp>>(inspector, context, lifetime, value)
    {
        glm::vec<L, float, glm::defaultp> current = this->get_value();
        for(glm::length_t i = 0; i < L; i++) {
            ChannelSlider& slider = this->template emplace_child<ChannelSlider>(context, CHANNEL_COLORS[i]);
            channels[i] = &slider;
            slider.set_bounds(0.0f, 1.0f);
            slider.set_value(current[i]);
            bind(
                slider.get_move_signal(),
                [this, i](float component) {
                    if(!this->is_value_alive()) return;
                    glm::vec<L, float, glm::defaultp> color = this->get_value();
                    color[i] = component;
                    this->set_value(color);
                }
            );
        }
    }

private:
    void update_impl(float dt) override {
        if(!this->is_value_alive()) return;
        glm::vec<L, float, glm::defaultp> color = this->get_value();
        for(glm::length_t i = 0; i < L; i++) {
            channels[i]->set_value(color[i]);
        }
    }

    void on_resize() override {
        float checker_size = this->get_dim().y;
        float channel_width = (this->get_dim().x - checker_size - GAP * L) / float(L);
        if(channel_width < 1.0f) channel_width = 1.0f;
        for(glm::length_t i = 0; i < L; i++) {
            float x = checker_size + GAP + i * (channel_width + GAP);
            channels[i]->set_anchor(glm::vec2(0, 0), glm::vec2(0, 1));
            channels[i]->set_offset(glm::vec2(x, 0));
            channels[i]->set_fixed_dim(glm::vec2(channel_width, 0));
        }
    }

    void render_content(engine::ui::UIRenderer& renderer) override {
        float checker_size = this->get_dim().y;
        if(checker_size <= 0.0f) return;

        // checkerboard background
        for(float y = 0; y < checker_size; y += CHECKER_SIZE) {
            for(float x = 0; x < checker_size; x += CHECKER_SIZE) {
                int cell = int(x / CHECKER_SIZE) + int(y / CHECKER_SIZE);
                glm::vec4 color = (cell % 2 == 0) ? CHECKER_DARK : CHECKER_LIGHT;
                float w = std::min(CHECKER_SIZE, checker_size - x);
                float h = std::min(CHECKER_SIZE, checker_size - y);
                renderer.draw_rect({{x, y}, {w, h}}, color);
            }
        }

        // color
        glm::vec4 color(0, 0, 0, 1);
        if(this->is_value_alive()) {
            for(glm::length_t i = 0; i < L; ++i) color[i] = this->get_value()[i];
        }
        renderer.draw_rect({{0, 0}, {checker_size, checker_size}}, color);
    }

    ChannelSlider* channels[L] = {};
};

// view-only preview of a 2D texture
class Inspector::TextureWidget : public Widget<const engine::graphics::Texture> {
    static inline constexpr uint32_t PREVIEW_HEIGHT = 200;
    static inline constexpr float CHECKER_SIZE = 10.0f;
    static inline constexpr glm::vec4 CHECKER_DARK = {0.15f, 0.15f, 0.15f, 1.0f};
    static inline constexpr glm::vec4 CHECKER_LIGHT = {0.30f, 0.30f, 0.30f, 1.0f};

public:
    TextureWidget(
        Inspector& inspector,
        engine::ui::UIContext& context,
        Inspector::Lifetime& lifetime,
        const engine::graphics::Texture& value
    ) : Widget<const engine::graphics::Texture>(inspector, context, lifetime, value)
    {
        if(value.get_dimension() != engine::graphics::TextureDimension::D2) {
            engine::util::throw_error("TextureWidget currently only supports 2D textures");
        }
        height = PREVIEW_HEIGHT;
    }

private:
    void render_content(engine::ui::UIRenderer& renderer) override {
        if(!this->is_value_alive()) return;
        const engine::graphics::Texture& texture = this->get_value();
        assert(texture.get_dimension() == engine::graphics::TextureDimension::D2);

        float widget_w = get_dim().x;
        float widget_h = get_dim().y;
        if(widget_w <= 0.0f || widget_h <= 0.0f) return;

        // figure out how big to make the texture rect
        float tex_w = static_cast<float>(texture.get_width());
        float tex_h = static_cast<float>(texture.get_height());
        float scale = std::min(widget_w / tex_w, widget_h / tex_h);
        float rect_w = tex_w * scale;
        float rect_h = tex_h * scale;
        float xoff = (widget_w - rect_w) * 0.5f;
        float yoff = (widget_h - rect_h) * 0.5f;

        // background checker
        uint32_t row = 0;
        for(float cy = yoff; cy < yoff + rect_h; cy += CHECKER_SIZE) {
            uint32_t col = 0;
            for(float cx = xoff; cx < xoff + rect_w; cx += CHECKER_SIZE) {
                glm::vec4 color = ((row + col) % 2 == 0) ? CHECKER_DARK : CHECKER_LIGHT;
                float cw = std::min(CHECKER_SIZE, xoff + rect_w - cx);
                float ch = std::min(CHECKER_SIZE, yoff + rect_h - cy);
                renderer.draw_rect({{cx, cy}, {cw, ch}}, color);
                col ++;
            }
            row ++;
        }

        // texture rect
        renderer.draw_rect(
            Rect2 {{xoff, yoff}, {rect_w, rect_h}}, 
            texture
        );
    }
};

}