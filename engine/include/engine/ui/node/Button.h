#pragma once
#include <functional>
#include <engine/ui/node/Container.h>
#include <engine/util/Signal.h>

namespace engine::ui {

// some rectangular region that can be interacted with via mouse press

class Button : public Container {
public:
    Button(UIContext& context) : Container(context) {}

    engine::util::Signal<>& get_click_signal() {
        return click_signal;
    }

private:
    bool on_mouse_button(const MouseButtonEvent& ev) override {
        if(ev.action == engine::app::MouseButtonAction::Release && is_hovered()) {
            click_signal.invoke();
        }
        return true;
    }

    // signal invoked when this button is clicked
    engine::util::Signal<> click_signal;
};

}