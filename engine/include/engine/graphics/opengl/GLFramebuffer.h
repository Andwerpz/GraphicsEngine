#pragma once
#include <cstddef>
#include <cstdint>
#include <glad/glad.h>
#include <span>

#include <engine/graphics/Texture.h>
#include <engine/util/macro.h>

namespace engine::graphics::opengl {

class GLGraphicsDevice;
class GLContext;
class GLTexture;
class GLRenderbuffer;

class GLFramebuffer {
    friend class GLGraphicsDevice;

public:
    ~GLFramebuffer();
    NON_COPYABLE_NON_MOVABLE(GLFramebuffer);

    GLuint get_handle() {
        return handle;
    }

    GLContext& get_context() {
        return context;
    }

    // binds a texture surface as the color attachment 'GL_COLOR_ATTACHMENT0 + index'
    void gl_bind_color_attachment(
        uint32_t index,
        TextureSurface surface
    );

    // binds a renderbuffer as the depth attachment 'GL_DEPTH_ATTACHMENT'
    void gl_bind_depth_renderbuffer(
        GLRenderbuffer& renderbuffer
    );

    // binds a texture surface as the depth attachment 'GL_DEPTH_ATTACHMENT'
    void gl_bind_depth_texture(
        TextureSurface surface
    );

    // establishes the fragment shader output -> framebuffer color attachment mapping
    // for example, if we had 'bufs = {GL_COLOR_ATTACHMENT2, GL_NONE, GL_COLOR_ATTACHMENT1}'
    // then that would represent the mapping 
    //   output0 -> GL_COLOR_ATTACHMENT2
    //   output1 -> discarded
    //   output2 -> GL_COLOR_ATTACHMENT1
    void gl_set_draw_buffers(std::initializer_list<GLenum> bufs);
    void gl_set_draw_buffers(std::span<GLenum> bufs);

    // sets the buffer that operations like glReadPixels and glBlitFramebuffer operate on
    // must be set to some color attachment with an underlying buffer attached or GL_NONE
    void gl_set_read_buffer(GLenum buf);

    // returns true if is complete, false otherwise
    bool gl_is_complete();
  
private:
    GLFramebuffer(
        GLGraphicsDevice& device, 
        GLContext& context, 
        GLuint handle
    ) : device(device), context(context), handle(handle) {}

    GLFramebuffer() = delete;

    void _gl_set_draw_buffers(size_t count, const GLenum* bufs);

    // attaches a texture surface to this framebuffer
    void gl_attach_texture(
        GLenum attachment,
        TextureSurface surface
    );

    // the device that created this framebuffer
    GLGraphicsDevice& device;

    // the opengl context this framebuffer belongs to
    GLContext& context;

    // OpenGL resource handle
    GLuint handle;
};

}