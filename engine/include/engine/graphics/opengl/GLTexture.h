#pragma once
#include <cstdint>
#include <glad/glad.h>

#include "../Texture.h"
#include <engine/util/macro.h>

namespace engine::graphics::opengl {

class GLGraphicsDevice;

class GLTexture : public engine::graphics::Texture {
    friend class GLGraphicsDevice;

public:
    ~GLTexture();
    NON_COPYABLE_NON_MOVABLE(GLTexture);

    GLuint get_handle() const {
        return handle;
    }

    void upload_data(
        const engine::graphics::TextureSurface& surface,
        const void* data
    ) override;

    void readback_data(
        const engine::graphics::TextureSurface& surface,
        void* data
    ) override;

    void generate_mipmaps() override;

private:
    GLTexture(
        engine::graphics::TextureDesc desc,
        GLGraphicsDevice& device,
        GLuint handle
    );

    GLTexture() = delete;

    // the device that created this texture
    GLGraphicsDevice& device;

    // OpenGL resource handle
    GLuint handle;
};

}
