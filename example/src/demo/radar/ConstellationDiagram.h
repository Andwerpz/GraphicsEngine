#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstddef>
#include <deque>
#include <mutex>
#include <vector>

#include <glm/glm.hpp>

#include <engine/ui/UINode.h>

typedef std::complex<double> IQSample;  // {in-phase, quadrature}

class ConstellationDiagram : public engine::ui::UINode {
public:
    ConstellationDiagram(engine::ui::UIContext& context) : engine::ui::UINode(context) {
        set_should_clip_content(true);
        points.reserve(LIVE_CAP);
    }

    void add_point(const IQSample& sample, size_t prn) {
        float i = static_cast<float>(sample.real());
        float q = static_cast<float>(sample.imag());
        if(!std::isfinite(i) || !std::isfinite(q)) return;

        Point point {
            i, q, prn,
            std::chrono::steady_clock::now()
        };

        std::lock_guard lock(mutex);
        if(pending.size() >= PENDING_CAP) pending.pop_front();
        pending.push_back(point);
    }

private:
    // plot will cover area [-RANGE, RANGE] in both real and imaginary axes
    static constexpr float RANGE = 5.0f;
    static constexpr float LIFETIME_SEC = 0.5f;
    static constexpr float POINT_SIZE = 3.0f;
    static constexpr size_t PENDING_CAP = 65536;
    static constexpr size_t LIVE_CAP = 65536;

    struct Point {
        float i;
        float q;
        size_t prn;
        std::chrono::steady_clock::time_point born;
    };

    bool hit_testable() const override { return false; }

    void update_impl(float) override {
        std::deque<Point> incoming;
        {
            std::lock_guard lock(mutex);
            incoming.swap(pending);
        }

        points.insert(points.end(), incoming.begin(), incoming.end());

        auto now = std::chrono::steady_clock::now();
        std::erase_if(points, [&](const Point& point) {
            float age = std::chrono::duration<float>(now - point.born).count();
            return age >= LIFETIME_SEC;
        });

        if(points.size() > LIVE_CAP) {
            points.erase(points.begin(), points.begin() + (points.size() - LIVE_CAP));
        }
    }

    void render_content(engine::ui::UIRenderer& renderer) override {
        glm::vec2 dim = get_dim();
        float side = std::min(dim.x, dim.y);
        if(side < 1.0f) return;

        glm::vec2 origin = (dim - glm::vec2(side)) * 0.5f;
        glm::vec2 center = origin + glm::vec2(side * 0.5f);

        renderer.push_clip({origin, glm::vec2(side)});
        renderer.draw_rect({origin, glm::vec2(side)}, {0.05f, 0.05f, 0.05f, 1.0f});
        renderer.draw_rect_outline({origin, glm::vec2(side)}, {0.3f, 0.3f, 0.3f, 1.0f}, 0.0f);

        glm::vec4 axis = {0.3f, 0.3f, 0.3f, 1.0f};
        renderer.draw_line({origin.x, center.y}, {origin.x + side, center.y}, 1.0f, axis);
        renderer.draw_line({center.x, origin.y}, {center.x, origin.y + side}, 1.0f, axis);

        float scale = (side * 0.5f) / RANGE;
        auto now = std::chrono::steady_clock::now();
        
        for(const Point& point : points) {
            float age = std::chrono::duration<float>(now - point.born).count();
            float alpha = 1.0f - std::clamp(age / LIFETIME_SEC, 0.0f, 1.0f);
            glm::vec4 color = color_for(point.prn);
            color.a = alpha;

            float x = center.x + point.i * scale;
            float y = center.y - point.q * scale;
            renderer.draw_rect(
                {{x - POINT_SIZE * 0.5f, y - POINT_SIZE * 0.5f}, {POINT_SIZE, POINT_SIZE}},
                color
            );
        }
        renderer.pop_clip();
    }

    // golden-angle hue so consecutive PRNs stay apart
    static glm::vec4 color_for(size_t prn) {
        constexpr float GOLDEN = 0.61803398875f;
        float h = std::fmod(static_cast<float>(prn) * GOLDEN, 1.0f);
        float s = 0.80f;
        float v = 0.95f;
        float c = v * s;
        float hp = h * 6.0f;
        float x = c * (1.0f - std::fabs(std::fmod(hp, 2.0f) - 1.0f));
        float m = v - c;

        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        if(hp < 1.0f)      { r = c; g = x; b = 0.0f; }
        else if(hp < 2.0f) { r = x; g = c; b = 0.0f; }
        else if(hp < 3.0f) { r = 0.0f; g = c; b = x; }
        else if(hp < 4.0f) { r = 0.0f; g = x; b = c; }
        else if(hp < 5.0f) { r = x; g = 0.0f; b = c; }
        else               { r = c; g = 0.0f; b = x; }

        return {r + m, g + m, b + m, 1.0f};
    }

    // pending is the only data workers touch, and only while holding mutex.
    // points is drained, expired, and drawn on the main thread.
    std::mutex mutex;
    std::deque<Point> pending;
    std::vector<Point> points;
};
