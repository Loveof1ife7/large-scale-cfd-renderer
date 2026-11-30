#include <cuda_runtime.h>

#include "gpu.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace cfd {
namespace {

constexpr unsigned warp_width = 32;
constexpr unsigned threads_per_block = 128;

void check(cudaError_t result, const char* operation) {
    if (result != cudaSuccess)
        throw std::runtime_error(std::string(operation) + ": " + cudaGetErrorString(result));
}

template <class T>
class DeviceBuffer {
public:
    explicit DeviceBuffer(std::size_t count) : count_(count) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::runtime_error("CUDA buffer size overflows size_t");
        if (count) check(cudaMalloc(&pointer_, bytes()), "allocate CUDA buffer");
    }

    ~DeviceBuffer() { if (pointer_) cudaFree(pointer_); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;

    T* data() const { return pointer_; }
    std::size_t size() const { return count_; }
    std::size_t bytes() const { return count_ * sizeof(T); }

private:
    const std::size_t count_;
    T* pointer_ = nullptr;
};

class Event {
public:
    Event() { check(cudaEventCreate(&event_), "create CUDA event"); }
    ~Event() { cudaEventDestroy(event_); }
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    cudaEvent_t get() const { return event_; }

private:
    cudaEvent_t event_{};
};

struct TraceStatus {
    unsigned long long unfinished;
    unsigned requested;
};

struct SlotUpdate {
    unsigned evicted, inserted, slot;
};

__global__ void apply_slot_updates(unsigned* resident, const SlotUpdate* updates, std::size_t count) {
    const std::size_t index = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
    if (index >= count) return;
    const auto update = updates[index];
    if (update.evicted != none) resident[update.evicted] = none;
    resident[update.inserted] = update.slot;
}

__global__ void trace_rays(Ray* rays, std::size_t ray_count, const Node* nodes,
                           const Voxel* slots, const unsigned* resident,
                           unsigned* seen, unsigned* requests, TraceStatus* status,
                           TraceParameters params) {
    const std::size_t index = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
    unsigned missing = none;
    bool unfinished = false;
    if (index < ray_count && rays[index].t < rays[index].end) {
        Ray ray = rays[index];
        trace_ray(ray, nodes, slots, resident, params);
        rays[index] = ray;
        missing = ray.waiting;
        unfinished = ray.t < ray.end;
    }

    const unsigned lane = threadIdx.x % warp_width;
    __shared__ unsigned unfinished_by_warp[threads_per_block / warp_width];
    const unsigned unfinished_mask = __ballot_sync(0xffffffffu, unfinished);
    if (lane == 0) unfinished_by_warp[threadIdx.x / warp_width] = __popc(unfinished_mask);
#if __CUDA_ARCH__ >= 700
    const unsigned requesting = __ballot_sync(0xffffffffu, missing != none);
#endif

    if (missing != none) {
        // Combine requests for the same brick within a warp before touching
        // the bitmap. Only the first writer globally appends to the queue.
#if __CUDA_ARCH__ >= 700
        const unsigned peers = __match_any_sync(requesting, missing);
        if (lane == unsigned(__ffs(peers) - 1))
#endif
        {
            const unsigned mask = 1u << (missing % warp_width);
            if (!(atomicOr(seen + missing / warp_width, mask) & mask))
                requests[atomicAdd(&status->requested, 1u)] = missing;
        }
    }

    __syncthreads();
    if (threadIdx.x == 0) {
        unsigned block_unfinished = 0;
        for (unsigned count : unfinished_by_warp) block_unfinished += count;
        if (block_unfinished)
            atomicAdd(&status->unfinished, static_cast<unsigned long long>(block_unfinished));
    }
}

} // namespace

struct GpuRaycaster::Buffers {
    Buffers(const std::vector<Node>& host_nodes, const std::vector<Ray>& host_rays,
            unsigned slot_capacity, unsigned brick_count)
        : nodes(host_nodes.size()), rays(host_rays.size()),
          voxels(std::size_t(slot_capacity) * brick_voxels), resident(brick_count),
          seen((std::size_t(brick_count) + warp_width - 1) / warp_width),
          requests(std::min<std::size_t>(host_rays.size(), brick_count)), status(1),
          updates(std::min(slot_capacity, brick_count)), slots(slot_capacity) {
        if (host_nodes.empty() || !slot_capacity)
            throw std::runtime_error("CUDA renderer requires an octree and at least one slot");
        pending.reserve(updates.size());
        check(cudaMemcpy(nodes.data(), host_nodes.data(), nodes.bytes(), cudaMemcpyHostToDevice),
              "upload octree to CUDA");
        if (!host_rays.empty())
            check(cudaMemcpy(rays.data(), host_rays.data(), rays.bytes(), cudaMemcpyHostToDevice),
                  "upload initial rays to CUDA");
        if (resident.size())
            check(cudaMemset(resident.data(), 0xff, resident.bytes()), "initialize CUDA resident map");
    }

    void update_residency() {
        const auto count = pending.size();
        if (!count) return;
        const auto bytes = count * sizeof(SlotUpdate);
        check(cudaMemcpy(updates.data(), pending.data(), bytes, cudaMemcpyHostToDevice),
              "upload CUDA slot updates");
        const auto blocks = (count - 1) / threads_per_block + 1;
        apply_slot_updates<<<static_cast<unsigned>(blocks), threads_per_block>>>(
            resident.data(), updates.data(), count);
        check(cudaGetLastError(), "apply CUDA slot updates");
        map_bytes_uploaded += bytes;
        pending.clear();
    }

    DeviceBuffer<Node> nodes;
    DeviceBuffer<Ray> rays;
    DeviceBuffer<Voxel> voxels;
    DeviceBuffer<unsigned> resident;
    DeviceBuffer<unsigned> seen;
    DeviceBuffer<unsigned> requests;
    DeviceBuffer<TraceStatus> status;
    DeviceBuffer<SlotUpdate> updates;
    const unsigned slots;
    std::vector<SlotUpdate> pending;
    Event start;
    Event stop;
    std::uint64_t map_bytes_uploaded = 0;
    double trace_ms = 0;
};

GpuRaycaster::GpuRaycaster(const std::vector<Node>& nodes, const std::vector<Ray>& rays,
                           unsigned slots, unsigned brick_count)
    : buffers_(std::make_unique<Buffers>(nodes, rays, slots, brick_count)) {}

GpuRaycaster::~GpuRaycaster() = default;

void GpuRaycaster::trace(TraceParameters params, std::vector<unsigned>& requests,
                         std::uint64_t& unfinished) {
    auto& gpu = *buffers_;
    requests.clear();
    unfinished = 0;
    gpu.update_residency();
    if (!gpu.rays.size()) return;

    if (gpu.seen.size())
        check(cudaMemset(gpu.seen.data(), 0, gpu.seen.bytes()), "clear CUDA request bitmap");
    check(cudaMemset(gpu.status.data(), 0, gpu.status.bytes()), "clear CUDA trace counters");
    const auto blocks = (gpu.rays.size() - 1) / threads_per_block + 1;
    if (blocks > std::numeric_limits<int>::max())
        throw std::runtime_error("image is too large for one CUDA launch");
    check(cudaEventRecord(gpu.start.get()), "start CUDA trace timer");
    trace_rays<<<static_cast<unsigned>(blocks), threads_per_block>>>(
        gpu.rays.data(), gpu.rays.size(), gpu.nodes.data(), gpu.voxels.data(), gpu.resident.data(),
        gpu.seen.data(), gpu.requests.data(), gpu.status.data(), params);
    check(cudaGetLastError(), "launch CUDA ray traversal");
    check(cudaEventRecord(gpu.stop.get()), "stop CUDA trace timer");

    TraceStatus status{};
    check(cudaMemcpy(&status, gpu.status.data(), sizeof(status), cudaMemcpyDeviceToHost),
          "read CUDA trace counters");
    if (status.requested > gpu.requests.size() || status.unfinished > gpu.rays.size())
        throw std::runtime_error("inconsistent CUDA trace counters");
    unfinished = status.unfinished;
    if (status.requested) {
        requests.resize(status.requested);
        check(cudaMemcpy(requests.data(), gpu.requests.data(), requests.size() * sizeof(unsigned),
                         cudaMemcpyDeviceToHost), "read CUDA brick requests");
    }
    float elapsed = 0;
    check(cudaEventElapsedTime(&elapsed, gpu.start.get(), gpu.stop.get()), "measure CUDA trace time");
    gpu.trace_ms += elapsed;
}

void GpuRaycaster::upload(unsigned first_slot, const Voxel* blocks, unsigned count,
                         const unsigned* evicted, const unsigned* inserted) {
    auto& gpu = *buffers_;
    if (first_slot > gpu.slots || count > gpu.slots - first_slot ||
        count > gpu.updates.size() - gpu.pending.size())
        throw std::runtime_error("brick upload exceeds CUDA slot capacity");
    if (!count) return;
    for (unsigned i = 0; i < count; ++i) {
        if ((evicted[i] != none && evicted[i] >= gpu.resident.size()) ||
            inserted[i] >= gpu.resident.size())
            throw std::runtime_error("brick upload references an invalid CUDA brick ID");
    }
    check(cudaMemcpy(gpu.voxels.data() + std::size_t(first_slot) * brick_voxels,
                     blocks, std::size_t(count) * brick_voxels * sizeof(Voxel),
                     cudaMemcpyHostToDevice), "upload CUDA brick slots");
    for (unsigned i = 0; i < count; ++i)
        gpu.pending.push_back({evicted[i], inserted[i], first_slot + i});
}

void GpuRaycaster::finish(std::vector<Ray>& rays) {
    const auto& gpu = *buffers_;
    rays.resize(gpu.rays.size());
    if (!rays.empty())
        check(cudaMemcpy(rays.data(), gpu.rays.data(), gpu.rays.bytes(), cudaMemcpyDeviceToHost),
              "read final CUDA rays");
}

std::uint64_t GpuRaycaster::memory_bytes() const {
    const auto& gpu = *buffers_;
    return gpu.nodes.bytes() + gpu.rays.bytes() + gpu.voxels.bytes() + gpu.resident.bytes() +
           gpu.seen.bytes() + gpu.requests.bytes() + gpu.status.bytes() + gpu.updates.bytes();
}

std::uint64_t GpuRaycaster::resident_update_bytes() const { return buffers_->map_bytes_uploaded; }

double GpuRaycaster::trace_ms() const { return buffers_->trace_ms; }

} // namespace cfd
