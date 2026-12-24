#include <engine/graphics/opengl/GLTexture.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>
#include <engine/util/error.h>

#include <cassert>

namespace engine::graphics::opengl {

GLTexture::~GLTexture() {
    if(handle != 0) {
        device.gl_delete_texture(*this);
    }
}

GLTexture::GLTexture(
    engine::graphics::TextureDesc desc,
    GLGraphicsDevice& device,
    GLuint handle
) : Texture(desc),
    device(device),
    handle(handle)
{
    // do nothing
}

void GLTexture::upload_data(
    const engine::graphics::TextureSurface& sub,
    const void* data
) {
    if(data == nullptr) {
        engine::util::throw_error("data cannot be nullptr");
    }
    assert(&sub.get_texture() == this);

    GLenum gl_format = GLGraphicsDevice::gl_format(get_format());
    GLenum gl_type = GLGraphicsDevice::gl_type(get_format());
    uint32_t mip_level = sub.get_mip_level();
    uint32_t width = get_width(mip_level);
    uint32_t height = get_height(mip_level);
    if(get_dimension() == engine::graphics::TextureDimension::D3) {
        glTextureSubImage3D(
            handle,
            mip_level,
            0, 0, sub.get_slice(),
            width,
            height,
            1,
            gl_format,
            gl_type,
            data
        );
    }
    else if(is_array() || is_cube()) {
        glTextureSubImage3D(
            handle,
            mip_level,
            0, 0, sub.get_layer(),
            width,
            height,
            1,
            gl_format,
            gl_type,
            data
        );
    }
    else {
        glTextureSubImage2D(
            handle,
            mip_level,
            0, 0,
            width,
            height,
            gl_format,
            gl_type,
            data
        );
    }
}

void GLTexture::readback_data(
    const engine::graphics::TextureSurface& sub,
    void* data
) {
    if(data == nullptr) {
        engine::util::throw_error("data cannot be nullptr");
    }
    assert(&sub.get_texture() == this);

    GLenum gl_format = GLGraphicsDevice::gl_format(get_format());
    GLenum gl_type = GLGraphicsDevice::gl_type(get_format());
    uint32_t mip_level = sub.get_mip_level();
    GLint z = 0;
    GLsizei height = static_cast<GLsizei>(get_height(mip_level));
    if(get_dimension() == engine::graphics::TextureDimension::D3) {
        z = static_cast<GLint>(sub.get_slice());
    }
    else if(is_array() || is_cube()) {
        z = static_cast<GLint>(sub.get_layer());
    }

    glGetTextureSubImage(
        handle,
        static_cast<GLint>(mip_level),
        0, 0, z,
        static_cast<GLsizei>(get_width(mip_level)),
        height,
        1,
        gl_format,
        gl_type,
        static_cast<GLsizei>(get_size(mip_level)),
        data
    );
}

void GLTexture::generate_mipmaps() {
    glGenerateTextureMipmap(handle);
}

}
