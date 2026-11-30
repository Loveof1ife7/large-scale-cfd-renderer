#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace cfd::exercise {

inline constexpr unsigned brick_side = 32;
inline constexpr unsigned brick_voxels = brick_side * brick_side * brick_side;
inline constexpr unsigned octant_count = 8;

using BrickId = std::size_t;
using NodeId = std::size_t;

struct Coord { unsigned x, y, z; };
struct Vec3 { float x, y, z; };

struct Grid {
    Coord size;
    Vec3 spacing;       // Positive physical distance along each axis.
    Vec3 first_center;  // World coordinate of the first voxel center.
};

struct Region {
    Coord lower;
    unsigned side;  // Half-open cube in finest-grid voxel coordinates.
};

struct SpeedRange { float min, max; };
struct RawVoxel { float speed; bool valid; };
struct Voxel { std::uint16_t speed, coverage; };

// Both brick arrays use X-fastest order. Coverage 0 means invalid.
using RawBrick = std::array<RawVoxel, brick_voxels>;
using Brick = std::array<Voxel, brick_voxels>;

struct Node {
    std::optional<NodeId> first_child;  // Eight contiguous nodes when present.
    std::optional<BrickId> brick;
};

struct OctreeIndex {
    Grid grid;
    SpeedRange speed_range;
    Region root;
    std::vector<Node> nodes;  // Entry 0 is the root.
};

class GridSource {
public:
    virtual ~GridSource() = default;
    virtual Grid grid() const = 0;
    virtual SpeedRange valid_speed_range() const = 0;

    // Only read this leaf region. Pad voxels outside the grid as invalid.
    virtual RawBrick read_leaf(Coord lower) const = 0;
};

class BrickStore {
public:
    virtual ~BrickStore() = default;
    // Appending returns an ID that can be read for the remainder of the build.
    virtual BrickId append(const Brick& brick) = 0;
    virtual Brick read(BrickId id) const = 0;
};

class OctreeBuilder {
public:
    OctreeBuilder(const GridSource& source, BrickStore& store);
    OctreeIndex build();

private:
    void build_node(OctreeIndex& index, NodeId id, Region region);

    const GridSource& source_;
    BrickStore& store_;
};

struct Rgba { float r = 0, g = 0, b = 0, a = 0; };

struct RayState {
    Vec3 origin;     // Finest-grid voxel coordinates.
    Vec3 direction;  // In voxel coordinates per unit of physical distance.
    float t = 0;
    float end = 0;
    Rgba accumulated;
};

struct TraceSettings {
    unsigned level;  // Root is level 0.
    float step;       // Positive physical distance.
};

struct NodeLocation { NodeId id; Region region; };

class BrickCache {
public:
    virtual ~BrickCache() = default;

    // Look up a resident brick. The pointer remains valid until service().
    virtual const Brick* find(BrickId id) const = 0;

    // Requests may contain duplicates and exceed capacity. Leave at least
    // one requested brick resident and return true, or report failure.
    virtual bool service(const std::vector<BrickId>& requests) = 0;
};

// Advance preinitialized, clipped camera rays until all pixels are complete.
void render(const OctreeIndex& index, TraceSettings settings,
            BrickCache& cache, std::vector<RayState>& rays);

// TODO(1) Encode valid speeds linearly over the full uint16 range, rounding
// to the nearest code. A constant valid range uses code zero. A valid voxel
// has full coverage even at zero speed. A fully invalid leaf has no payload.
std::optional<Brick> encode_leaf(const RawBrick& input, SpeedRange range);

// TODO(2) Reduce one child into its octant of a zero-initialized parent.
// Leave all other octants unchanged. Coverage controls how much each sample counts.
void reduce_child(const Brick& child, unsigned octant, Brick& parent);

// TODO(3) The root starts at (0, 0, 0). Its edge is the smallest power of two
// that covers the grid and is at least brick_side. Octant bits 0/1/2 denote
// the high half of X/Y/Z. Return no child for a region entirely outside the grid.
Region root_region(const Grid& grid);
std::optional<Region> child_region(Region parent, unsigned octant, const Grid& grid);

// TODO(4) Locate the region containing a sample at the requested depth.
// Stop earlier if the current node has no children.
NodeLocation find_node(const OctreeIndex& index, Vec3 sample, unsigned level);

// TODO(5) Select the nearest voxel in the brick for a sample inside the region.
Voxel sample_brick(const Brick& brick, Region region, Vec3 sample);

// TODO(6) Update front-to-back RGBA using the coverage and sample distance.
void composite_sample(Rgba& accumulated, Voxel voxel, float step_ratio);

// TODO(7) Run one ray until completion or a missing brick. On a miss, return
// its ID and keep t and accumulated RGBA at the state before that sample.
// Return no ID only once the ray is complete.
std::optional<BrickId> trace_ray(const OctreeIndex& index, TraceSettings settings,
                                 const BrickCache& cache, RayState& ray);

} // namespace cfd::exercise
