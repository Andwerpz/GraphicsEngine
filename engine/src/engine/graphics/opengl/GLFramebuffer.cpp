#include <engine/graphics/opengl/GLFramebuffer.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>
#include <engine/graphics/opengl/GLTexture.h>
#include <engine/graphics/opengl/GLRenderbuffer.h>
#include <engine/util/error.h>

namespace engine::graphics::opengl {

GLFramebuffer::~GLFramebuffer() {
    if(handle != 0) {
        device.gl_delete_framebuffer(*this);
    }
}

void GLFramebuffer::gl_bind_color_attachment(
    uint32_t index,
    TextureSurface surface
) {
    gl_attach_texture(GL_COLOR_ATTACHMENT0 + index, surface);
}

void GLFramebuffer::gl_bind_depth_renderbuffer(
    GLRenderbuffer& renderbuffer
) {
    device.gl_set_context(context);
    glNamedFramebufferRenderbuffer(
        handle,
        GL_DEPTH_ATTACHMENT,
        GL_RENDERBUFFER,
        renderbuffer.get_handle()
    );
}

void GLFramebuffer::gl_bind_depth_texture(
    TextureSurface surface
) {
    gl_attach_texture(GL_DEPTH_ATTACHMENT, surface);
}

void GLFramebuffer::gl_attach_texture(
    GLenum attachment,
    TextureSurface surface
) {
    // get underlying texture
    if(!dynamic_cast<GLTexture*>(&surface.get_texture())) {
        engine::util::throw_error("underlying texture must be an OpenGL texture");
    }
    GLTexture& texture = dynamic_cast<GLTexture&>(surface.get_texture());

    device.gl_set_context(context);
    
    // see whether or not we need to take a single layer of the underlying texture
    bool use_layer = texture.is_array() || texture.is_cube() ||
        texture.get_dimension() == engine::graphics::TextureDimension::D3;

    if(use_layer) {
        GLint gl_layer = texture.get_dimension() == engine::graphics::TextureDimension::D3
            ? static_cast<GLint>(surface.get_slice())
            : static_cast<GLint>(surface.get_layer());
        glNamedFramebufferTextureLayer(
            handle,
            attachment,
            texture.get_handle(),
            static_cast<GLint>(surface.get_mip_level()),
            gl_layer
        );
    }
    else {
        glNamedFramebufferTexture(
            handle,
            attachment,
            texture.get_handle(),
            static_cast<GLint>(surface.get_mip_level())
        );
    }
}

void GLFramebuffer::gl_set_draw_buffers(
    std::initializer_list<GLenum> bufs
) {
    _gl_set_draw_buffers(bufs.size(), bufs.begin());
}

void GLFramebuffer::gl_set_draw_buffers(
    std::span<GLenum> bufs
) {
    _gl_set_draw_buffers(bufs.size(), bufs.data());
}

void GLFramebuffer::gl_set_read_buffer(GLenum buf) {
    device.gl_set_context(context);
    glNamedFramebufferReadBuffer(handle, buf);
}

void GLFramebuffer::_gl_set_draw_buffers(
    size_t count,
    const GLenum* bufs
) {
    device.gl_set_context(context);
    if(count == 0) {
        GLenum none = GL_NONE;
        glNamedFramebufferDrawBuffers(handle, 1, &none);
    }
    else {
        GLint max_draw_buffers = 0;
        glGetIntegerv(GL_MAX_DRAW_BUFFERS, &max_draw_buffers);
        if(count > max_draw_buffers) {
            engine::util::throw_error(
                "draw buffer count exceeds GL_MAX_DRAW_BUFFERS (" + std::to_string(max_draw_buffers) + ")"
            );
        }
        glNamedFramebufferDrawBuffers(
            handle, 
            static_cast<GLsizei>(count),
            bufs
        );
    }
}

bool GLFramebuffer::gl_is_complete() {
    device.gl_set_context(context);
    GLenum status = glCheckNamedFramebufferStatus(
        handle,
        GL_FRAMEBUFFER
    );
    return status == GL_FRAMEBUFFER_COMPLETE;
}

}

