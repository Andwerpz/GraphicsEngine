#pragma once
#include <functional>
#include <optional>
#include <string>

#include <engine/ui/UINode.h>
#include <engine/util/Signal.h>

namespace engine::ui {

// some rectangular region that can be focused and knows how to process keyboard input

// in order to reject some input strings, the user can optionally specify a 'validator'
//   which is just a method that will return true iff the given string is a valid input
// if no validator is set, then any input string will be considered valid

// after each time the input changes, the 'input_changed' callback will be invoked
// losing focus invokes the 'commit' callback when the input is valid
//   an invalid text will not invoke the commit callback and is left as is
class TextInput : public UINode {
public:
    TextInput(UIContext& context) : UINode(context) {}

    const std::string& get_input_text() const {
        return input_text;
    }

    // replaces the input text unless the field is being edited
    void set_input_text(std::string text) {
        if(is_focused()) return;
        _set_input_text(std::move(text));
    }

    engine::util::Signal<const std::string&>& get_input_changed_signal() {
        return input_changed_signal;
    }
    engine::util::Signal<const std::string&>& get_commit_signal() {
        return commit_signal;
    }

    void set_validator(std::function<bool(const std::string&)> value) {
        validator = std::move(value);
    }
    void set_editable(bool value) {
        editable = value;
    }
    bool is_editable() {
        return editable;
    }

    bool is_input_valid() const {
        if(!validator) return true;
        return validator(input_text);
    }

private:
    bool on_mouse_button(const MouseButtonEvent&) override {
        return true;
    }

    void on_focus_lost_impl() override {
        if(!is_input_valid()) return;
        commit_signal.invoke(input_text);
    }

    bool on_key(const KeyEvent& ev) override {
        if(!editable) return false;
        if(ev.action == KeyAction::Release) return false;

        if(ev.key == Key::Enter || ev.key == Key::NumPadEnter || ev.key == Key::Escape) {
            drop_focus();
            return true;
        }

        if(ev.key == Key::Backspace && (ev.action == KeyAction::Press || ev.action == KeyAction::Repeat)) {
            if(!input_text.empty()) {
                _set_input_text(input_text.substr(0, input_text.size() - 1));
            }
            return true;
        }
        std::optional<char> c = ev.to_char();
        if(!c.has_value()) return false;
        _set_input_text(input_text + *c);
        return true;
    }

    void _set_input_text(std::string text) {
        if(text == input_text) return;
        input_text = std::move(text);
        input_changed_signal.invoke(input_text);
    }

    bool focusable() const override {
        return editable;
    }

    // current input so far
    std::string input_text;

    // signal invoked whenever input_text changes
    engine::util::Signal<const std::string&> input_changed_signal;

    // signal invoked whenever input_text gets successfully committed
    engine::util::Signal<const std::string&> commit_signal;

    // method used to determine whether or not input_text is valid
    std::function<bool(const std::string&)> validator;

    // if false, ignores all key events and becomes unfocusable
    bool editable = true;
};

}
