#include <engine/graphics/opengl/GLProgramInvocation.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>
#include <engine/graphics/opengl/GLTexture.h>
#include <engine/graphics/opengl/GLWindow.h>
#include <engine/util/error.h>

#include <algorithm>
#include <cassert>
#include <vector>

namespace engine::graphics::opengl {

GLRenderingProgramInvocation::GLRenderingProgramInvocation(
    GLGraphicsDevice& device,
    GLRenderingProgram& program
) : RenderingProgramInvocation(device, program),
    gl_device(device),
    gl_program(program)
{
    // do nothing
}

void GLRenderingProgramInvocation::build_framebuffer() {
    bool should_build = gl_framebuffer.get() == nullptr || dirty_targets.size() || dirty_depth_target;
    if(!should_build) return;

    // aggregate properties of bound surfaces
    bool acked_surface = false;
    uint32_t old_width = target_width;
    uint32_t old_height = target_height;
    target_width = 1;
    target_height = 1;
    auto ack_surface = [&](Surface& surface) {
        bool to_window = dynamic_cast<WindowSurface*>(&surface);
        uint32_t w = surface.get_width();
        uint32_t h = surface.get_height();
        if(!acked_surface) {
            rendering_to_window = to_window;
            target_width = w;
            target_height = h;
            acked_surface = true;
        }
        if(to_window != rendering_to_window) {
            engine::util::throw_error("OpenGL rendering invocation does not support mixing window surfaces with other surfaces");
        }
        if(w != target_width || h != target_height) {
            engine::util::throw_error("all output surfaces must be the same dimension");
        }
    };
    for(auto& [location, target] : targets) {
        if(!target.surface) {
            engine::util::throw_error("render target is unbound");
        }
        ack_surface(*target.surface);
    }
    if(depth_target.get()) {
        ack_surface(*depth_target);
    }

    // figure out what context the new framebuffer is going to use
    GLContext* new_context = nullptr;
    if(rendering_to_window) {
        if(bound_targets.size() != 1) {
            engine::util::throw_error("must bind exactly one window target when rendering to a window");
        }
        if(!bound_targets.contains(0)) {
            engine::util::throw_error("window output location must be 0");
        }
        if(depth_target.get()) {
            engine::util::throw_error("cannot bind a depth target when rendering to a window");
        }
        assert(targets.contains(0));
        assert(targets.at(0).surface.get());
        assert(dynamic_cast<WindowSurface*>(targets.at(0).surface.get()));
        WindowSurface& surface = dynamic_cast<WindowSurface&>(*targets.at(0).surface.get());
        if(!dynamic_cast<GLWindow*>(&surface.get_window())) {
            engine::util::throw_error("GL invocation expects GL window target");
        }
        GLWindow& window = dynamic_cast<GLWindow&>(surface.get_window());
        new_context = &window.get_context();
    }
    else {
        new_context = &gl_device.gl_get_headless_context();
    }
    assert(new_context != nullptr);

    // if we don't need to switch contexts and the dimensions are remaining the same
    //   then we can simply re-use the old framebuffer
    // otherwise we have to create a new framebuffer
    bool context_changed = !gl_framebuffer.get() || (*new_context != gl_framebuffer->get_context());
    bool dimensions_changed = target_width != old_width || target_height != old_height;
    if(context_changed || dimensions_changed) {
        // delete old depth renderbuffer if it exists
        if(gl_depth_buffer.get()) {
            gl_depth_buffer.reset();
        }

        // create new framebuffer
        if(rendering_to_window) {
            gl_framebuffer = gl_device.gl_create_window_framebuffer(
                dynamic_cast<GLWindow&>(
                    dynamic_cast<WindowSurface&>(*targets.at(0).surface.get()).get_window()
                )
            );
        }
        else {
            gl_framebuffer = gl_device.gl_create_framebuffer(*new_context);
        }

        // bind all resources
        // if we're rendering to a window, then the default framebuffer already has everything bound
        if(!rendering_to_window) {
            for(auto& [location, target] : targets) {
                Surface& surface = *target.surface;
                assert(dynamic_cast<TextureSurface*>(&surface));
                gl_framebuffer->gl_bind_color_attachment(location, dynamic_cast<TextureSurface&>(surface));
            }
            if(depth_target.get()) {
                assert(dynamic_cast<TextureSurface*>(depth_target.get()));
                gl_framebuffer->gl_bind_depth_texture(dynamic_cast<TextureSurface&>(*depth_target.get()));
            }
        }
    }
    else {
        if(rendering_to_window) {
            // the window framebuffer should already be fully configured
            // do nothing
        }
        else {
            // bind resources that changed
            for(auto& location : dirty_targets) {
                assert(targets.contains(location));
                Surface& surface = *targets.at(location).surface;
                assert(dynamic_cast<TextureSurface*>(&surface));
                gl_framebuffer->gl_bind_color_attachment(location, dynamic_cast<TextureSurface&>(surface));
            }
            if(dirty_depth_target) {
                assert(dynamic_cast<TextureSurface*>(depth_target.get()));
                gl_framebuffer->gl_bind_depth_texture(dynamic_cast<TextureSurface&>(*depth_target.get()));
            }
        }
    }
    assert(gl_framebuffer.get());

    // create gl_depth_buffer if needed
    bool has_depth = rendering_to_window || depth_target != nullptr || gl_depth_buffer != nullptr;
    bool do_depth_testing = depth_testing.has_value() ? depth_testing.value() : has_depth;
    if(do_depth_testing && !has_depth) {
        assert(!gl_depth_buffer.get());
        gl_depth_buffer = gl_device.gl_create_renderbuffer(
            engine::graphics::TextureFormat::Depth32F,
            target_width,
            target_height
        );
        gl_framebuffer->gl_bind_depth_renderbuffer(*gl_depth_buffer);
    }

    // set draw buffer mapping
    if(!rendering_to_window) {
        std::vector<GLenum> mapping(program.get_output_location_extent(), GL_NONE);
        for(uint32_t i = 0; i < mapping.size(); i++) {
            if(!targets.contains(i)) continue;
            mapping[i] = GL_COLOR_ATTACHMENT0 + i;
        }
        gl_framebuffer->gl_set_draw_buffers(mapping);
        gl_framebuffer->gl_set_read_buffer(GL_NONE);
    }

    if(!gl_framebuffer->gl_is_complete()) {
        engine::util::throw_error("error while creating opengl framebuffer");
    }

    dirty_targets.clear();
    dirty_depth_target = false;
}

void GLRenderingProgramInvocation::build_vertex_array() {
    bool should_build = 
        gl_vertex_array.get() == nullptr ||
        dirty_attributes.size() ||
        dirty_index_buffer
    ;
    if(!should_build) return;

    auto bind_vertex_attribute = [](
        GLVertexArray& gl_vertex_array,
        uint32_t location,
        const VertexAttribute& attribute
    ) {
        assert(dynamic_cast<const GLBuffer*>(attribute.buffer) != nullptr);
        const GLBuffer& gl_buffer = dynamic_cast<const GLBuffer&>(*attribute.buffer);
        VertexFormat format = attribute.format;

        // sanity check that the OpenGL format we're using takes up the same amount of locations
        // as the shader interface vertex attribute
        uint32_t format_locations;
        switch(format) {
            case VertexFormat::Float32x1:
            case VertexFormat::Float32x2:
            case VertexFormat::Float32x3:
            case VertexFormat::Float32x4:
            case VertexFormat::Int32x1:
            case VertexFormat::Int32x2:
            case VertexFormat::Int32x3:
            case VertexFormat::Int32x4:
                format_locations = 1;
                break;
            case VertexFormat::Float32x4x4:
                format_locations = 4;
                break;
            default:
                assert(false);
                format_locations = 0;
        }
        if(format_locations != attribute.nr_locations) {
            engine::util::throw_error(
                "format spans " + std::to_string(format_locations) +
                " locations but input variable uses " + std::to_string(attribute.nr_locations)
            );
        }

        // bind buffer to vertex array
        gl_vertex_array.gl_bind_vertex_buffer(
            location,
            gl_buffer,
            attribute.offset,
            attribute.stride,
            attribute.rate
        );

        // bind attributes to buffer
        switch(format) {
            case VertexFormat::Float32x1:
            case VertexFormat::Float32x2:
            case VertexFormat::Float32x3:
            case VertexFormat::Float32x4:
            case VertexFormat::Int32x1:
            case VertexFormat::Int32x2:
            case VertexFormat::Int32x3:
            case VertexFormat::Int32x4:
                gl_vertex_array.gl_bind_vertex_attribute(
                    location,
                    location,
                    attribute.format,
                    0
                );
                break;
            case VertexFormat::Float32x4x4:
                for(int i = 0; i < 4; i++) {
                    gl_vertex_array.gl_bind_vertex_attribute(
                        location + i,
                        location,
                        VertexFormat::Float32x4,
                        16 * i
                    );
                }
                break;
            default:
                assert(false);
        }
    };
    auto bind_index_buffer = [](
        GLVertexArray& gl_vertex_array,
        const IndexBufferBinding& index_buffer
    ) {
        assert(dynamic_cast<const GLBuffer*>(index_buffer.buffer) != nullptr);
        const GLBuffer& gl_buffer = dynamic_cast<const GLBuffer&>(*index_buffer.buffer);
        gl_vertex_array.gl_bind_index_buffer(
            gl_buffer,
            index_buffer.format
        );
    };

    // should have already created the framebuffer by now
    assert(gl_framebuffer.get());

    // if the vertex array does not exist or the context has changed, we need to remake it
    if(!gl_vertex_array || gl_framebuffer->get_context() != gl_vertex_array->get_context()) {
        // vertex array has to live in the same context as the framebuffer
        gl_vertex_array = gl_device.gl_create_vertex_array(gl_framebuffer->get_context());
        for(const auto& [location, attribute] : attributes) {
            bind_vertex_attribute(*gl_vertex_array, location, attribute);
        }
        if(index_buffer.has_value()) {
            bind_index_buffer(*gl_vertex_array, index_buffer.value());
        }
    }
    else {
        // just need to re-bind stuff that changed to existing vertex array
        for(uint32_t location : dirty_attributes) {
            assert(attributes.contains(location));
            bind_vertex_attribute(*gl_vertex_array, location, attributes.at(location));
        }
        if(dirty_index_buffer) {
            if(index_buffer.has_value()) {
                bind_index_buffer(*gl_vertex_array, index_buffer.value());
            }
            else {
                // TODO
                engine::util::throw_error("need to support unbinding index buffers");
            }
        }
    }

    dirty_index_buffer = false;
    dirty_attributes.clear();
}

void GLRenderingProgramInvocation::clear_impl(ClearFlags flags) {
    // build framebuffer
    build_framebuffer();

    // clear framebuffer
    assert(gl_framebuffer.get());
    GLenum gl_clear_flags =
        ((flags & ClearFlags::Color) != ClearFlags::None ? GL_COLOR_BUFFER_BIT : 0) |
        ((flags & ClearFlags::Depth) != ClearFlags::None ? GL_DEPTH_BUFFER_BIT : 0);
    gl_device.gl_bind_framebuffer(*gl_framebuffer);
    glClearColor(0.0, 0.0, 0.0, 0.0);
    glDisable(GL_SCISSOR_TEST);
    glClear(gl_clear_flags);
}

// TODO move raw OpenGL calls into GLGraphicsDevice where the context is managed
void GLRenderingProgramInvocation::draw_impl(
    uint32_t nr_primitives,
    uint32_t nr_instances,
    uint32_t first_primitive,
    uint32_t first_instance
) {
    // handle dirty flags
    build_framebuffer();
    build_vertex_array();

    // bind framebuffer
    assert(gl_framebuffer.get());
    GLContext& context = gl_framebuffer->get_context();
    gl_device.gl_bind_framebuffer(*gl_framebuffer);

    // bind vertex array
    assert(gl_vertex_array.get() != nullptr);
    gl_device.gl_bind_vertex_array(*gl_vertex_array);

    // bind resources
    for(auto i = bound_resources.begin(); i != bound_resources.end(); i++) {
        auto location = i->first;
        uint32_t set = location.first;
        uint32_t binding = location.second;
        ResourceBinding& resource = i->second;

        // opengl doesn't have the notion of descriptor sets
        if(set != 0) {
            engine::util::throw_error("set must be 0");
        }

        switch(resource.type) {
            case ShaderResourceType::UniformBuffer: {
                assert(resource.uniform_buffer.buffer != nullptr);
                assert(dynamic_cast<GLBuffer*>(resource.uniform_buffer.buffer));
                GLBuffer& gl_buffer = dynamic_cast<GLBuffer&>(*resource.uniform_buffer.buffer);
                gl_device.gl_bind_buffer(context, binding, gl_buffer);
                break;
            }
            case ShaderResourceType::StorageBuffer: {
                assert(resource.storage_buffer.buffer != nullptr);
                assert(dynamic_cast<GLBuffer*>(resource.storage_buffer.buffer));
                GLBuffer& gl_buffer = dynamic_cast<GLBuffer&>(*resource.storage_buffer.buffer);
                gl_device.gl_bind_buffer(context, binding, gl_buffer);
                break;
            }
            case ShaderResourceType::SampledTexture: {
                assert(resource.sampled_texture.texture != nullptr);
                assert(resource.sampled_texture.sampler != nullptr);
                assert(dynamic_cast<const GLTexture*>(resource.sampled_texture.texture));
                assert(dynamic_cast<const GLSampler*>(resource.sampled_texture.sampler));
                const GLTexture& gl_texture = dynamic_cast<const GLTexture&>(*resource.sampled_texture.texture);
                const GLSampler& gl_sampler = dynamic_cast<const GLSampler&>(*resource.sampled_texture.sampler);
                gl_device.gl_bind_texture(context, binding, gl_texture);
                gl_device.gl_bind_sampler(context, binding, gl_sampler);
                break;
            }
            default:
                assert(false);
        }
    }

    // GL_UPPER_LEFT / GL_LOWER_LEFT chooses whether +y or -y is treated as row 0
    // GL_UPPER_LEFT maps +y to row 0, GL_LOWER_LEFT maps -y to row 0
    // when we're rendering to a texture, we can keep the convention that the top row is the first row
    //   this matches image uploads and the high level API top left origin convention
    // when we're rendering to a window, the default framebuffer will always place row 0 at the bottom of
    //   the screen, so we're forced to map -y to row 0
    if(rendering_to_window) {
        glClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE);
    }
    else {
        glClipControl(GL_UPPER_LEFT, GL_NEGATIVE_ONE_TO_ONE);
    }

    // set viewport
    gl_device.gl_set_viewport(
        context,
        0, 0,
        target_width, target_height
    );

    // set clip
    if(clipping) {
        glEnable(GL_SCISSOR_TEST);
        gl_device.gl_set_scissor(
            context,
            clip_min_x, clip_min_y,
            clip_width, clip_height
        );
    }
    else {
        glDisable(GL_SCISSOR_TEST);
    }

    // set face culling
    switch(cull_mode) {
        case CullMode::None:
            glDisable(GL_CULL_FACE);
            break;
        case CullMode::Front:
            glEnable(GL_CULL_FACE);
            glCullFace(GL_FRONT);
            break;
        case CullMode::Back:
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
            break;
        default:
            engine::util::throw_error("unrecognized cull mode");
    }

    // depth testing
    bool has_depth = rendering_to_window || depth_target.get() || gl_depth_buffer.get();
    bool do_depth_testing = depth_testing.has_value() ? depth_testing.value() : has_depth;
    if(do_depth_testing)    glEnable(GL_DEPTH_TEST);
    else                    glDisable(GL_DEPTH_TEST);

    // blend mode
    // TODO make this configurable
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // execute program
    gl_device.gl_bind_rendering_program(context, gl_program);
    if(gl_vertex_array->has_index_buffer()) {
        if(nr_instances == 1 && first_instance == 0) {
            gl_device.gl_draw_elements(
                context,
                nr_primitives,
                first_primitive
            );
        }
        else {
            gl_device.gl_draw_elements_instanced(
                context,
                nr_primitives,
                nr_instances,
                first_primitive,
                first_instance
            );
        }
    }
    else {
        if(nr_instances == 1 && first_instance == 0) {
            gl_device.gl_draw_arrays(
                context,
                nr_primitives,
                first_primitive
            );
        }
        else {
            gl_device.gl_draw_arrays_instanced(
                context,
                nr_primitives,
                nr_instances,
                first_primitive,
                first_instance
            );
        }
    }
}

}