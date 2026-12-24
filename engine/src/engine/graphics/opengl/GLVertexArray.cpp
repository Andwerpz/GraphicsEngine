#include <engine/graphics/opengl/GLVertexArray.h>
#include <engine/graphics/opengl/GLGraphicsDevice.h>
#include <glad/glad.h>
#include <iostream>

namespace engine::graphics::opengl {

GLVertexArray::~GLVertexArray() {
    if(handle != 0) {
        device.gl_delete_vertex_array(*this);
    }
}

void GLVertexArray::gl_bind_vertex_buffer(
    GLuint slot,
    const GLBuffer& buffer,
    GLintptr offset,
    GLsizei stride,
    VertexInputRate rate
) { 
    GLuint divisor;
    switch(rate) {
        case VertexInputRate::Vertex:
            divisor = 0;
            break;
        case VertexInputRate::Instance:
            divisor = 1;
            break;
        default:
            assert(false);
    }

    device.gl_set_context(context);

    // bind buffer to vertex array
    glVertexArrayVertexBuffer(
        handle,
        slot,
        buffer.get_handle(),
        offset,
        stride
    );

    // configure vertex input rate
    glVertexArrayBindingDivisor(
        handle,
        slot,
        divisor
    );
}

void GLVertexArray::gl_bind_vertex_attribute(
    GLuint attrib_slot,
    GLuint buffer_slot,
    VertexFormat format,
    GLuint relative_offset
) {
    GLuint nr_components;
    GLenum input_type;
    bool integer_attrib = false;
    switch(format) {
        case VertexFormat::Float32x1:
            nr_components = 1;
            input_type = GL_FLOAT;
            break;
        case VertexFormat::Float32x2:
            nr_components = 2;
            input_type = GL_FLOAT;
            break;
        case VertexFormat::Float32x3:
            nr_components = 3;
            input_type = GL_FLOAT;
            break;
        case VertexFormat::Float32x4:
            nr_components = 4;
            input_type = GL_FLOAT;
            break;
        case VertexFormat::Int32x1:
            nr_components = 1;
            input_type = GL_INT;
            integer_attrib = true;
            break;
        case VertexFormat::Int32x2:
            nr_components = 2;
            input_type = GL_INT;
            integer_attrib = true;
            break;
        case VertexFormat::Int32x3:
            nr_components = 3;
            input_type = GL_INT;
            integer_attrib = true;
            break;
        case VertexFormat::Int32x4:
            nr_components = 4;
            input_type = GL_INT;
            integer_attrib = true;
            break;
        default:
            assert(false);
    }

    device.gl_set_context(context);

    // create new vertex attribute format
    if(integer_attrib) {
        glVertexArrayAttribIFormat(
            handle,
            attrib_slot,
            nr_components,
            input_type,
            relative_offset
        );
    }
    else {
        glVertexArrayAttribFormat(
            handle,
            attrib_slot,        // attribute location
            nr_components,      // number of components
            input_type,         // input type
            GL_FALSE,           // normalized
            relative_offset     // byte offset into buffer of the first element
        );
    }

    // link buffer to attribute format
    glVertexArrayAttribBinding(
        handle,
        attrib_slot,        // attrib index
        buffer_slot         // buffer index
    );

    // enable attribute
    glEnableVertexArrayAttrib(
        handle,
        attrib_slot
    );
}

void GLVertexArray::gl_bind_index_buffer(
    const GLBuffer& buffer,
    IndexFormat format
) {
    device.gl_set_context(context);
    glVertexArrayElementBuffer(
        handle, 
        buffer.get_handle()
    );
    index_format = format;
}

}