#pragma once
#include <cstdint>
#include <memory>
#include <filesystem>
namespace fs = std::filesystem;

#include <engine/util/macro.h>

#include "Buffer.h"
#include "Texture.h"
#include "Sampler.h"
#include "Shader.h"
#include "Program.h"
#include "ProgramInvocation.h"
#include "Window.h"

namespace engine::graphics {

class RenderingProgram;
class ComputeProgram;

class GraphicsDevice {
protected:
    using BufferUsage = engine::graphics::BufferUsage;
    using BufferFrequency = engine::graphics::BufferFrequency;
    using SamplerFilter = engine::graphics::SamplerFilter;
    using SamplerMipmapFilter = engine::graphics::SamplerMipmapFilter;
    using SamplerAddressMode = engine::graphics::SamplerAddressMode;
    using PrimitiveTopology = engine::graphics::PrimitiveTopology;
    using ShaderStage = engine::graphics::ShaderStage;
    using VertexInputRate = engine::graphics::VertexInputRate;
    using VertexFormat = engine::graphics::VertexFormat;
    using IndexFormat = engine::graphics::IndexFormat;

public:
    GraphicsDevice() = default;

    // make GraphicsDevice non-moveable to let it have a stable address once allocated
    NON_COPYABLE_NON_MOVABLE(GraphicsDevice);
    virtual ~GraphicsDevice() = default;

    // -- RESOURCES --
    virtual std::unique_ptr<Buffer> create_buffer(
        BufferDesc desc,
        const void* data = nullptr
    ) = 0;
    virtual std::unique_ptr<Texture> create_texture(
        TextureDesc desc
    ) = 0;
    virtual std::unique_ptr<Sampler> create_sampler(
        SamplerFilter min_filter = SamplerFilter::Linear,
        SamplerFilter mag_filter = SamplerFilter::Linear,
        SamplerMipmapFilter mipmap_filter = SamplerMipmapFilter::None,
        SamplerAddressMode address_u = SamplerAddressMode::Repeat,
        SamplerAddressMode address_v = SamplerAddressMode::Repeat,
        SamplerAddressMode address_w = SamplerAddressMode::Repeat
    ) = 0;

    // should compile the given shader for the underlying graphics device 
    virtual std::unique_ptr<Shader> create_shader(
        const std::string_view& source,
        ShaderStage stage,
        const fs::path& source_path = "path_not_provided"
    ) = 0;
    std::unique_ptr<Shader> create_shader(const fs::path& source_path);

    // create various types of programs using combinations of shaders
    virtual std::unique_ptr<RenderingProgram> create_rendering_program(
        Shader& vertex, 
        Shader& fragment,
        PrimitiveTopology primitive_topology
    ) = 0;
    virtual std::unique_ptr<ComputeProgram> create_compute_program(
        Shader& compute
    ) = 0;
    
    // TODO
    // // create various types of program invocations using combinations of shaders
    // // it just wraps the factory method to create the corresponding program
    // //   and makes the invocation own the program
    // std::unique_ptr<RenderingProgramInvocation> create_rendering_program_invocation(
    //     Shader& vertex, 
    //     Shader& fragment,
    //     PrimitiveTopology primitive_topology
    // );

    // creates a new window managed by this graphics device
    virtual std::unique_ptr<Window> create_window(
        uint32_t width = 800,
        uint32_t height = 600,
        const char* title = "my window"
    ) = 0;

    // -- ACTIONS --
    // make whatever was rendered since the last present() visible
    virtual void present(Window& window) = 0;

    // log errors to stdout
    virtual void poll_errors() = 0;
};

}

