#include <engine/graphics/opengl/GLWindow.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <iostream>

namespace engine::graphics::opengl {

GLWindow::GLWindow(
    GLGraphicsDevice& device,
    GLFWwindow* glfw_window
) : device(device), context(device.gl_create_context(glfw_window)) {}

uint32_t GLWindow::get_width() const {
    int width, height;
    glfwGetFramebufferSize(context->get_glfw_window(), &width, &height);
    assert(width != 0);
    return width;
}

uint32_t GLWindow::get_height() const {
    int width, height;
    glfwGetFramebufferSize(context->get_glfw_window(), &width, &height);
    assert(height != 0);
    return height;
}

void GLWindow::swap_buffers() {
    glfwSwapBuffers(context->get_glfw_window());
}

}
