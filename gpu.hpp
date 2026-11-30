#pragma once

#include "raycast.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace cfd {

// The node table, RGBA accumulators, brick slots, and resident map live on
// the device throughout a render. The scheduler owns the host page cache.
class GpuRaycaster {
public:
    GpuRaycaster(const std::vector<Node>& nodes, const std::vector<Ray>& rays,
                 unsigned slots, unsigned brick_count);
    ~GpuRaycaster();

    // Requests are unique brick IDs in device discovery order. Each unfinished
    // ray remains at its first missing sample until a subsequent launch.
    void trace(TraceParameters params, std::vector<unsigned>& requests, std::uint64_t& unfinished);

    // Payloads and their evicted/inserted IDs follow consecutive slot order.
    // Within one round each slot changes at most once. Inserted IDs are
    // distinct and previously absent. The evicted ID is none for an empty slot.
    void upload(unsigned first_slot, const Voxel* blocks, unsigned count,
                const unsigned* evicted, const unsigned* inserted);
    void finish(std::vector<Ray>& rays);

    // Explicit device buffers in bytes. Runtime context memory is separate.
    std::uint64_t memory_bytes() const;
    std::uint64_t resident_update_bytes() const;
    double trace_ms() const;

private:
    struct Buffers;
    std::unique_ptr<Buffers> buffers_;
};

} // namespace cfd
