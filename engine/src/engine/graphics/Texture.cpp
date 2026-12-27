#include <engine/graphics/Texture.h>
#include <engine/util/error.h>
#include <engine/asset/Image.h>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <vector>

namespace engine::graphics {

void TextureDesc::check() const {
    if(width == 0 || height == 0 || depth == 0) {
        engine::util::throw_error("dimensions must be non-zero");
    }
    if(mip_levels == 0) {
        engine::util::throw_error("mip_levels must be non-zero");
    }
    if(cube) {
        if(dim != TextureDimension::D2) {
            engine::util::throw_error("cubemap texture must be 2D");
        }
        if(depth != 1) {
            engine::util::throw_error("cubemap texture needs to have unit depth");
        }
    }
    else if(dim == TextureDimension::D2 && depth != 1) {
        engine::util::throw_error("2D texture needs to have unit depth");
    }
    if(dim == TextureDimension::D3 && array_size != 0) {
        engine::util::throw_error("3D texture arrays not supported");
    }
}

Texture::Texture(TextureDesc desc) : desc(desc) {
    this->desc.check();
    texture_id = next_texture_id.fetch_add(1, std::memory_order_relaxed);
    alive = std::make_shared<bool>(true);
}

Texture::~Texture() {
    (*alive) = false;
}

TextureSurface::TextureSurface(
    Texture& texture,
    uint32_t mip_level,
    uint32_t layer,
    uint32_t slice
) : Surface(texture.get_width(mip_level), texture.get_height(mip_level)),
    texture(&texture),
    mip_level(mip_level),
    layer(layer),
    slice(slice)
{
    alive = texture.alive;
}

Texture& TextureSurface::get_texture() const {
    return *texture;
}

TextureFormat TextureSurface::get_format() const {
    return get_texture().get_format();
}

void TextureSurface::upload_data(const void* data) {
    texture->upload_data(*this, data);
}

void TextureSurface::readback_data(void* data) {
    texture->readback_data(*this, data);
}

void TextureSurface::upload_image(const engine::asset::Image& image) {
    texture->upload_image(*this, image);
}

engine::asset::Image TextureSurface::readback_image() {
    return texture->readback_image(*this);
}

TextureSurface Texture::surface(
    uint32_t mip_level,
    uint32_t layer,
    uint32_t slice
) {
    if(mip_level >= get_mip_levels()) {
        engine::util::throw_error("mip_level out of range");
    }
    if(layer >= get_layers()) {
        engine::util::throw_error("layer out of range");
    }
    if(get_dimension() == TextureDimension::D3) {
        if(slice >= get_depth(mip_level)) {
            engine::util::throw_error("slice out of range");
        }
    }
    else if(slice != 0) {
        engine::util::throw_error("slice must be 0 for a non-3D texture");
    }
    return TextureSurface(*this, mip_level, layer, slice);
}

uint64_t Texture::get_texel_size() const {
    switch(get_format()) {
    case TextureFormat::RGBA32F:
        return 4 * 4;
    case TextureFormat::Depth32F:
        return 4;
    default:
        engine::util::throw_error("unrecognized texture format");
    }
}

uint64_t Texture::get_size(uint32_t mip_level) const {
    if(mip_level >= get_mip_levels()) {
        engine::util::throw_error("mip_level out of range");
    }
    return (uint64_t) get_width(mip_level) * (uint64_t) get_height(mip_level) * get_texel_size();
}

void Texture::upload_image(
    const TextureSurface& sub,
    const engine::asset::Image& image
) {
    uint32_t mip_level = sub.get_mip_level();
    if(get_width(mip_level) != image.get_width() || get_height(mip_level) != image.get_height()) {
        engine::util::throw_error("image and texture dimensions mismatch");
    }
    if(image.get_format() != engine::asset::ImageFormat::RGBA8) {
        engine::util::throw_error("only support uploading from RGBA8 images");
    }

    // convert image data into proper format
    assert(image.get_format() == engine::asset::ImageFormat::RGBA8);
    switch(get_format()) {
        case TextureFormat::RGBA32F: {
            uint64_t pixel_count = (uint64_t) image.get_width() * (uint64_t) image.get_height();
            uint64_t buf_size = sizeof(float) * 4 * pixel_count;
            assert(buf_size == get_size(mip_level));
            std::vector<float> texels(pixel_count * 4);

            const uint8_t* src = reinterpret_cast<const uint8_t*>(image.get_data());
            float* dst = texels.data();
            bool premultiply = image.get_alpha_mode() != engine::asset::ImageAlphaMode::Premultiplied;
            for(uint64_t i = 0; i < pixel_count; i++) {
                float a = src[i * 4 + 3] / 255.0f;
                for(int c = 0; c < 3; c++) {
                    float v = src[i * 4 + c] / 255.0f;
                    dst[i * 4 + c] = premultiply ? v * a : v;
                }
                dst[i * 4 + 3] = a;
            }
            upload_data(sub, dst);
            break;
        }
        default:
            engine::util::throw_error("texture has format incompatible with image upload");
    }
}

engine::asset::Image Texture::readback_image(const TextureSurface& sub) {
    switch(get_format()) {
        case TextureFormat::RGBA32F: {
            uint32_t mip_level = sub.get_mip_level();
            uint32_t img_width = get_width(mip_level);
            uint32_t img_height = get_height(mip_level);
            std::vector<std::byte> raw((size_t) get_size(mip_level));
            readback_data(sub, raw.data());

            uint64_t pixel_count = (uint64_t) img_width * (uint64_t) img_height;
            const float* src = reinterpret_cast<const float*>(raw.data());

            auto quantize = [](float c) -> std::byte {
                c = std::max(0.0f, std::min(1.0f, c));
                return std::byte(static_cast<uint8_t>(c * 255.0f + 0.5f));
            };
            std::vector<std::byte> pixels(pixel_count * 4);
            for(uint64_t i = 0; i < pixel_count; i++) {
                pixels[i * 4 + 0] = quantize(src[i * 4 + 0]);
                pixels[i * 4 + 1] = quantize(src[i * 4 + 1]);
                pixels[i * 4 + 2] = quantize(src[i * 4 + 2]);
                pixels[i * 4 + 3] = quantize(src[i * 4 + 3]);
            }

            return engine::asset::Image(
                img_width,
                img_height,
                engine::asset::ImageFormat::RGBA8,
                engine::asset::ImageAlphaMode::Premultiplied,
                std::move(pixels)
            );
        }
        case TextureFormat::Depth32F: {
            engine::util::throw_error("Depth32F cannot be read back to an image");
        }
        default:
            engine::util::throw_error("texture has format incompatible with image readback");
    }
}

}
