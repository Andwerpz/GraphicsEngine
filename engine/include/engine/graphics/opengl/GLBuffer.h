#pragma once
#include <cstdint>
#include <glad/glad.h>

#include "../Buffer.h"
#include <engine/util/macro.h>

namespace engine::graphics::opengl {

class GLGraphicsDevice;

class GLBuffer : public engine::graphics::Buffer {
    friend class GLGraphicsDevice;

public:
    ~GLBuffer() override;
    NON_COPYABLE_NON_MOVABLE(GLBuffer);

    GLuint get_handle() const {
        return handle;
    }

    void upload_data(
        const void* data,
        uint64_t size,
        uint64_t offset = 0
    ) override;

    void copy_data(
        Buffer& other,
        uint64_t size,
        uint64_t src_offset,
        uint64_t dst_offset
    ) override;

private:
    GLBuffer(
        BufferDesc desc,
        GLGraphicsDevice& device, 
        GLuint handle
    );

    GLBuffer() = delete;

    // the device that created this buffer
    GLGraphicsDevice& device;

    // OpenGL resource handle
    GLuint handle;
};

}

