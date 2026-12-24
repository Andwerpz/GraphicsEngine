#pragma once
#include <memory>

#include "../ProgramInvocation.h"

#include "GLVertexArray.h"
#include "GLFramebuffer.h"
#include "GLRenderbuffer.h"

namespace engine::graphics {
class Buffer;
class Texture;
}

namespace engine::graphics::opengl {

class GLRenderingProgram;
class GLComputeProgram;
class GLGraphicsDevice;

class GLRenderingProgramInvocation : public engine::graphics::RenderingProgramInvocation {
    friend class GLGraphicsDevice;
    friend class GLRenderingProgram;

private:
    GLRenderingProgramInvocation(
        GLGraphicsDevice& device,
        GLRenderingProgram& program
    );

	// underlying graphics API
	GLGraphicsDevice& gl_device;

	// underlying program
	GLRenderingProgram& gl_program;

    // framebuffer owned by this invocation
    // depth buffer is generated and attached to framebuffer if needed
    std::unique_ptr<GLFramebuffer> gl_framebuffer = nullptr;
    std::unique_ptr<GLRenderbuffer> gl_depth_buffer = nullptr;

    // vertex array owned by this invocation
    // should be in the same context as gl_framebuffer
    std::unique_ptr<GLVertexArray> gl_vertex_array = nullptr;

    // whether or not gl_framebuffer points to an opengl window framebuffer
    bool rendering_to_window;

    // dimensions of the surfaces bound to gl_framebuffer
    // will default to [1, 1] in the case there are no surfaces bound
    uint32_t target_width = 1;
    uint32_t target_height = 1;

    // builds gl_framebuffer with the currently bound output surfaces
    // if necessary, also builds gl_depth_buffer and binds it to itself
    void build_framebuffer();

    // builds gl_vertex_array with the currently bound input attributes
    // assumes gl_framebuffer has already been built
    void build_vertex_array();

	void draw_impl(
        uint32_t nr_primitives,
        uint32_t nr_instances,
        uint32_t first_primitive,
        uint32_t first_instance
    ) override;

    void clear_impl(ClearFlags flags) override;
};

class GLComputeProgramInvocation : public engine::graphics::ComputeProgramInvocation {
    // TODO
};

}