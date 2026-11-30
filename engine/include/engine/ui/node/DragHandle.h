#pragma once
#include <functional>
#include <engine/ui/node/Container.h>
#include <engine/util/Signal.h>

namespace engine::ui {

// a DragHandle knows how to get dragged by the user pressing on it and moving the cursor
// it allows a user to register callbacks to get drag events

class DragHandle : public Container {
public:
    DragHandle(
        UIContext& context
    ) : Container(context) {}

    engine::util::Signal<>& get_drag_begin_signal() {
        return drag_begin_signal;
    }
    engine::util::Signal<>& get_drag_end_signal() {
        return drag_end_signal;
    }
    engine::util::Signal<glm::vec2>& get_move_signal() {
        return move_signal;
    }

private:
    void on_cursor_position(const CursorPositionEvent& ev) override {
        if(is_dragging) {
            glm::vec2 cur_mouse = get_absolute_mouse_pos();
            glm::vec2 diff = cur_mouse - drag_start_mouse;
            move_signal.invoke(diff);
        }
    }

    bool on_mouse_button(const MouseButtonEvent& ev) override {
        // MB1 down on the header will initiate a window drag
        if(ev.button == MouseButton::Button1 && ev.action == MouseButtonAction::Press) {
            is_dragging = true;
            drag_start_mouse = get_absolute_mouse_pos();
            drag_begin_signal.invoke();
            return true;
        }

        // MB1 up will end a window drag
        if(ev.button == MouseButton::Button1 && ev.action == MouseButtonAction::Release) {
            is_dragging = false;
            drag_end_signal.invoke();
            return true;
        }

        // consume all mouse events
        return true;
    }

    // invoked when a drag is started
    engine::util::Signal<> drag_begin_signal;

    // invoked when a drag is ended
    engine::util::Signal<> drag_end_signal;

    // invoked when the cursor moves during a drag
    // passes in the total delta since the start of the drag
    engine::util::Signal<glm::vec2> move_signal;

    // if true, the window will adjust its position to be the same relative to the mouse
    bool is_dragging = false;

    // absolute mouse position recorded when a drag starts
    glm::vec2 drag_start_mouse;
};

}