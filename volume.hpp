#pragma once

#include "raycast.hpp"

#include <array>
#include <cstdint>
#include <filesystem>

namespace cfd {

inline constexpr std::uint32_t default_page_bricks = 2;

struct LeafSamples {
    std::array<float, brick_voxels> speed{};
    std::array<std::uint8_t, brick_voxels> valid{};
};

struct Grid {
    Coord size;
    Vec3 spacing{1, 1, 1};
    Vec3 origin{0, 0, 0};
};

struct Header {
    char magic[8]{'C','F','D','B','R','I','C','K'};
    std::uint32_t version = 2;
    Grid grid{};
    std::uint32_t root_side = 0;
    std::uint32_t nodes = 0;
    std::uint32_t bricks = 0;
    float min_speed = 0;
    float max_speed = 0;
};

static_assert(sizeof(Voxel) == 4 && sizeof(Node) == 12 && sizeof(Header) == 68);

struct RenderOptions {
    std::uint32_t width, height, ram_pages, brick_slots;
    int level = -1;
    Vec3 direction{1, -1, 1};
    bool gpu = false;
    bool group_by_page = true;
    unsigned page_bricks = default_page_bricks;
    float step = 0;
    float reference_step = 0;
    float opacity_stop = 0.995f;
    std::filesystem::path transfer;
    std::filesystem::path dense_speed;
    std::filesystem::path dense_mask;
};

void build(const std::filesystem::path& speed, const std::filesystem::path& mask,
           Grid grid, const std::filesystem::path& output);
void build_spool(const std::filesystem::path& spool, Grid grid,
                 const std::filesystem::path& output);
void render(const std::filesystem::path& dataset, const std::filesystem::path& image,
            const RenderOptions& options);

} // namespace cfd
