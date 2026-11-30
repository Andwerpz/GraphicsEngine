#pragma once
#include <engine/graphics/Window.h>
#include <functional>
#include <set>
#include <map>
#include <glm/glm.hpp>

#include "MouseButtonEvent.h"
#include "ScrollEvent.h"
#include "KeyEvent.h"

#include <engine/util/Signal.h>

namespace engine::app {

// an InputHandler manages user input callbacks for graphics windows 
// it owns the callbacks and internally queues up the user input events
// it attaches to a task loop and creates reactive tasks that run to drain the user input events

class TaskLoop;

struct CursorPositionEvent {
    // position is given relative to the top left corner of the window
    glm::vec2 pos;
};

class InputHandler {
    using Window = engine::graphics::Window;
    using CursorPositionSignal_t = engine::util::Signal<const CursorPositionEvent&>;
    using MouseButtonSignal_t = engine::util::Signal<const MouseButtonEvent&>;
    using ScrollSignal_t = engine::util::Signal<const ScrollEvent&>;
    using KeySignal_t = engine::util::Signal<const KeyEvent&>;

public:
    InputHandler(TaskLoop& task_loop) : task_loop(task_loop) {}
    ~InputHandler();

    // register a window to be managed by this handler
    void add_window(Window& window);

    // returns true if this handler is handling the given window
    bool contains(Window& window);

    // get input signals
    CursorPositionSignal_t& get_cursor_position_signal(Window& window);
    MouseButtonSignal_t& get_mouse_button_signal(Window& window);
    ScrollSignal_t& get_scroll_signal(Window& window);
    KeySignal_t& get_key_signal(Window& window);

private:
    bool installed_glfw_polling_task = false;
    void install_glfw_polling_task();

    // task loop this handler is attached to
    TaskLoop& task_loop;

    // list of windows being handled
    std::set<Window*> windows;

    // mapping windows to signals
    std::map<Window*, CursorPositionSignal_t> cursor_position_signals;
    std::map<Window*, MouseButtonSignal_t> mouse_button_signals;
    std::map<Window*, ScrollSignal_t> scroll_signals;
    std::map<Window*, KeySignal_t> key_signals;

    // allocated when installing GLFW callbacks 
    // GLFW allows you to specify one void* that you can access in the callback
    // just give it a pointer to one of these structs so we can look up the user callbacks
    struct GLFWCallbackContext {
        InputHandler* handler;
        Window* window;
    };
    std::map<Window*, GLFWCallbackContext*> glfw_contexts;
};

}