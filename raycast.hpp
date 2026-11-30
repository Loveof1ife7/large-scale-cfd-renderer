#pragma once

#if defined(__CUDACC__)
#define CFD_HD __host__ __device__
#else
#include <cmath>
#define CFD_HD
#endif

namespace cfd {

inline constexpr unsigned none = 0xffffffffu;
inline constexpr unsigned brick_side = 32;
inline constexpr unsigned brick_voxels = brick_side * brick_side * brick_side;
inline constexpr unsigned transfer_texels = 256;

struct Vec3 { float x, y, z; };
struct Coord { unsigned x, y, z; };
struct Voxel { unsigned short speed, coverage; };
struct Node {
    unsigned children = none, brick = none;
    unsigned short min_speed = 0, max_speed = 65535;
};

struct Ray {
    Vec3 origin{};
    float t = 0;
    float end = 0;
    float r = 0, g = 0, b = 0, a = 0;
    unsigned waiting = none;
    unsigned step_index = 0;
};

struct Color { float r, g, b, a; };

struct TransferFunction {
    unsigned rgba8[transfer_texels]{};
    bool enabled = false;
    float speed_min = 0, speed_range = 0;
    float domain_min = 0, inverse_domain_span = 0;
};

struct TraceParameters {
    Vec3 direction;
    float step;
    unsigned root_side;
    unsigned level;
    float reference_step;
    float opacity_stop = 0.995f;
    TransferFunction transfer;
};

struct NodeLocation {
    unsigned index;
    Vec3 low;
    float side;
};

struct RaySample {
    Vec3 position;
    float distance;
};

CFD_HD inline bool contains(NodeLocation node, Vec3 p) {
    return p.x >= node.low.x && p.x < node.low.x + node.side &&
           p.y >= node.low.y && p.y < node.low.y + node.side &&
           p.z >= node.low.z && p.z < node.low.z + node.side;
}

CFD_HD inline NodeLocation find_node(const Node* nodes, Vec3 p, unsigned root_side, unsigned level) {
    NodeLocation node{0, {0, 0, 0}, float(root_side)};
    for (unsigned depth = 0; depth < level && nodes[node.index].children != none; ++depth) {
        node.side *= 0.5f;
        const unsigned x = p.x >= node.low.x + node.side;
        const unsigned y = p.y >= node.low.y + node.side;
        const unsigned z = p.z >= node.low.z + node.side;
        node.index = nodes[node.index].children + x + 2*y + 4*z;
        node.low = {node.low.x + x * node.side, node.low.y + y * node.side, node.low.z + z * node.side};
    }
    return node;
}

CFD_HD inline unsigned sample_index(float p, float lower, float scale) {
    const float i = (p - lower) * scale;
    if (i <= 0) return 0;
    if (i >= brick_side) return brick_side - 1;
    return static_cast<unsigned>(i);
}

CFD_HD inline bool incomplete(const Ray& ray, TraceParameters const& params) {
    return ray.t < ray.end && ray.a < params.opacity_stop;
}

CFD_HD inline RaySample next_sample(const Ray& ray, const TraceParameters& params) {
    const float remaining = ray.end - ray.t;
    const float ds = params.step < remaining ? params.step : remaining;
    const float midpoint = ray.t + 0.5f * ds;
    return {{ray.origin.x + midpoint * params.direction.x,
             ray.origin.y + midpoint * params.direction.y,
             ray.origin.z + midpoint * params.direction.z}, ds};
}

CFD_HD inline void advance(Ray& ray, float step, unsigned count = 1) {
    // Calculate t from its sample index so skipping an empty node preserves the lattice.
    ray.step_index += count;
    ray.t = static_cast<float>(ray.step_index) * step;
}

CFD_HD inline float plane_exit(float origin, float direction, float low, float side, float end) {
    if (!direction) return end;
    const float crossing = (low + (direction > 0 ? side : 0) - origin) / direction;
    return crossing < end ? crossing : end;
}

CFD_HD inline unsigned empty_steps(const Ray& ray, NodeLocation node, const TraceParameters& params) {
    float exit = plane_exit(ray.origin.x, params.direction.x, node.low.x, node.side, ray.end);
    exit = plane_exit(ray.origin.y, params.direction.y, node.low.y, node.side, exit);
    exit = plane_exit(ray.origin.z, params.direction.z, node.low.z, node.side, exit);
    const float steps = (exit - ray.t) / params.step;
    // Resume at least one sample before the boundary to tolerate rounding.
    return steps > 2 ? static_cast<unsigned>(steps) - 1 : 1;
}

CFD_HD inline float interpolate_channel(unsigned a, unsigned b, unsigned shift, float fraction) {
    const auto low = float((a >> shift) & 255u), high = float((b >> shift) & 255u);
    return (low + fraction * (high - low)) * (1.f / 255.f);
}

CFD_HD inline Color transfer_value(const TransferFunction& function, float normalized_speed) {
    const float speed = function.speed_min + normalized_speed * function.speed_range;
    const float coord = (speed - function.domain_min) * function.inverse_domain_span * transfer_texels - 0.5f;
    const float x = fminf(fmaxf(coord, 0.f), float(transfer_texels - 1));
    const auto lo = static_cast<unsigned>(x);
    const auto hi = lo < transfer_texels - 1 ? lo + 1 : lo;
    const auto a = function.rgba8[lo], b = function.rgba8[hi];
    const float t = x - lo;
    return {interpolate_channel(a, b, 0, t), interpolate_channel(a, b, 8, t),
            interpolate_channel(a, b, 16, t), interpolate_channel(a, b, 24, t)};
}

CFD_HD inline void composite(Ray& ray, float u, float coverage, float distance,
                             const TraceParameters& params) {
    const float factor = coverage * (distance / params.reference_step);
    Color color{0.10f + 0.90f * u, 0.35f + 0.38f * u, 0.92f - 0.72f * u, 0};
    float opacity;
    if (params.transfer.enabled) {
        color = transfer_value(params.transfer, u);
        opacity = 1.0f - powf(1.0f - color.a, factor);
    } else {
        opacity = 1.0f - expf(-(0.012f + 0.12f * u) * factor);
    }
    const float weight = (1.0f - ray.a) * opacity;
    ray.r += weight * color.r;
    ray.g += weight * color.g;
    ray.b += weight * color.b;
    ray.a += weight;
}

CFD_HD inline void trace_ray(Ray& ray, const Node* nodes, const Voxel* slots,
                             const unsigned* resident, const TraceParameters& params) {
    ray.waiting = none;
    NodeLocation node{0, {0, 0, 0}, 0};
    const Voxel* brick = nullptr;
    float brick_scale = 0;
    while (incomplete(ray, params)) {
        const auto ray_sample = next_sample(ray, params);
        const auto sample = ray_sample.position;
        if (!contains(node, sample)) {
            node = find_node(nodes, sample, params.root_side, params.level);
            const unsigned id = nodes[node.index].brick;
            brick = nullptr;
            if (id != none) {
                const unsigned slot = resident[id];
                if (slot == none) {
                    ray.waiting = id;
                    return; // resume at this sample once the brick arrives
                }
                brick = slots + (static_cast<unsigned long long>(slot) * brick_voxels);
                brick_scale = brick_side / node.side;
            }
        }
        if (!brick) {
            advance(ray, params.step, empty_steps(ray, node, params));
            continue;
        }
        const auto x = sample_index(sample.x, node.low.x, brick_scale);
        const auto y = sample_index(sample.y, node.low.y, brick_scale);
        const auto z = sample_index(sample.z, node.low.z, brick_scale);
        const Voxel voxel = brick[(z * brick_side + y) * brick_side + x];
        if (voxel.coverage) {
            constexpr float normalize = 1.0f / 65535.0f;
            composite(ray, voxel.speed * normalize, voxel.coverage * normalize,
                      ray_sample.distance, params);
        }
        advance(ray, params.step);
    }
    ray.t = ray.end;
}

} // namespace cfd

#undef CFD_HD
