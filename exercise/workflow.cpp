#include "workflow.hpp"

#include <stdexcept>

namespace cfd::exercise {

OctreeBuilder::OctreeBuilder(const GridSource& source, BrickStore& store)
    : source_(source), store_(store) {}

OctreeIndex OctreeBuilder::build() {
    const Grid grid = source_.grid();
    OctreeIndex index{grid, source_.valid_speed_range(), root_region(grid), {Node{}}};
    build_node(index, 0, index.root);
    return index;
}

void OctreeBuilder::build_node(OctreeIndex& index, NodeId id, Region region) {
    if (region.side == brick_side) {
        if (const auto leaf = encode_leaf(source_.read_leaf(region.lower), index.speed_range))
            index.nodes[id].brick = store_.append(*leaf);
        return;
    }

    const NodeId first = index.nodes.size();
    index.nodes.resize(first + octant_count);
    for (unsigned octant = 0; octant < octant_count; ++octant) {
        if (const auto child = child_region(region, octant, index.grid))
            build_node(index, first + octant, *child);
    }

    Brick parent{};
    bool has_payload = false;
    for (unsigned octant = 0; octant < octant_count; ++octant) {
        if (const auto brick = index.nodes[first + octant].brick) {
            reduce_child(store_.read(*brick), octant, parent);
            has_payload = true;
        }
    }
    if (has_payload) {
        index.nodes[id] = {first, store_.append(parent)};
    } else {
        index.nodes.resize(first);
    }
}

void render(const OctreeIndex& index, TraceSettings settings,
            BrickCache& cache, std::vector<RayState>& rays) {
    std::vector<bool> finished(rays.size());
    std::vector<BrickId> requests;

    for (;;) {
        requests.clear();
        for (std::size_t pixel = 0; pixel < rays.size(); ++pixel) {
            if (finished[pixel]) continue;
            const auto missing = trace_ray(index, settings, cache, rays[pixel]);
            if (missing)
                requests.push_back(*missing);
            else
                finished[pixel] = true;
        }
        if (requests.empty()) return;
        if (!cache.service(requests))
            throw std::runtime_error("brick cache could not service any request");
    }
}

} // namespace cfd::exercise
