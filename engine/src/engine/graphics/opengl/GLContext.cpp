#include <engine/graphics/opengl/GLContext.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>

namespace engine::graphics::opengl {

GLContext::GLContext(
    GLGraphicsDevice& device,
    GLFWwindow* glfw_window
) : device(device), glfw_window(glfw_window) {}

GLContext::~GLContext() {
    if(glfw_window != nullptr) {
        device.gl_delete_context(*this);
    }
}

}