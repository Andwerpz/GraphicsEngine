#pragma once
#include <glad/glad.h>
#include <engine/util/macro.h>

class GLFWwindow;

namespace engine::graphics::opengl {

class GLGraphicsDevice;

class GLContext {
    friend class GLGraphicsDevice;

public:
    ~GLContext();
    NON_COPYABLE_NON_MOVABLE(GLContext);

    GLFWwindow* get_glfw_window() const {
        return glfw_window;
    }
    
    bool operator==(const GLContext& other) const {
        return (&device == &other.device) && (glfw_window == other.glfw_window);
    }

    bool operator!=(const GLContext& other) const {
        return !(*this == other);
    }

private:
    GLContext(
        GLGraphicsDevice& device,
        GLFWwindow* glfw_window
    );

    GLContext() = delete;

    // the device that created this context
    GLGraphicsDevice& device;

    // underlying GLFW window
    GLFWwindow* glfw_window;
};

}