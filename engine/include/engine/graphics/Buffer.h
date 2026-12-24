#pragma once
#include <cstdint>
#include <engine/util/macro.h>

namespace engine::graphics {

enum class BufferUsage {
    Vertex,     // holding geometric primitive information
    Index,      // indexing into other buffers during rendering
    Uniform,    // read-only shader parameters
    Storage,    // general shader readable/writable buffer
};

enum class BufferFrequency {
    Static,     // contents remain unchanged after initialization
    Dynamic,    // contents may be changed between executions
};

struct BufferDesc {
    // size of buffer in bytes
    uint64_t size = 1;

    // what is this buffer meant to be used for
    BufferUsage usage = BufferUsage::Storage;

    // how often is this buffer going to be updated from the CPU
    BufferFrequency frequency = BufferFrequency::Static;
};

// a Buffer represents some contiguous memory on the GPU
class Buffer {
public:
    NON_COPYABLE_NON_MOVABLE(Buffer);
    virtual ~Buffer() = default;

    BufferDesc get_desc() const {
        return desc;
    }
    uint64_t get_size() const {
        return desc.size;
    }
    BufferUsage get_usage() const {
        return desc.usage;
    }
    BufferFrequency get_frequency() const {
        return desc.frequency;
    }

    // replaces [offset, offset + size) in this buffer with data
    virtual void upload_data(
        const void* data,
        uint64_t size,
        uint64_t offset = 0
    ) = 0;

    // copies subarray [src_offset, src_offset + size) from other to 
    // [dst_offset, dst_offset + size) in this buffer
    virtual void copy_data(
        Buffer& other,
        uint64_t size,
        uint64_t src_offset = 0,
        uint64_t dst_offset = 0
    ) = 0;

protected:
    Buffer(BufferDesc desc) : desc(desc) {}

    // properties of this buffer
    BufferDesc desc;
};

}