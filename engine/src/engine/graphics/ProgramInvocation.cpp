#include <engine/graphics/ProgramInvocation.h>
#include <engine/graphics/Program.h>
#include <engine/graphics/ShaderInterface.h>
#include <engine/graphics/ShaderResource.h>
#include <engine/graphics/GraphicsDevice.h>
#include <engine/graphics/Buffer.h>
#include <engine/util/error.h>

#include <cassert>
#include <stdexcept>
#include <iostream>

namespace engine::graphics {

ProgramInvocation::ProgramInvocation(
    GraphicsDevice& device,
    Program& program
) : device(device),
    program(program) 
{   
    ShaderInterface& program_interface = program.get_interface();
    for(auto i = program_interface.get_resources().begin(); i != program_interface.get_resources().end(); i++) {
        const ShaderResource& resource_interface = i->second;
        switch(resource_interface.base_type) {
            case ShaderResourceType::UniformBuffer: {
                // generate a default uniform buffer
                uint64_t buffer_size = resource_interface.uniform_buffer.blockvar.size;
                auto buffer = device.create_buffer(
                    buffer_size,
                    BufferUsage::Uniform,
                    BufferFrequency::Dynamic
                );
                bind_uniform_buffer(resource_interface.name, *buffer);
                uniform_buffers.emplace_back(std::move(buffer));
                break;
            }
        }
    }
}

ProgramInvocation::~ProgramInvocation() = default;

void ProgramInvocation::bind_uniform_buffer(std::string_view name, Buffer& uniform_buffer) {
    ShaderInterface& program_interface = program.get_interface();
    ShaderResourceLocation location = program_interface.get_resource_location(std::string(name));

    // check underlying resource binding
    if(program_interface.get_resource_type(location) != ShaderResourceType::UniformBuffer) {
        engine::util::throw_error("bind_uniform_buffer underlying resource descriptor is not UniformBuffer");
    }

    // given buffer needs to be of type uniform
    if(uniform_buffer.get_usage() != BufferUsage::Uniform) {
        engine::util::throw_error("buffer needs to be a uniform buffer");
    }

    // make sure buffer is large enough
    const ShaderResource& resource_interface = program_interface.get_resource(location);
    uint64_t required_size = resource_interface.uniform_buffer.blockvar.size;
    if(uniform_buffer.get_size() < required_size) {
        engine::util::throw_error("uniform buffer not large enough, required size : " + std::to_string(required_size));
    }

    // bind resource
    bind_resource(location, ResourceBinding::create_uniform_buffer(uniform_buffer));
}

void ProgramInvocation::bind_sampled_texture(std::string_view name, const Texture& texture, const Sampler& sampler) {
    ShaderInterface& program_interface = program.get_interface();
    ShaderResourceLocation location = program_interface.get_resource_location(std::string(name));
    const ShaderResource& resource = program_interface.get_resource(location);
    
    // check underlying resource binding
    if(resource.base_type != ShaderResourceType::SampledTexture) {
        engine::util::throw_error("bind_sampled_texture underlying resource descriptor is not SampledTexture");
    }

    // make sure texture dimension is correct
    const ShaderImageType& image_type = resource.sampled_texture.image_type;
    if(image_type.dimension != texture.get_dimension()) {
        engine::util::throw_error("bind_sampled_texture texture dimension mismatch");
    }
    
    // bind resource
    bind_resource(location, ResourceBinding::create_sampled_texture(texture, sampler));
}

Buffer& ProgramInvocation::get_uniform_buffer(ShaderResourceLocation location) {
    ResourceBinding& resource = get_resource(location);
    if(resource.type != ShaderResourceType::UniformBuffer) {
        engine::util::throw_error("get_uniform_buffer requires underlying resource to be of type UniformBuffer");
    }
    assert(resource.uniform_buffer.buffer != nullptr);
    return *resource.uniform_buffer.buffer;
}

template<typename T>
UniformToken<T> ProgramInvocation::get_uniform(std::string_view _addr) {
    std::string addr(_addr);

    // parsing methods, these strip off the relevant parts and modify the original string
    auto get_struct_member_name = [](std::string& addr) -> std::string {
        // make sure addr isn't empty
        if(addr.size() == 0) {
            engine::util::throw_error("empty addr when getting struct member name");
        }
        // everything before the first '.', '[', or end of string, is the member name
        std::string retval;
        for(int i = 0; i < addr.size(); i++) {
            if(addr[i] == '.') {
                // strip the period off as well
                retval = addr.substr(0, i);
                addr = addr.substr(i + 1);
                return retval;
            }
            if(addr[i] == '[') {
                // don't strip the opening bracket
                retval = addr.substr(0, i);
                addr = addr.substr(i);
                return retval;
            }
        }
        retval = addr;
        addr = "";
        return retval;
    };
    auto get_array_index = [](std::string& addr) -> uint32_t {
        // make sure addr isn't empty
        if(addr.size() == 0) {
            engine::util::throw_error("empty addr when getting array index");
        }
        // make sure that the first char is '['
        if(addr[0] != '[') {
            engine::util::throw_error("first char should be '['");
        }
        // parse until we see a ']'
        bool found_index = false;
        std::string index_str;
        for(int i = 1; i < addr.size(); i++) {
            if(addr[i] == ']') {
                found_index = true;
                index_str = addr.substr(1, i - 1);
                addr = addr.substr(i + 1);
                break;
            }
        }
        if(!found_index) {
            engine::util::throw_error("could not find closing bracket");
        }
        // if there is a '.' after the ']', remove it
        if(addr.size() > 0 && addr[0] == '.') {
            addr = addr.substr(1);
        }
        // try to convert index string into unsigned integer
        try {
            return std::stoull(index_str);
        } catch(std::runtime_error e) {
            engine::util::throw_error("failed to convert index str : " + std::string(e.what()));
        }
    };

    // figure out which uniform buffer this address refers to
    auto get_buffer_name = [&](std::string& addr) -> std::string {
        try {
            return get_struct_member_name(addr);
        } catch(std::runtime_error e) {
            engine::util::throw_error("addr does not refer to a buffer");
        }
    };
    auto get_buffer_location = [&](std::string& addr) -> std::pair<uint32_t, uint32_t> {
        // find the resource in the interface that has name equal to the addr buffer name
        std::string buffer_name = get_buffer_name(addr);
        ShaderInterface& interface = program.get_interface();
        return interface.get_resource_location(buffer_name);
    };

    // make sure location corresponds to a uniform buffer
    auto location = get_buffer_location(addr);
    ResourceBinding& resource = get_resource(location);
    if(resource.type != ShaderResourceType::UniformBuffer) {
        engine::util::throw_error("addr refers to a resource that is not a uniform buffer");
    }

    // get blockvar
    const ShaderResource& interface_resource = program.get_interface().get_resource(location);
    assert(interface_resource.base_type == ShaderResourceType::UniformBuffer);
    const ShaderType* type = &interface_resource.uniform_buffer.type;
    const ShaderBlockVariable* blockvar = &interface_resource.uniform_buffer.blockvar;

    // figure out byte offset into buffer
    uint64_t offset = 0;
    while(true) {
        // array indexing
        if(blockvar->array_info.dimensions.size() != 0) {
            uint64_t curr_offset = 0;
            const std::vector<uint64_t>& dimensions = blockvar->array_info.dimensions;
            for(int i = 0; i < dimensions.size(); i++) {
                assert(std::holds_alternative<ShaderArrayType>(type->type));
                const ShaderArrayType& array_type = std::get<ShaderArrayType>(type->type);
                assert(dimensions[i] == array_type.dimension);

                // get array index, make sure it isn't out of bounds
                uint32_t array_index = get_array_index(addr);
                if(array_index >= dimensions[i]) {
                    engine::util::throw_error("array index " + std::to_string(array_index) + " out of bounds");
                }

                // index into array
                curr_offset = (curr_offset * dimensions[i]) + array_index;
                type = array_type.base_type.get();
            }
            curr_offset *= blockvar->array_info.stride;
            offset += curr_offset;
        }

        // struct members
        if(blockvar->struct_info.members.size() != 0) {
            const std::vector<ShaderBlockVariable>& members = blockvar->struct_info.members;
            assert(std::holds_alternative<ShaderStructType>(type->type));
            const ShaderStructType& struct_type = std::get<ShaderStructType>(type->type);
            assert(members.size() == struct_type.members.size());
            
            // find member with name
            bool found_member = false;
            std::string member_name = get_struct_member_name(addr);
            for(int i = 0; i < members.size(); i++) {
                const ShaderBlockVariable& member = members[i];
                if(member.name == member_name) {
                    assert(struct_type.members[i].name == member_name);
                    found_member = true;
                    type = struct_type.members[i].type.get();
                    offset += member.offset;
                    blockvar = &member;
                    break;
                }
            }
            if(!found_member) {
                engine::util::throw_error("unable to find member with name : \"" + member_name + "\"");
            }
        }

        // see if we should stop
        // should stop if type is some scalar, vector, or matrix type 
        if(
            std::holds_alternative<ShaderScalarType>(type->type) ||
            std::holds_alternative<ShaderVectorType>(type->type) ||
            std::holds_alternative<ShaderMatrixType>(type->type) 
        ) {
            break;
        }
    }

    // validate that the type is appropriate for the uniform variable being referenced
    bool is_valid = false;
    auto type_error = [&type](std::string exp_type) -> void {
        engine::util::throw_error("type mismatch, expected " + exp_type + ", got " + to_string(*type));
    };
    if constexpr(std::is_same_v<T, int>) {
        if(!std::holds_alternative<ShaderScalarType>(type->type)) {
            type_error("int");
        }
        if(std::get<ShaderScalarType>(type->type) != ShaderScalarType::Int) {
            type_error("int");
        }
        is_valid = true;
    }
    else if constexpr(std::is_same_v<T, float>) {
        if(!std::holds_alternative<ShaderScalarType>(type->type)) {
            type_error("float");
        }
        if(std::get<ShaderScalarType>(type->type) != ShaderScalarType::Float) {
            type_error("float");
        }
        is_valid = true;
    }
    else if constexpr(std::is_same_v<T, glm::vec2>) {
        if(!std::holds_alternative<ShaderVectorType>(type->type)) {
            type_error("vec2");
        }
        const ShaderVectorType& vector_type = std::get<ShaderVectorType>(type->type);
        if(vector_type.base_type != ShaderScalarType::Float || vector_type.dimension != 2) {
            type_error("vec2");
        }
        is_valid = true;
    }
    else if constexpr(std::is_same_v<T, glm::vec3>) {
        if(!std::holds_alternative<ShaderVectorType>(type->type)) {
            type_error("vec3");
        }
        const ShaderVectorType& vector_type = std::get<ShaderVectorType>(type->type);
        if(vector_type.base_type != ShaderScalarType::Float || vector_type.dimension != 3) {
            type_error("vec3");
        }
        is_valid = true;
    }
    else if constexpr(std::is_same_v<T, glm::mat4>) {
        if(!std::holds_alternative<ShaderMatrixType>(type->type)) {
            type_error("mat4");
        }
        const ShaderMatrixType& matrix_type = std::get<ShaderMatrixType>(type->type);
        if(
            matrix_type.base_type != ShaderScalarType::Float || 
            matrix_type.rows != 4 || matrix_type.cols != 4
        ) {
            type_error("mat4");
        }
        is_valid = true;
    }
    else {
        engine::util::throw_error("invalid type");
    }

    // create token
    UniformToken<T> token;
    token.offset = offset;
    token.location = location;
    return token;
}

static_assert(sizeof(int) == 4);
template UniformToken<int>
ProgramInvocation::get_uniform<int>(std::string_view);
void ProgramInvocation::set_uniform(UniformToken<int> token, int val) {
    Buffer& buffer = get_uniform_buffer(token.location);
    assert(buffer.get_usage() == BufferUsage::Uniform);
    buffer.upload_data(&val, 4, token.offset);
}

static_assert(sizeof(float) == 4);
template UniformToken<float>
ProgramInvocation::get_uniform<float>(std::string_view);
void ProgramInvocation::set_uniform(UniformToken<float> token, float val) {
    Buffer& buffer = get_uniform_buffer(token.location);
    assert(buffer.get_usage() == BufferUsage::Uniform);
    buffer.upload_data(&val, 4, token.offset);
}

static_assert(sizeof(glm::vec2) == 4 * 2);
template UniformToken<glm::vec2>
ProgramInvocation::get_uniform<glm::vec2>(std::string_view);
void ProgramInvocation::set_uniform(UniformToken<glm::vec2> token, glm::vec2 val) {
    Buffer& buffer = get_uniform_buffer(token.location);
    assert(buffer.get_usage() == BufferUsage::Uniform);
    buffer.upload_data(&val, 4 * 2, token.offset);
}

static_assert(sizeof(glm::vec3) == 4 * 3);
template UniformToken<glm::vec3>
ProgramInvocation::get_uniform<glm::vec3>(std::string_view);
void ProgramInvocation::set_uniform(UniformToken<glm::vec3> token, glm::vec3 val) {
    Buffer& buffer = get_uniform_buffer(token.location);
    assert(buffer.get_usage() == BufferUsage::Uniform);
    buffer.upload_data(&val, 4 * 3, token.offset);
}

static_assert(sizeof(glm::mat4) == 4 * 4 * 4);
template UniformToken<glm::mat4>
ProgramInvocation::get_uniform<glm::mat4>(std::string_view);
void ProgramInvocation::set_uniform(UniformToken<glm::mat4> token, glm::mat4 val) {
    Buffer& buffer = get_uniform_buffer(token.location);
    assert(buffer.get_usage() == BufferUsage::Uniform);
    buffer.upload_data(&val, 4 * 4 * 4, token.offset);
}

void ProgramInvocation::bind_resource(ShaderResourceLocation location, ResourceBinding resource) {
    dirty_resources.insert(location);
    bound_resources[location] = resource;
}

ProgramInvocation::ResourceBinding& ProgramInvocation::get_resource(ShaderResourceLocation location) {
    if(!bound_resources.contains(location)) {
        engine::util::throw_error("no resource at location");
    }
    return bound_resources.at(location);
}

void ProgramInvocation::validate_resource_bindings() {
    // just make sure that the number of bound resources matches the number of resources in the interface
    // when resources are bound, it should be verified that they are being bound against a slot
    //   that exists in the interface, and that the slot will accept them, so just making sure
    //   the amount of bound resources matches is sufficient.
    ShaderInterface& interface = program.get_interface();
    assert(bound_resources.size() <= interface.get_resources().size());
    if(bound_resources.size() != interface.get_resources().size()) {
        engine::util::throw_error("program invocation has unbound resource");
    }
}


RenderingProgramInvocation::RenderingProgramInvocation(
    GraphicsDevice& device,
    Program& program
) : ProgramInvocation(device, program) {
    // derive vertex attribute layout from program interface
    // vertex attributes should be input variables to the program
    std::set<uint32_t> used_locations;
    for(auto& [location, input_var] : program.get_interface().get_inputs()) {
        uint32_t nr_locations = input_var.nr_locations;
        
        // all locations claimed by this input variable should be unused
        // I think the shader should fail to compile if not
        for(uint32_t _loc = location; _loc < location + nr_locations; _loc++) {
            assert(!used_locations.contains(_loc));
            used_locations.insert(_loc);
        }

        // add as vertex attribute
        attributes.emplace(location, VertexAttribute {
            .location = location,
            .nr_locations = nr_locations
        });
    }
}

void RenderingProgramInvocation::bind_vertex_attribute(
    std::string_view name,
    const Buffer& buffer,
    uint32_t offset,
    uint32_t stride,
    VertexInputRate rate,
    VertexFormat format
) {
    uint32_t location = program.get_interface().get_input_location(std::string(name));

    // make sure an attribute exists at location
    if(!attributes.contains(location)) {
        engine::util::throw_error("vertex attribute does not exist at location : " + std::to_string(location));
    }

    // make sure the buffer is a vertex buffer
    if(buffer.get_usage() != BufferUsage::Vertex) {
        engine::util::throw_error("buffer binding to vertex attribute needs to be a vertex buffer");
    }

    // add binding
    VertexAttribute& attr = attributes.at(location);
    attr.buffer = &buffer;
    attr.offset = offset;
    attr.stride = stride;
    attr.rate = rate;
    attr.format = format;
    bound_attributes.insert(location);
    dirty_attributes.insert(location);
}

void RenderingProgramInvocation::bind_index_buffer(
    const Buffer& buffer,
    IndexFormat format
) {
    // make sure the buffer is an index buffer
    if(buffer.get_usage() != BufferUsage::Index) {
        engine::util::throw_error("bind_index_buffer buffer needs to be an index buffer");
    }

    // add binding
    index_buffer.emplace((IndexBufferBinding) {
        &buffer,
        format
    });
    dirty_index_buffer = true;
}

void RenderingProgramInvocation::bind_render_target(
    RenderTarget& target
) {
    // make sure render target is validated
    if(!target.is_validated()) {
        engine::util::throw_error("render target must be validated before being bound to program invocation");
    }

    // check bound textures against interface
    // make sure all output interface variables have a corresponding output in the target
    for(const auto& [location, output_var] : program.get_interface().get_outputs()) {
        if(!target.has_output(location)) {
            engine::util::throw_error("render target does not have an output for variable : " + output_var.name);
        }

        // TODO make sure type of output is compatible?
    }

    // set render target
    render_target.emplace(&target);
    dirty_render_target = true;

    // set default clip rect
    clip_min_x = 0;
    clip_min_y = 0;
    clip_width = target.get_width();
    clip_height = target.get_height();
}

void RenderingProgramInvocation::draw(
    uint32_t nr_primitives, 
    uint32_t nr_instances,
    uint32_t first_primitive,
    uint32_t first_instance
) {
    // validate
    validate_resource_bindings();
    if(bound_attributes.size() != attributes.size()) {
        engine::util::throw_error("must bind all vertex attributes before drawing");
    }
    if(!render_target.has_value()) {
        engine::util::throw_error("must bind render target before drawing");
    }

    // call subclass impl
    draw_impl(
        nr_primitives,
        nr_instances,
        first_primitive,
        first_instance
    );
}

void RenderingProgramInvocation::do_depth_testing(bool val) {
    depth_testing = val;
}

void RenderingProgramInvocation::do_clear_color(bool val) {
    if(val) clear_flags |= ClearFlags::Color;
    else clear_flags &= ~ClearFlags::Color;
}

void RenderingProgramInvocation::do_clear_depth(bool val) {
    if(val) clear_flags |= ClearFlags::Depth;
    else clear_flags &= ~ClearFlags::Depth;
}

void RenderingProgramInvocation::do_clipping(bool val) {
    clipping = val;
}

void RenderingProgramInvocation::set_clip_rect(
    int32_t min_x,
    int32_t min_y,
    uint32_t width,
    uint32_t height
) {
    clip_min_x = min_x;
    clip_min_y = min_y;
    clip_width = width;
    clip_height = height;
}

}