#pragma once
#include <algorithm>
#include <cmath>

#include <engine/app/input/InputHandler.h>
#include <engine/util/error.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// TODO don't assume perspective projection, should have PerspectiveCamera and OrthographicCamera
//   both extending Camera

// a Camera should know how to generate a projection and view matrix from internal state
class Camera {
public:
    Camera(
        glm::vec3 pos = glm::vec3(0),
        glm::vec3 dir = glm::vec3(0, 0, 1)
    ) : pos(pos), dir(dir) 
    {
        update_matrices();
    }
    virtual ~Camera() = default;

    glm::vec3 get_pos() const {
        return pos;
    }
    glm::vec3 get_dir() const {
        return dir;
    }
    glm::vec2 get_dim() const {
        return dim;
    }
    glm::mat4 get_projection() const {
        return projection;
    }
    glm::mat4 get_view() const {
        return view;
    }

    void set_dim(glm::vec2 _dim) {
        if(_dim.x <= 0 || _dim.y <= 0) {
            engine::util::throw_error("dim components must be strictly positive");
        }
        dim = _dim;
        update_matrices();
    }
    void set_near(float _near) {
        if(_near <= 0) {
            engine::util::throw_error("near must be strictly positive");
        }
        near = _near;
        update_matrices();
    }
    void set_far(float _far) {
        if(_far <= 0) {
            engine::util::throw_error("far must be strictly positive");
        }
        far = _far;
        update_matrices();
    }
    void set_fov(float radians) {
        if(radians <= 0) {
            engine::util::throw_error("FOV must be strictly positive");
        }
        fov = radians;
        update_matrices();
    }

    virtual void on_cursor_position(const engine::app::CursorPositionEvent& ev) {}
    virtual bool on_mouse_button(const engine::app::MouseButtonEvent& ev) { return false; }
    virtual bool on_scroll(const engine::app::ScrollEvent& ev) { return false; }
    virtual bool on_key(const engine::app::KeyEvent& ev) { return false; }
    virtual void on_focus_lost() {}
    virtual void update(float dt) {}

protected:
    void set_pos(glm::vec3 _pos) {
        pos = _pos;
        update_matrices();
    }
    void set_dir(glm::vec3 _dir) {
        dir = _dir;
        update_matrices();
    }

private:
    void update_matrices() {
        float aspect = dim.x / dim.y;
        projection = glm::perspective(
            fov,
            aspect,
            near, far
        );
        view = glm::lookAt(pos, pos + dir, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    glm::vec3 pos;
    glm::vec3 dir;

    // viewport dimensions in pixels
    glm::vec2 dim = glm::vec2(1.0f);

    // near and far clip planes in world coordinates
    float near = 0.01f;
    float far = 100.0f;

    // vertical FOV
    float fov = glm::radians(60.0f);

    glm::mat4 projection;
    glm::mat4 view;
};

// move around with WASD, Space goes up, Shift goes down
class FreeCamera : public Camera {
public:
    FreeCamera() : Camera()
    {
        update_dir();
    }

    void set_yaw(float rad) {
        yaw = rad;
        update_dir();
    }
    void set_pitch(float rad) {
        pitch = rad;
        update_dir();
    }
    using Camera::set_pos;

    float get_movement_speed() const {
        return movement_speed;
    }
    float& get_movement_speed() {
        return movement_speed;
    }

    bool on_key(const engine::app::KeyEvent& ev) override {
        using engine::app::Key;
        using engine::app::KeyAction;
        bool down = ev.action != KeyAction::Release;
        switch(ev.key) {
            case Key::W: key_forward = down; return true;
            case Key::A: key_left = down; return true;
            case Key::S: key_back = down; return true;
            case Key::D: key_right = down; return true;
            case Key::Space: key_up = down; return true;
            case Key::LeftShift: key_down_left = down; return true;
            case Key::RightShift: key_down_right = down; return true;
            default: return false;
        }
    }

    void on_focus_lost() override {
        key_forward = false;
        key_left = false;
        key_back = false;
        key_right = false;
        key_up = false;
        key_down_left = false;
        key_down_right = false;
    }

    void on_cursor_position(const engine::app::CursorPositionEvent& ev) override {
        cursor_pos = ev.pos;
        if(!dragging) return;

        glm::vec2 delta = ev.pos - drag_mouse_start;
        drag_mouse_start = ev.pos;
        yaw += delta.x * drag_radians_per_pixel;
        pitch -= delta.y * drag_radians_per_pixel;
        pitch = std::clamp(pitch, glm::radians(-89.0f), glm::radians(89.0f));
        update_dir();
    }

    bool on_mouse_button(const engine::app::MouseButtonEvent& ev) override {
        using engine::app::MouseButton;
        using engine::app::MouseButtonAction;
        if(ev.button != MouseButton::Button1) return false;
        if(ev.action == MouseButtonAction::Press) {
            dragging = true;
            drag_mouse_start = cursor_pos;
            return true;
        }
        if(ev.action == MouseButtonAction::Release) {
            dragging = false;
            return true;
        }
        return false;
    }

    void update(float dt) override {
        float cos_yaw = std::cos(yaw);
        float sin_yaw = std::sin(yaw);
        glm::vec3 forward(sin_yaw, 0.0f, -cos_yaw);
        glm::vec3 right(cos_yaw, 0.0f, sin_yaw);

        glm::vec3 move(0.0f);
        if(key_forward) move += forward;
        if(key_back) move -= forward;
        if(key_right) move += right;
        if(key_left) move -= right;
        float horizontal_len = glm::length(move);
        if(horizontal_len > 0.0f) move /= horizontal_len;
        if(key_up) move.y += 1.0f;
        if(key_down_left || key_down_right) move.y -= 1.0f;
        if(move != glm::vec3(0.0f)) {
            set_pos(get_pos() + move * movement_speed * dt);
        }
    }

private:
    void update_dir() {
        float cos_pitch = std::cos(pitch);
        float sin_pitch = std::sin(pitch);
        float cos_yaw = std::cos(yaw);
        float sin_yaw = std::sin(yaw);
        set_dir(glm::vec3(
            sin_yaw * cos_pitch,
            sin_pitch,
            -cos_yaw * cos_pitch
        ));
    }

    float yaw = 0.0f;
    float pitch = 0.0f;
    bool dragging = false;
    glm::vec2 cursor_pos = glm::vec2(0.0f);
    glm::vec2 drag_mouse_start = glm::vec2(0.0f);
    float drag_radians_per_pixel = 0.005f;

    bool key_forward = false;
    bool key_left = false;
    bool key_back = false;
    bool key_right = false;
    bool key_up = false;
    bool key_down_left = false;
    bool key_down_right = false;
    float movement_speed = 1.0f;    // units per second
};

// TODO later
class OrbitCamera : public Camera {
public:

private:


};
