#pragma once
#include <cstdint>
#include <engine/graphics/GraphicsDevice.h>
#include <engine/graphics/ProgramInvocation.h>
#include <engine/graphics/Program.h>
#include <engine/graphics/Texture.h>
#include <engine/graphics/Buffer.h>
#include <engine/util/macro.h>
using namespace engine;

// a Pipeline provides a convenient framework for a subclass to manage graphics resources
// all resources are identified by a name, each type of resource has its own namespace
class Pipeline {
public:
    Pipeline(
        graphics::GraphicsDevice& device
    ) : device(device)
    {
        // do nothing
    }

    ~Pipeline() {
        // destroy all owned resources
        for(auto& [name, texture] : textures) {
            remove_texture(name);
        }
    }

    // API to add externally owned resources
    // externally owned resources must outlive this pass
    graphics::Texture& add_texture(std::string name, graphics::Texture& texture) {
        if(textures.contains(name)) {
            remove_texture(name);
        }
        textures.emplace(
            name,
            StoredTexture {
                .owned = false,
                .desc = texture.get_desc(),
                .texture = &texture
            }
        );
    }
    graphics::Buffer& add_buffer(std::string name, graphics::Buffer& buffer) {
        if(buffers.contains(name)) {
            remove_buffer(name);
        }
        buffers.emplace(
            name,
            StoredBuffer {
                .owned = false,
                .desc = buffer.get_desc(),
                .buffer = &buffer
            }
        );
    }

    graphics::Texture& get_texture(std::string name) {
        if(!textures.contains(name)) {
            engine::util::throw_error("pipeline does not contain texture with name : " + name);
        }
        return *textures.at(name).texture;
    }
    graphics::Buffer& get_buffer(std::string name) {
        if(!buffers.contains(name)) {
            engine::util::throw_error("pipeline does not contain buffer with name : " + name);
        }
        return *buffers.at(name).buffer;
    }

protected:
    graphics::Texture& add_texture(std::string name, graphics::TextureDesc desc) {
        if(textures.contains(name)) {
            remove_texture(name);
        }

        desc.width = width;
        desc.height = height;
        
        auto texture = device.create_texture(desc);
        textures.emplace(
            name,
            StoredTexture {
                .owned = true,
                .desc = desc,
                .texture = texture.release()
            }
        );
    }
    graphics::Buffer& add_buffer(std::string name, graphics::BufferDesc desc) {
        if(buffers.contains(name)) {
            remove_buffer(name);
        }
        auto buffer = device.create_buffer(desc);
        buffers.emplace(
            name,
            StoredBuffer {
                .owned = true,
                .desc = desc,
                .buffer = buffer.release()
            }
        );
    }
    graphics::RenderingProgramInvocation& add_rendering_invocation(std::string name, fs::path path) {
        // TODO
        assert(false);
    }

    graphics::RenderingProgramInvocation& get_rendering_invocation(std::string name) {
        if(!rendering_invocations.contains(name)) {
            engine::util::throw_error("pipeline does not contain rendering invocation with name : " + name);
        }
        return *rendering_invocations.at(name).invocation;
    }

private:
    struct StoredTexture {
        // whether or not this pass owns the texture
        bool owned;

        // description used to create the texture
        graphics::TextureDesc desc;

        // should hold a texture
        graphics::Texture* texture;
    };

    struct StoredBuffer {
        // whether or not this pass owns the buffer
        bool owned;

        // description used to create the buffer
        graphics::BufferDesc desc;

        // should hold a buffer
        graphics::Buffer* buffer;
    };

    struct StoredRenderingInvocation {
        // underlying graphics program
        std::unique_ptr<graphics::RenderingProgram> program;

        // invocation spawned from program
        std::unique_ptr<graphics::RenderingProgramInvocation> invocation;
    };

    // given some render target dimensions, resizes all the resources
    void resize(uint32_t _width, uint32_t _height) {
        if(_width == width && _height == height) return;
        width = _width;
        height = _height;

        // resize textures
        for(auto& [name, _texture] : textures) {
            if(!_texture.owned) continue;
            auto& texture = *_texture.texture;
            uint32_t tex_width = width;
            uint32_t tex_height = height;
            if(tex_width == texture.get_width() && tex_height == texture.get_height()) {
                continue;
            }

            // TODO
            assert(false);
        }
    }

    void remove_texture(std::string name) {
        if(!textures.contains(name)) {
            engine::util::throw_error("pipeline does not contain texture with name : " + name);
        }
        StoredTexture& texture = textures.at(name);
        if(texture.owned) {
            delete texture.texture;
        }
        textures.erase(name);
    }
    void remove_buffer(std::string name) {
        if(!buffers.contains(name)) {
            engine::util::throw_error("pipeline does not contain buffer with name : " + name);
        }
        StoredBuffer& buffer = buffers.at(name);
        if(buffer.owned) {
            delete buffer.buffer;
        }
        buffers.erase(name);
    }
    void remove_invocation(std::string name) {
        // TODO
        assert(false);
    }

    // underlying graphics device
    graphics::GraphicsDevice& device;

    // base dimension of resizing resources
    uint32_t width = 1;
    uint32_t height = 1;

    // all resources tracked by this pipeline
    std::map<std::string, StoredTexture> textures;
    std::map<std::string, StoredBuffer> buffers;
    std::map<std::string, StoredRenderingInvocation> rendering_invocations;
};