#include "workflow.hpp"

#include <stdexcept>

namespace cfd::exercise {

std::optional<Brick> encode_leaf([[maybe_unused]] const RawBrick& input,
                                 [[maybe_unused]] SpeedRange range) {
    throw std::logic_error("TODO(1) encode_leaf");
}

void reduce_child([[maybe_unused]] const Brick& child, [[maybe_unused]] unsigned octant,
                  [[maybe_unused]] Brick& parent) {
    throw std::logic_error("TODO(2) reduce_child");
}

Region root_region([[maybe_unused]] const Grid& grid) {
    throw std::logic_error("TODO(3) root_region");
}

std::optional<Region> child_region([[maybe_unused]] Region parent,
                                   [[maybe_unused]] unsigned octant,
                                   [[maybe_unused]] const Grid& grid) {
    throw std::logic_error("TODO(3) child_region");
}

NodeLocation find_node([[maybe_unused]] const OctreeIndex& index, [[maybe_unused]] Vec3 sample,
                       [[maybe_unused]] unsigned level) {
    throw std::logic_error("TODO(4) find_node");
}

Voxel sample_brick([[maybe_unused]] const Brick& brick, [[maybe_unused]] Region region,
                   [[maybe_unused]] Vec3 sample) {
    throw std::logic_error("TODO(5) sample_brick");
}

void composite_sample([[maybe_unused]] Rgba& accumulated, [[maybe_unused]] Voxel voxel,
                      [[maybe_unused]] float step_ratio) {
    throw std::logic_error("TODO(6) composite_sample");
}

std::optional<BrickId> trace_ray([[maybe_unused]] const OctreeIndex& index,
                                 [[maybe_unused]] TraceSettings settings,
                                 [[maybe_unused]] const BrickCache& cache,
                                 [[maybe_unused]] RayState& ray) {
    throw std::logic_error("TODO(7) trace_ray");
}

} // namespace cfd::exercise
