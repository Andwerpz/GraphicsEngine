#pragma once
#include <string>
#include <optional>

#include "ShaderType.h"

namespace engine::graphics {

enum class ShaderResourceType {
    UniformBuffer,
    StorageBuffer,
    SampledTexture,
};

// maps types to byte offsets within a buffer
struct ShaderBlockVariable {
    std::string name;

    // in bytes
    uint64_t offset;    // global offset
    uint64_t size;

    struct StructInfo {
        std::vector<ShaderBlockVariable> members;
    } struct_info;

    struct ArrayInfo {
        // number of bytes between starts of adjacent elements
        uint64_t stride;

        // a dimension of 0 indicates that the dimension is only known at runtime
        std::vector<uint64_t> dimensions;
    } array_info;

    ShaderBlockVariable();
    ShaderBlockVariable(const ShaderBlockVariable& other);
    ShaderBlockVariable& operator=(const ShaderBlockVariable& other);
    bool operator==(const ShaderBlockVariable& other) const;
};

struct ShaderResource {
    ShaderResourceType base_type;
    std::string name;

    // requires a buffer of type Uniform
    struct UniformBuffer {
        ShaderType type;
        ShaderBlockVariable blockvar;
        UniformBuffer();
        UniformBuffer(ShaderType type, ShaderBlockVariable blockvar);
    } uniform_buffer;

    // requires a buffer of type Storage
    struct StorageBuffer {
        ShaderType type;
        ShaderBlockVariable blockvar;
        StorageBuffer();
        StorageBuffer(ShaderType type, ShaderBlockVariable blockvar);
    } storage_buffer;

    // requires a texture and a sampler
    struct SampledTexture {
        ShaderImageType image_type;
        SampledTexture();
        SampledTexture(ShaderImageType image_type);
    } sampled_texture;

    static ShaderResource create_uniform_buffer(
        std::string name, 
        ShaderType uniform_buffer_type,
        ShaderBlockVariable blockvar
    );
    static ShaderResource create_storage_buffer(
        std::string name,
        ShaderType storage_buffer_type,
        ShaderBlockVariable blockvar
    );
    static ShaderResource create_sampled_texture(
        std::string name,
        ShaderImageType image_type
    );

    bool operator==(const ShaderResource& other) const;
};
    
}