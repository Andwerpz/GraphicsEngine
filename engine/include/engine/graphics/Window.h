#pragma once
#include <cstdint>
#include <memory>
#include <engine/util/macro.h>
#include <engine/graphics/Surface.h>

namespace engine::graphics {

class Window;

// represents the window color channel
class WindowSurface : public Surface {
    friend class Window;

public:
    std::unique_ptr<Surface> clone() const override {
        return std::unique_ptr<Surface>(new WindowSurface(*this));
    }

    Window& get_window() const {
        return *window;
    }

    // a window surface is expired if the current size of the window is not equal
    //   to the dimensions when the surface was created
    // TODO currently, a window surface can un-expire if the window returns to its
    //   original construction size. Make it so that this stays expired
    //   perhaps we can have a resize counter on the window and the WindowSurface
    //   can compare the resize counter instead of the width + height
    bool is_expired() const override;

private:
    WindowSurface(Window& window);

    // reference to the window this surface refers to
    Window* window;
};

class Window {
public:
    Window() = default;

    // make Window non-moveable to make it have a stable address once allocated
    NON_COPYABLE_NON_MOVABLE(Window);
    virtual ~Window() = default;

    virtual uint32_t get_width() const = 0;
    virtual uint32_t get_height() const = 0;

    WindowSurface get_color_surface() {
        return WindowSurface(*this);
    }
};

inline WindowSurface::WindowSurface(
    Window& window
) : Surface(window.get_width(), window.get_height()),
    window(&window)
{
    // do nothing
}

inline bool WindowSurface::is_expired() const {
    return window->get_width() != get_width() || window->get_height() != get_height();
}

}
