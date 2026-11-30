#pragma once
#include <memory>
#include <engine/util/error.h>
#include <engine/graphics/GraphicsDevice.h>
#include <engine/graphics/Texture.h>
#include <engine/graphics/RenderTarget.h>
#include <engine/ui/UINode.h>

namespace engine::ui {

// a Viewport is just responsible for blitting the given texture to the screen
class Viewport : public UINode {
    using Texture = engine::graphics::Texture;
    using TextureDimension = engine::graphics::TextureDimension;

public:
    Viewport(
        UIContext& context,
        const Texture& texture
    ) : UINode(context),
        texture(texture)
    {
        if(texture.get_dimension() != engine::graphics::TextureDimension::D2) {
            engine::util::throw_error("Viewport currently only supports 2D textures");
        }
        set_fixed_dim(glm::vec2(texture.get_width(), texture.get_height()));
    }

    const Texture& get_texture() const {
        return texture;
    }

private:
    void render_content(UIRenderer& renderer) override {
        renderer.draw_rect({{0, 0}, get_dim()}, texture);
    }

    const Texture& texture;
};

}