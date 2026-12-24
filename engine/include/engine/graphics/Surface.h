#pragma once
#include <cstdint>
#include <memory>

namespace engine::graphics {

// a Surface represents a 2D grid of pixels that can be rendered to
class Surface {
public:
    virtual ~Surface() = default;

    virtual uint32_t get_width() const {
        return width;
    }
    virtual uint32_t get_height() const {
        return height;
    }

    // create a copy of this surface
    virtual std::unique_ptr<Surface> clone() const = 0;

    // whether or not this surface is still valid to render to
    // once a surface is expired, it should not be able to un-expire
    //   (expiration should be one-way)
    virtual bool is_expired() const = 0;

protected:
    Surface(
        uint32_t width,
        uint32_t height
    ) : width(width), height(height) {}

    Surface(const Surface&) = default;
    Surface& operator=(const Surface&) = default;

    // dimensions of this surface
    // these should not change for the life of this surface
    uint32_t width;
    uint32_t height;

    // TODO add pixel format
};

}
