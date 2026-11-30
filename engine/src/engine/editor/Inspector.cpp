#include <engine/editor/inspector/Inspector.h>
#include <engine/editor/inspector/Widget.h>

namespace engine::editor {

Inspector::Inspector(UIContext& context) :
    UINode(context),
    search(emplace_child<TextField>(context)),
    scroll_container(emplace_child<ScrollContainer>(context)),
    root(scroll_container.emplace_child<Group>(*this, context, Group::Kind::Root))
{
    // search
    search.set_anchor(glm::vec2(0), glm::vec2(1, 0));
    search.set_offset(glm::vec2(0, PADDING));
    search.set_fixed_dim(glm::vec2(0, ROW_HEIGHT));
    search.set_margin_min(glm::vec2(PADDING));
    search.set_margin_max(glm::vec2(PADDING));
    search.set_hint_text("search!");
    bind(
        search.get_input_changed_signal(),
        [&](const std::string&) {
            relayout();
        }
    );

    // scroll container
    // the height should be determined by the root node height
    scroll_container.set_anchor(glm::vec2(0, 0), glm::vec2(1, 1));
    scroll_container.do_vertical_scrolling(true);
    scroll_container.set_margin_min(glm::vec2(0, ROW_HEIGHT + PADDING * 2));

    // root
    root.set_anchor(glm::vec2(0, 0), glm::vec2(1, 1));

    relayout();
}

void Inspector::relayout() {
    // relayout root
    root.relayout();

    // set scroll container content height to match root height
    scroll_container.set_content_dim(glm::vec2(0, root.get_height()));
}

template <typename T>
Inspector::SliderWidget<T>& Inspector::slider(
    std::string name,
    Lifetime& lifetime,
    T& value,
    T min, T max
) {
    return add_widget<SliderWidget<T>>(name, lifetime, value, min, max);
}

#define INSTANTIATE_INSPECTOR_SLIDER(T)                         \
    template Inspector::SliderWidget<T>& Inspector::slider<T>(  \
        std::string,                                            \
        Inspector::Lifetime&,                                   \
        T&,                                                     \
        T, T                                                    \
    );
INSTANTIATE_INSPECTOR_SLIDER(int)
INSTANTIATE_INSPECTOR_SLIDER(long)
INSTANTIATE_INSPECTOR_SLIDER(float)
INSTANTIATE_INSPECTOR_SLIDER(double)

template<glm::length_t L, typename T, glm::qualifier Q>
void Inspector::slider(
    std::string name,
    Lifetime& lifetime,
    glm::vec<L, T, Q>& value,
    T min, T max
) {
    static constexpr const char* components[] = {"x", "y", "z", "w"};
    static_assert(L >= 1 && L <= 4);
    for(glm::length_t i = 0; i < L; ++i) {
        slider(name + "." + components[i], lifetime, value[i], min, max);
    }
}

#define INSTANTIATE_INSPECTOR_SLIDER_VEC(L, T)                  \
    template void Inspector::slider<L, T, glm::defaultp>(       \
        std::string,                                            \
        Inspector::Lifetime&,                                   \
        glm::vec<L, T, glm::defaultp>&,                         \
        T, T                                                    \
    );
#define INSTANTIATE_INSPECTOR_SLIDER_VECS(T)    \
    INSTANTIATE_INSPECTOR_SLIDER_VEC(2, T)      \
    INSTANTIATE_INSPECTOR_SLIDER_VEC(3, T)      \
    INSTANTIATE_INSPECTOR_SLIDER_VEC(4, T)
INSTANTIATE_INSPECTOR_SLIDER_VECS(int)
INSTANTIATE_INSPECTOR_SLIDER_VECS(long)
INSTANTIATE_INSPECTOR_SLIDER_VECS(float)
INSTANTIATE_INSPECTOR_SLIDER_VECS(double)

template <typename T>
Inspector::DragWidget<T>& Inspector::drag(
    std::string name,
    Lifetime& lifetime,
    T& value,
    float speed
) {
    return add_widget<DragWidget<T>>(name, lifetime, value, speed);
}

#define INSTANTIATE_INSPECTOR_DRAG(T)                       \
    template Inspector::DragWidget<T>& Inspector::drag<T>(  \
        std::string,                                        \
        Inspector::Lifetime&,                               \
        T&,                                                 \
        float                                               \
    );
INSTANTIATE_INSPECTOR_DRAG(int)
INSTANTIATE_INSPECTOR_DRAG(long)
INSTANTIATE_INSPECTOR_DRAG(float)
INSTANTIATE_INSPECTOR_DRAG(double)

template<glm::length_t L, typename T, glm::qualifier Q>
void Inspector::drag(
    std::string name,
    Lifetime& lifetime,
    glm::vec<L, T, Q>& value,
    float speed
) {
    static constexpr const char* components[] = {"x", "y", "z", "w"};
    static_assert(L >= 1 && L <= 4);
    for(glm::length_t i = 0; i < L; ++i) {
        drag(name + "." + components[i], lifetime, value[i], speed);
    }
}

#define INSTANTIATE_INSPECTOR_DRAG_VEC(L, T)                    \
    template void Inspector::drag<L, T, glm::defaultp>(         \
        std::string,                                            \
        Inspector::Lifetime&,                                   \
        glm::vec<L, T, glm::defaultp>&,                         \
        float                                                   \
    );
#define INSTANTIATE_INSPECTOR_DRAG_VECS(T)      \
    INSTANTIATE_INSPECTOR_DRAG_VEC(2, T)        \
    INSTANTIATE_INSPECTOR_DRAG_VEC(3, T)        \
    INSTANTIATE_INSPECTOR_DRAG_VEC(4, T)
INSTANTIATE_INSPECTOR_DRAG_VECS(int)
INSTANTIATE_INSPECTOR_DRAG_VECS(long)
INSTANTIATE_INSPECTOR_DRAG_VECS(float)
INSTANTIATE_INSPECTOR_DRAG_VECS(double)

template <typename T>
Inspector::WatchWidget<T>& Inspector::watch(
    std::string name,
    Lifetime& lifetime,
    const T& value
) {
    return add_widget<WatchWidget<T>>(name, lifetime, value);
}

#define INSTANTIATE_INSPECTOR_WATCH(T)                          \
    template Inspector::WatchWidget<T>& Inspector::watch<T>(    \
        std::string,                                            \
        Inspector::Lifetime&,                                   \
        const T&                                                \
    );
INSTANTIATE_INSPECTOR_WATCH(int)
INSTANTIATE_INSPECTOR_WATCH(long)
INSTANTIATE_INSPECTOR_WATCH(float)
INSTANTIATE_INSPECTOR_WATCH(double)

template<glm::length_t L, typename T, glm::qualifier Q>
void Inspector::watch(
    std::string name,
    Lifetime& lifetime,
    const glm::vec<L, T, Q>& value
) {
    static constexpr const char* components[] = {"x", "y", "z", "w"};
    static_assert(L >= 1 && L <= 4);
    for(glm::length_t i = 0; i < L; ++i) {
        watch(name + "." + components[i], lifetime, value[i]);
    }
}

#define INSTANTIATE_INSPECTOR_WATCH_VEC(L, T)                   \
    template void Inspector::watch<L, T, glm::defaultp>(        \
        std::string,                                            \
        Inspector::Lifetime&,                                   \
        const glm::vec<L, T, glm::defaultp>&                    \
    );
#define INSTANTIATE_INSPECTOR_WATCH_VECS(T)     \
    INSTANTIATE_INSPECTOR_WATCH_VEC(2, T)       \
    INSTANTIATE_INSPECTOR_WATCH_VEC(3, T)       \
    INSTANTIATE_INSPECTOR_WATCH_VEC(4, T)
INSTANTIATE_INSPECTOR_WATCH_VECS(int)
INSTANTIATE_INSPECTOR_WATCH_VECS(long)
INSTANTIATE_INSPECTOR_WATCH_VECS(float)
INSTANTIATE_INSPECTOR_WATCH_VECS(double)

Inspector::TextWidget& Inspector::text(
    std::string name,
    Lifetime& lifetime,
    std::string& value
) {
    return add_widget<TextWidget>(name, lifetime, value);
}

Inspector::ToggleWidget& Inspector::toggle(
    std::string name,
    Lifetime& lifetime,
    bool& value
) {
    return add_widget<ToggleWidget>(name, lifetime, value);
}

Inspector::ButtonWidget& Inspector::button(
    std::string name,
    Lifetime& lifetime
) {
    return add_widget<ButtonWidget>(name, lifetime);
}

Inspector::ColorWidget<3>& Inspector::color(
    std::string name,
    Lifetime& lifetime,
    glm::vec3& value
) {
    return add_widget<ColorWidget<3>>(name, lifetime, value);
}
Inspector::ColorWidget<4>& Inspector::color(
    std::string name,
    Lifetime& lifetime,
    glm::vec4& value
) {
    return add_widget<ColorWidget<4>>(name, lifetime, value);
}

Inspector::TextureWidget& Inspector::texture(
    std::string name,
    Lifetime& lifetime,
    const engine::graphics::Texture& value
) {
    return add_widget<TextureWidget>(name, lifetime, value);
}

}