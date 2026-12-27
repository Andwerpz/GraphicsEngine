#pragma once
#include <cstdint>
#include <algorithm>
#include <atomic>
#include <engine/util/macro.h>

#include <engine/asset/Image.h>
#include <engine/graphics/Surface.h>

namespace engine::graphics {

// specifies the shape of a single array element
enum class TextureDimension {
    D2,
    D3,
};

// specifies the logical texel format
enum class TextureFormat {
    RGBA32F,
    Depth32F,
};

class Texture;

// a handle to some 2D subregion within a texture
class TextureSurface : public Surface {
    friend class Texture;

public:
    std::unique_ptr<Surface> clone() const override {
        return std::unique_ptr<Surface>(new TextureSurface(*this));
    }
    bool is_expired() const override {
        return !*alive;
    }

    Texture& get_texture() const;
    TextureFormat get_format() const;

    uint32_t get_mip_level() const {
        return mip_level;
    }
    uint32_t get_layer() const {
        return layer;
    }
    uint32_t get_slice() const {
        return slice;
    }

    void upload_data(const void* data);
    void readback_data(void* data);
    void upload_image(const engine::asset::Image& image);
    engine::asset::Image readback_image();

private:
    TextureSurface(
        Texture& texture,
        uint32_t mip_level,
        uint32_t layer,
        uint32_t slice
    );

    // underlying texture
    Texture* texture;

    // what mip level are we accessing?
    uint32_t mip_level;

    // what layer are we accessing?
    uint32_t layer;

    // what z-level of a 3D texture are we accessing?
    // if the underlying texture is not 3D, this should always be 0
    uint32_t slice;

    // underlying texture alive flag
    std::shared_ptr<bool> alive;
};

// properties of a single texture
struct TextureDesc {
    // dimension of this textures data
    TextureDimension dim = TextureDimension::D2;

    // specifies how the texture is stored in GPU memory
    TextureFormat format = TextureFormat::RGBA32F;

    // (x, y, z) texture dimensions
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t depth = 1;

    // number of mipmap levels
    uint32_t mip_levels = 1;

    // number of array elements
    // array_size = 0 indicates that this is a single texture
    // array_size > 0 indicates that this is an array of textures
    // a 3D texture cannot be an array of textures
    uint32_t array_size = 0;

    // whether or not this texture should be interpreted as a cubemap
    // if this is true, then this must be 2D
    bool cube = false;

    // throws if this description is invalid
    void check() const;
};

// a Texture represents some shaped memory on the GPU that is optimized for sampling
// the structure of a single layer is determined by its dimension and format
class Texture {
    friend class TextureSurface;

public:
    NON_COPYABLE_NON_MOVABLE(Texture);
    virtual ~Texture();

    uint64_t get_texture_id() const {
        return texture_id;
    }

    TextureDesc get_desc() const {
        return desc;
    }
    TextureDimension get_dimension() const {
        return desc.dim;
    }
    TextureFormat get_format() const {
        return desc.format;
    }

    // get the dimensions of a specified mip level
    uint32_t get_width(uint32_t mip_level = 0) const {
        return std::max(1u, desc.width >> mip_level);
    }
    uint32_t get_height(uint32_t mip_level = 0) const {
        return std::max(1u, desc.height >> mip_level);
    }
    uint32_t get_depth(uint32_t mip_level = 0) const {
        return std::max(1u, desc.depth >> mip_level);
    }

    uint32_t get_mip_levels() const {
        return desc.mip_levels;
    }
    bool is_array() const {
        return desc.array_size > 0;
    }
    bool is_cube() const {
        return desc.cube;
    }
    uint32_t get_layers() const {
        return std::max(desc.array_size, (uint32_t) 1) * (is_cube() ? 6 : 1);
    }

    // returns the size in bytes of a single texel
    uint64_t get_texel_size() const;

    // returns the size in bytes of one subresource at the specified mip level
    uint64_t get_size(uint32_t mip_level) const;

    // generates mipmaps using mip level 0 as the base
    // replaces all other mip layers
    virtual void generate_mipmaps() = 0;

    // create a surface from this texture
    TextureSurface surface(
        uint32_t mip_level = 0,
        uint32_t layer = 0,
        uint32_t slice = 0
    );

    // helpers to manipulate data via default subresource
    void upload_data(const void* data) {
        surface().upload_data(data);
    }
    void readback_data(void* data) {
        surface().readback_data(data);
    }
    void upload_image(const engine::asset::Image& image) {
        surface().upload_image(image);
    }
    engine::asset::Image readback_image() {
        return surface().readback_image();
    }

protected:
    Texture(TextureDesc desc);

    // replaces the 2D image addressed by the subresource
    // data needs to be formatted according to this texture's TextureFormat
    //   RGBA32F expects each texel to be 4 floats
    //   Depth32F expects each texel to be 1 float
    // data needs to contain get_size(mip_level) bytes
    virtual void upload_data(
        const TextureSurface& surface,
        const void* data
    ) = 0;

    // retrieves data from the texture on the GPU
    // data needs to point to some underlying memory of size get_size(mip_level) bytes
    // overwrites memory pointed to by data
    virtual void readback_data(
        const TextureSurface& surface,
        void* data
    ) = 0;

    // uploads an image into the 2D image addressed by the subresource
    // the image dimensions must match the subresource dimensions
    void upload_image(
        const TextureSurface& surface,
        const engine::asset::Image& image
    );

    // saves texture data into a new image
    // there is different behaviour depending on what texel format this texture has:
    // - RGBA32F : texels are quantized to RGBA8, values outside [0, 1] are clamped
    // - Depth32F : cannot be saved
    engine::asset::Image readback_image(
        const TextureSurface& surface
    );

    inline static std::atomic<uint64_t> next_texture_id{1};

    // unique ID assigned to every texture, texture_id = 0 is invalid
    uint64_t texture_id;

    // properties of this texture
    TextureDesc desc;

    // set to true on construction and false on destruction
    // given to surfaces so that they can determine whether their backing texture is expired
    std::shared_ptr<bool> alive;
};

}