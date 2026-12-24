#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <random>
#include <span>
#include <vector>

struct Sphere {
    glm::vec3 center;
    float radius;
};

// Welzl's minimal enclosing sphere
inline Sphere minimal_enclosing_sphere(std::span<const glm::vec3> input) {
    if(input.empty()) {
        return Sphere{glm::vec3(0.0f), 0.0f};
    }

    std::vector<glm::vec3> points(input.begin(), input.end());
    std::shuffle(points.begin(), points.end(), std::mt19937{0xA5A5u});
    glm::vec3 boundary[4];

    auto contains = [](glm::vec3 center, float radius, const glm::vec3* pts, int count) {
        float limit = radius + 1e-5f * std::max(radius, 1.0f);
        float limit2 = limit * limit;
        for(int i = 0; i < count; i++) {
            glm::vec3 d = pts[i] - center;
            if(glm::dot(d, d) > limit2) return false;
        }
        return true;
    };

    auto sphere_of_boundary = [&](int count) -> Sphere {
        Sphere best{glm::vec3(0.0f), -1.0f};
        auto accept = [&](glm::vec3 center, float radius) {
            if(!(radius >= 0.0f)) return;
            if(!contains(center, radius, boundary, count)) return;
            if(best.radius < 0.0f || radius < best.radius) {
                best = {center, radius};
            }
        };
        if(count <= 0) return Sphere{glm::vec3(0.0f), 0.0f};
        for(int i = 0; i < count; i++) {
            accept(boundary[i], 0.0f);
        }
        for(int i = 0; i < count; i++) {
            for(int j = i + 1; j < count; j++) {
                glm::vec3 center = (boundary[i] + boundary[j]) * 0.5f;
                accept(center, glm::length(boundary[i] - center));
            }
        }
        for(int i = 0; i < count; i++) {
            for(int j = i + 1; j < count; j++) {
                for(int k = j + 1; k < count; k++) {
                    glm::vec3 a = boundary[i];
                    glm::vec3 ab = boundary[j] - a;
                    glm::vec3 ac = boundary[k] - a;
                    glm::vec3 n = glm::cross(ab, ac);
                    float n2 = glm::dot(n, n);
                    float ab2 = glm::dot(ab, ab);
                    float ac2 = glm::dot(ac, ac);
                    if(n2 <= 1e-12f * ab2 * ac2) continue;
                    glm::vec3 center = a + (
                        glm::cross(n, ab) * ac2 + glm::cross(ac, n) * ab2
                    ) / (2.0f * n2);
                    accept(center, glm::length(center - a));
                }
            }
        }
        if(count == 4) {
            glm::vec3 a = boundary[0];
            glm::vec3 ab = boundary[1] - a;
            glm::vec3 ac = boundary[2] - a;
            glm::vec3 ad = boundary[3] - a;
            glm::mat3 m(ab, ac, ad);
            float det = glm::determinant(m);
            float scale = glm::length(ab) * glm::length(ac) * glm::length(ad);
            if(scale > 0.0f && std::abs(det) > 1e-6f * scale) {
                glm::vec3 rhs(
                    glm::dot(boundary[1], boundary[1]) - glm::dot(a, a),
                    glm::dot(boundary[2], boundary[2]) - glm::dot(a, a),
                    glm::dot(boundary[3], boundary[3]) - glm::dot(a, a)
                );
                rhs *= 0.5f;
                glm::vec3 center = glm::inverse(glm::transpose(m)) * rhs;
                accept(center, glm::length(center - a));
            }
        }
        if(best.radius < 0.0f) {
            best = {boundary[0], 0.0f};
        }
        return best;
    };

    std::function<Sphere(int, int)> welzl = [&](int n, int nb) -> Sphere {
        if(n == 0 || nb == 4) return sphere_of_boundary(nb);
        Sphere sphere = welzl(n - 1, nb);
        glm::vec3 p = points[n - 1];
        float slack = 1e-5f * std::max(sphere.radius, 1.0f);
        float limit = sphere.radius + slack;
        glm::vec3 d = p - sphere.center;
        if(glm::dot(d, d) <= limit * limit) return sphere;
        boundary[nb] = p;
        return welzl(n - 1, nb + 1);
    };

    Sphere result = welzl((int) points.size(), 0);
    for(const glm::vec3& p : points) {
        float dist = glm::length(p - result.center);
        if(dist > result.radius) result.radius = dist;
    }
    return result;
}
