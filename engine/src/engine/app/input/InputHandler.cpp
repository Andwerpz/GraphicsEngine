#include <engine/app/input/InputHandler.h>
#include <engine/app/TaskLoop.h>
#include <engine/graphics/opengl/GLWindow.h>
#include <engine/graphics/opengl/GLContext.h>
#include <engine/util/error.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

namespace engine::app {

// helper to get GLFW modifiers
// currently, this doesn't accurately report caps and num lock
int get_glfw_mods(GLFWwindow* window) {
    auto down = [&](int key) { 
        return glfwGetKey(window, key) == GLFW_PRESS; 
    };
    int mods = 0;
    if(down(GLFW_KEY_LEFT_SHIFT)   || down(GLFW_KEY_RIGHT_SHIFT))   mods |= GLFW_MOD_SHIFT;
    if(down(GLFW_KEY_LEFT_CONTROL) || down(GLFW_KEY_RIGHT_CONTROL)) mods |= GLFW_MOD_CONTROL;
    if(down(GLFW_KEY_LEFT_ALT)     || down(GLFW_KEY_RIGHT_ALT))     mods |= GLFW_MOD_ALT;
    if(down(GLFW_KEY_LEFT_SUPER)   || down(GLFW_KEY_RIGHT_SUPER))   mods |= GLFW_MOD_SUPER;
    return mods;
};

InputHandler::~InputHandler() {
    // remove GLFW input polling task
    // TODO
}

void InputHandler::add_window(Window& window) {
    if(contains(window)) return;
    windows.insert(&window);

    // create signals for this window
    cursor_position_signals.try_emplace(&window);
    mouse_button_signals.try_emplace(&window);
    scroll_signals.try_emplace(&window);
    key_signals.try_emplace(&window);

    // create hooks in the actual window to drive signals
    if(dynamic_cast<engine::graphics::opengl::GLWindow*>(&window) != nullptr) {
        // GLFW window
        auto& gl_window = dynamic_cast<engine::graphics::opengl::GLWindow&>(window);

        // create callback context struct
        GLFWCallbackContext* glfw_context = new GLFWCallbackContext();
        glfw_context->handler = this;
        glfw_context->window = &window;
        glfw_contexts.insert({&window, glfw_context});

        // install GLFW callback handlers
        GLFWwindow* glfw_window = gl_window.get_context().get_glfw_window();
        glfwSetWindowUserPointer(glfw_window, glfw_context);

        glfwSetCursorPosCallback(
            glfw_window,
            [](GLFWwindow* glfw_window, double xpos, double ypos) -> void {
                GLFWCallbackContext* context = (GLFWCallbackContext*) glfwGetWindowUserPointer(glfw_window);
                assert(context != nullptr);
                InputHandler* handler = context->handler;
                Window* window = context->window;
                if(handler->cursor_position_signals.contains(window)) {
                    auto& signal = handler->cursor_position_signals.at(window);
                    CursorPositionEvent ev;
                    ev.pos = {xpos, ypos};
                    signal.invoke(ev);
                }
            }
        );
        glfwSetMouseButtonCallback(
            glfw_window,
            [](GLFWwindow* glfw_window, int button, int action, int mods) -> void {
                GLFWCallbackContext* context = (GLFWCallbackContext*) glfwGetWindowUserPointer(glfw_window);
                assert(context != nullptr);
                InputHandler* handler = context->handler;
                Window* window = context->window;
                if(handler->mouse_button_signals.contains(window)) {
                    auto& signal = handler->mouse_button_signals.at(window);
                    MouseButtonEvent ev = MouseButtonEvent::translate_glfw_mouse_button_event(button, action, mods);
                    signal.invoke(ev);
                }
            }
        );
        glfwSetScrollCallback(
            glfw_window,
            [](GLFWwindow* glfw_window, double xoffset, double yoffset) -> void {
                GLFWCallbackContext* context = (GLFWCallbackContext*) glfwGetWindowUserPointer(glfw_window);
                assert(context != nullptr);
                InputHandler* handler = context->handler;
                Window* window = context->window;
                if(handler->scroll_signals.contains(window)) {
                    auto& signal = handler->scroll_signals.at(window);
                    ScrollEvent ev = ScrollEvent::translate_glfw_scroll_event(xoffset, yoffset, get_glfw_mods(glfw_window));
                    signal.invoke(ev);
                }
            }
        );
        glfwSetKeyCallback(
            glfw_window,
            [](GLFWwindow* glfw_window, int key, int scancode, int action, int mods) -> void {
                GLFWCallbackContext* context = (GLFWCallbackContext*) glfwGetWindowUserPointer(glfw_window);
                assert(context != nullptr);
                InputHandler* handler = context->handler;
                Window* window = context->window;
                if(handler->key_signals.contains(window)) {
                    auto& signal = handler->key_signals.at(window);
                    KeyEvent ev = KeyEvent::translate_glfw_key_event(key, scancode, action, mods);
                    signal.invoke(ev);
                }
            }
        );

        // install glfw poller
        install_glfw_polling_task();
    }
    else assert(false);
}

bool InputHandler::contains(Window& window) {
    for(Window* _window : windows) {
        if(_window == &window) {
            return true;
        }
    }
    return false;
}

InputHandler::CursorPositionSignal_t& InputHandler::get_cursor_position_signal(Window& window) {
    if(!windows.contains(&window)) {
        engine::util::throw_error("Trying to get signal of window not managed by InputHandler");
    }
    return cursor_position_signals.at(&window);
}

InputHandler::MouseButtonSignal_t& InputHandler::get_mouse_button_signal(Window& window) {
    if(!windows.contains(&window)) {
        engine::util::throw_error("Trying to get signal of window not managed by InputHandler");
    }
    return mouse_button_signals.at(&window);
}

InputHandler::ScrollSignal_t& InputHandler::get_scroll_signal(Window& window) {
    if(!windows.contains(&window)) {
        engine::util::throw_error("Trying to get signal of window not managed by InputHandler");
    }
    return scroll_signals.at(&window);
}

InputHandler::KeySignal_t& InputHandler::get_key_signal(Window& window) {
    if(!windows.contains(&window)) {
        engine::util::throw_error("Trying to get signal of window not managed by InputHandler");
    }
    return key_signals.at(&window);
}

void InputHandler::install_glfw_polling_task() {
    if(installed_glfw_polling_task) return;
    task_loop.add_periodic_task(
        "InputHandler GLFW Event Poller",
        []() -> void {
            glfwPollEvents();
        },
        std::chrono::milliseconds(1)
    );
    installed_glfw_polling_task = true;
}

}