#include "volume.hpp"

#ifdef CFD_CUDA
#include "gpu.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <list>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#if defined(__linux__)
#include <sys/resource.h>
#endif

namespace cfd {
namespace {

namespace fs = std::filesystem;

constexpr std::uint64_t brick_bytes = brick_voxels * sizeof(Voxel);
constexpr unsigned upload_batch_bricks = 8;
using Clock = std::chrono::steady_clock;

double elapsed_ms(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Index {
    Header header;
    std::vector<Node> nodes;
};

Index read_index(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    Index index;
    auto& h = index.header;
    in.read(reinterpret_cast<char*>(&h), sizeof(h));
    if (!in || std::memcmp(h.magic, "CFDBRICK", 8) || (h.version != 1 && h.version != 2) || !h.nodes)
        throw std::runtime_error("invalid tree index header");
    struct LegacyNode { std::uint32_t children, brick; };
    const auto node_bytes = h.version == 1 ? sizeof(LegacyNode) : sizeof(Node);
    const auto size = h.grid.size;
    if (!size.x || !size.y || !size.z || h.root_side < brick_side ||
        h.root_side > (1u << 20) || (h.root_side & (h.root_side-1)) ||
        std::max({size.x, size.y, size.z}) > h.root_side ||
        !std::isfinite(h.min_speed) || !std::isfinite(h.max_speed) || h.min_speed > h.max_speed ||
        fs::file_size(path) != sizeof(h) + std::uint64_t(h.nodes) * node_bytes)
        throw std::runtime_error("invalid dimensions or node count in index");

    index.nodes.resize(h.nodes);
    if (h.version == 1) {
        std::vector<LegacyNode> legacy(h.nodes);
        in.read(reinterpret_cast<char*>(legacy.data()), legacy.size() * sizeof(LegacyNode));
        for (unsigned i = 0; i < h.nodes; ++i)
            index.nodes[i] = {legacy[i].children, legacy[i].brick};
    } else {
        in.read(reinterpret_cast<char*>(index.nodes.data()), index.nodes.size() * sizeof(Node));
    }
    if (!in)
        throw std::runtime_error("short tree index");
    for (unsigned id = 0; id < index.nodes.size(); ++id) {
        const auto node = index.nodes[id];
        if ((node.children != none && (node.children <= id || std::uint64_t(node.children) + 8 > h.nodes)) ||
            (node.brick != none && (node.brick >= h.bricks || node.min_speed > node.max_speed)) ||
            (node.brick == none && node.children != none))
            throw std::runtime_error("invalid child or brick index");
    }
    return index;
}

class PageCache {
public:
    PageCache(const fs::path& file, unsigned bricks, unsigned capacity, unsigned page_bricks)
        : file_(file, std::ios::binary), bricks_(bricks), capacity_(capacity), page_bricks_(page_bricks),
          seen_((std::uint64_t(bricks) + page_bricks - 1) / page_bricks) {
        if (!file_ || fs::file_size(file) != std::uint64_t(bricks) * brick_bytes)
            throw std::runtime_error("brick pool size does not match the index");
    }

    const Voxel* get(unsigned number) {
        const auto cached = lookup_.find(number);
        if (cached != lookup_.end()) {
            ++hits;
            pages_.splice(pages_.begin(), pages_, cached->second);
        } else {
            std::vector<Voxel> storage;
            if (pages_.size() == capacity_) {
                resident_bytes_ -= pages_.back().voxels.size() * sizeof(Voxel);
                lookup_.erase(pages_.back().number);
                storage = std::move(pages_.back().voxels);
                pages_.pop_back();
            }
            load(number, std::move(storage));
        }
        return pages_.front().voxels.data();
    }

    unsigned page(unsigned brick) const { return brick / page_bricks_; }
    std::size_t voxel_offset(unsigned brick) const {
        return std::size_t(brick % page_bricks_) * brick_voxels;
    }

    std::uint64_t reads = 0, rereads = 0, hits = 0, bytes_read = 0, peak_bytes = 0, end_offset = 0;
    double read_ms = 0;

private:
    struct Page {
        unsigned number;
        std::vector<Voxel> voxels;
    };

    void load(unsigned number, std::vector<Voxel> storage) {
        const auto start = Clock::now();
        const unsigned first = number * page_bricks_;
        const unsigned count = std::min(page_bricks_, bricks_ - first);
        storage.resize(count * brick_voxels);
        Page page{number, std::move(storage)};
        file_.seekg(first * brick_bytes);
        file_.read(reinterpret_cast<char*>(page.voxels.data()), count * brick_bytes);
        if (!file_)
            throw std::runtime_error("failed to read brick page");
        ++reads;
        rereads += seen_[number];
        seen_[number] = true;
        bytes_read += count * brick_bytes;
        end_offset = std::max(end_offset, (std::uint64_t(first) + count) * brick_bytes);
        resident_bytes_ += count * brick_bytes;
        peak_bytes = std::max(peak_bytes, resident_bytes_);
        pages_.push_front(std::move(page));
        lookup_.emplace(number, pages_.begin());
        read_ms += elapsed_ms(start);
    }

    std::ifstream file_;
    const unsigned bricks_, capacity_, page_bricks_;
    std::list<Page> pages_;
    std::unordered_map<unsigned, std::list<Page>::iterator> lookup_;
    std::vector<bool> seen_;
    std::uint64_t resident_bytes_ = 0;
};

Vec3 scale(Vec3 p, float s) { return {p.x*s, p.y*s, p.z*s}; }
Vec3 add(Vec3 p, Vec3 q) { return {p.x+q.x, p.y+q.y, p.z+q.z}; }
Vec3 divide(Vec3 p, Vec3 q) { return {p.x/q.x, p.y/q.y, p.z/q.z}; }
Vec3 cross(Vec3 p, Vec3 q) { return {p.y*q.z-p.z*q.y, p.z*q.x-p.x*q.z, p.x*q.y-p.y*q.x}; }
float dot(Vec3 p, Vec3 q) { return p.x*q.x + p.y*q.y + p.z*q.z; }
float length(Vec3 p) { return std::sqrt(dot(p, p)); }

Vec3 unit(Vec3 p) {
    const float l = length(p);
    if (!(l > 0) || !std::isfinite(l))
        throw std::runtime_error("invalid camera direction");
    return scale(p, 1/l);
}

bool intersect_axis(float origin, float direction, float bound, float& entry, float& exit) {
    if (std::abs(direction) < 1e-12f)
        return origin >= 0 && origin < bound;
    const float a = -origin / direction;
    const float b = (bound - origin) / direction;
    entry = std::max(entry, std::min(a, b));
    exit = std::min(exit, std::max(a, b));
    return entry < exit;
}

void initialize_rays(std::vector<Ray>& rays, Grid grid, const RenderOptions& options,
                     TraceParameters& params) {
    const Vec3 direction = unit(options.direction);
    const Vec3 world_up = std::abs(direction.z) < 0.99f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    const Vec3 right = unit(cross(direction, world_up));
    const Vec3 up = cross(right, direction);
    const Vec3 extent{grid.size.x*grid.spacing.x, grid.size.y*grid.spacing.y, grid.size.z*grid.spacing.z};
    const Vec3 plane = add(scale(extent, 0.5f), scale(direction, -length(extent)));
    const auto projected_span = [extent](Vec3 v) {
        return std::abs(v.x)*extent.x + std::abs(v.y)*extent.y + std::abs(v.z)*extent.z;
    };
    const float pixel = 1.04f * std::max(projected_span(right)/options.width, projected_span(up)/options.height);
    params.direction = divide(direction, grid.spacing);
    // Limit t's magnitude to the volume chord so small steps survive float rounding.
    const auto default_step = std::min({grid.spacing.x, grid.spacing.y, grid.spacing.z}) * 0.5f;
    params.reference_step = options.reference_step > 0 ? options.reference_step : default_step;
    params.step = options.step > 0 ? options.step : default_step;
    if (!(pixel > 0) || !std::isfinite(pixel) || !(params.step > 0) ||
        length(extent) / params.step >= 4000000.0f)
        throw std::runtime_error("grid physical extents are too large for the sampling step");
    for (unsigned y = 0; y < options.height; ++y) {
        for (unsigned x = 0; x < options.width; ++x) {
            const float u = (float(x) + 0.5f - float(options.width)/2) * pixel;
            const float v = (float(options.height)/2 - float(y) - 0.5f) * pixel;
            const auto p = divide(add(add(plane, scale(right, u)), scale(up, v)), grid.spacing);
            float entry = 0, exit = std::numeric_limits<float>::infinity();
            if (intersect_axis(p.x, params.direction.x, grid.size.x, entry, exit) &&
                intersect_axis(p.y, params.direction.y, grid.size.y, entry, exit) &&
                intersect_axis(p.z, params.direction.z, grid.size.z, entry, exit)) {
                auto& ray = rays[std::size_t(y) * options.width + x];
                ray.origin = add(p, scale(params.direction, entry));
                ray.end = exit - entry;
            }
        }
    }
}

void write_image(const fs::path& output, const std::vector<Ray>& rays, const RenderOptions& options) {
    std::ofstream out(output, std::ios::binary);
    out << "P6\n" << options.width << ' ' << options.height << "\n255\n";
    std::vector<unsigned char> bytes(rays.size() * 3);
    for (std::size_t i = 0; i < rays.size(); ++i) {
        const auto& ray = rays[i];
        const float background = (1.0f - ray.a) * 0.035f;
        const auto byte = [background](float channel) {
            return static_cast<unsigned char>(std::lround(std::clamp(channel + background, 0.0f, 1.0f)*255));
        };
        bytes[3*i] = byte(ray.r);
        bytes[3*i+1] = byte(ray.g);
        bytes[3*i+2] = byte(ray.b);
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    out.close();
    if (!out)
        throw std::runtime_error("failed to write image");
}

TransferFunction read_transfer(const fs::path& path, const Header& header) {
    TransferFunction function;
    if (path.empty()) return function;
    function.speed_min = header.min_speed;
    function.speed_range = header.max_speed - header.min_speed;
    if (!std::isfinite(function.speed_range))
        throw std::runtime_error("invalid physical speed range for the transfer function");

    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open transfer function");
    struct Knot { float speed; std::array<float, 4> rgba; };
    std::vector<Knot> knots;
    for (std::string line; std::getline(input, line);) {
        std::istringstream row(line);
        row >> std::ws;
        if (row.eof() || row.peek() == '#') continue;
        Knot knot;
        if (!(row >> knot.speed >> knot.rgba[0] >> knot.rgba[1] >> knot.rgba[2] >> knot.rgba[3]) ||
            !std::isfinite(knot.speed) || !std::all_of(knot.rgba.begin(), knot.rgba.end(),
                [](float value) { return value >= 0 && value <= 1; }))
            throw std::runtime_error("transfer rows must be speed and four RGBA values in [0,1]");
        row >> std::ws;
        if (!row.eof() || (!knots.empty() && knot.speed <= knots.back().speed))
            throw std::runtime_error("transfer function speed keys must be strictly increasing");
        for (auto& channel : knot.rgba) channel = std::round(channel * 255.f);
        knots.push_back(knot);
    }
    if (!input.eof() || knots.size() < 2)
        throw std::runtime_error("transfer function requires at least two speed keys");

    function.domain_min = knots.front().speed;
    const float domain_span = knots.back().speed - function.domain_min;
    function.inverse_domain_span = 1.f / domain_span;
    if (!std::isfinite(domain_span) || !std::isfinite(function.inverse_domain_span))
        throw std::runtime_error("invalid transfer function domain");

    unsigned hi = 1;
    for (unsigned i = 0; i < transfer_texels; ++i) {
        const float speed = function.domain_min + domain_span * (float(i) / (transfer_texels - 1));
        while (hi < knots.size() - 1 && speed > knots[hi].speed) ++hi;
        const auto& a = knots[hi - 1];
        const auto& b = knots[hi];
        const float t = std::clamp((speed - a.speed) / (b.speed - a.speed), 0.f, 1.f);
        for (unsigned channel = 0; channel < a.rgba.size(); ++channel) {
            const auto code = static_cast<unsigned>(a.rgba[channel] + t * (b.rgba[channel] - a.rgba[channel]));
            function.rgba8[i] |= code << (8 * channel);
        }
    }
    function.enabled = true;
    return function;
}

template<class Value>
std::vector<Value> read_dense_file(const fs::path& file, std::uint64_t samples) {
    std::ifstream input(file, std::ios::binary);
    if (!input || fs::file_size(file) != samples * sizeof(Value) ||
        samples > std::vector<Value>().max_size() ||
        samples * sizeof(Value) > std::numeric_limits<std::streamsize>::max())
        throw std::runtime_error("dense RAW size does not match the reference grid");
    std::vector<Value> values(samples);
    input.read(reinterpret_cast<char*>(values.data()), values.size() * sizeof(Value));
    if (!input) throw std::runtime_error("failed to read dense reference data");
    return values;
}

void render_dense(const Header& header, TraceParameters params, const RenderOptions& options,
                  std::vector<Ray>& rays) {
    const auto grid = header.grid.size;
    const auto count = std::uint64_t(grid.x) * grid.y * grid.z;
    const auto speeds = read_dense_file<float>(options.dense_speed, count);
    const auto mask = options.dense_mask == "-" ? std::vector<std::uint8_t>() :
                      read_dense_file<std::uint8_t>(options.dense_mask, count);
    const auto range = double(header.max_speed) - header.min_speed;
    for (auto& ray : rays) {
        while (incomplete(ray, params)) {
            const auto sample = next_sample(ray, params);
            const auto x = static_cast<unsigned>(std::max(sample.position.x, 0.f));
            const auto y = static_cast<unsigned>(std::max(sample.position.y, 0.f));
            const auto z = static_cast<unsigned>(std::max(sample.position.z, 0.f));
            if (x < grid.x && y < grid.y && z < grid.z) {
                const auto offset = (std::size_t(z) * grid.y + y) * grid.x + x;
                if (mask.empty() || mask[offset]) {
                    const float speed = speeds[offset];
                    if (!std::isfinite(speed))
                        throw std::runtime_error("dense reference contains a non-finite valid sample");
                    const double scaled = range > 0 ? (speed - double(header.min_speed)) / range : 0;
                    composite(ray, float(std::clamp(scaled, 0.0, 1.0)), 1.f, sample.distance, params);
                }
            }
            advance(ray, params.step);
        }
        ray.t = ray.end;
    }
}

struct RenderStats {
    std::uint64_t rounds = 0, loads = 0, requested = 0, batches = 0;
    std::uint64_t gpu_bytes = 0, map_upload_bytes = 0;
    double trace_ms = 0, kernel_ms = 0, upload_ms = 0, pipeline_ms = 0;
};

class BrickSlots {
public:
    BrickSlots(unsigned capacity, unsigned bricks, bool gpu)
        : capacity_(capacity), occupants(capacity, none), resident(gpu ? 0 : bricks, none),
          voxels(gpu ? 0 : std::size_t(capacity) * brick_voxels) {}

    unsigned claim(unsigned position, unsigned brick) {
        const auto evicted = occupants[position];
        occupants[position] = brick;
        if (!resident.empty()) {
            if (evicted != none) resident[evicted] = none;
            resident[brick] = position;
        }
        return evicted;
    }

    unsigned capacity_, next = 0;
    std::vector<unsigned> occupants, resident;
    std::vector<Voxel> voxels;
};

void trace_cpu(const Index& index, const BrickSlots& slots, TraceParameters params,
               std::vector<Ray>& rays, std::vector<unsigned>& requests, std::vector<bool>& seen,
               std::uint64_t& unfinished) {
    requests.clear();
    unfinished = 0;
    for (auto& ray : rays) {
        if (ray.t >= ray.end) continue;
        trace_ray(ray, index.nodes.data(), slots.voxels.data(), slots.resident.data(), params);
        if (ray.t < ray.end) ++unfinished;
        if (ray.waiting != none && !seen[ray.waiting]) {
            seen[ray.waiting] = true;
            requests.push_back(ray.waiting);
        }
    }
    for (auto id : requests) seen[id] = false;
}

template<class Upload>
void service_requests(std::vector<unsigned>& requests, bool grouped, PageCache& pages,
                      BrickSlots& slots, std::vector<Voxel>& staging, RenderStats& stats, Upload upload) {
    if (grouped) std::sort(requests.begin(), requests.end());
    const auto count = std::min<std::size_t>(requests.size(), slots.capacity_);

    unsigned last_page = none;
    const Voxel* payload = nullptr;
    for (std::size_t start = 0; start < count;) {
        const unsigned slot = slots.next;
        const auto batch = static_cast<unsigned>(std::min<std::size_t>(
            {upload_batch_bricks, count - start, slots.capacity_ - slot}));
        std::array<unsigned, upload_batch_bricks> evicted{};
        for (unsigned i = 0; i < batch; ++i) {
            const auto brick = requests[start + i];
            const auto page = pages.page(brick);
            if (!grouped || page != last_page) {
                payload = pages.get(page);
                last_page = page;
            }
            const auto* source = payload + pages.voxel_offset(brick);
            std::copy_n(source, brick_voxels, staging.data() + std::size_t(i) * brick_voxels);
            evicted[i] = slots.claim(slot + i, brick);
        }
        const auto before_upload = Clock::now();
        upload(slot, staging.data(), batch, evicted.data(), requests.data() + start);
        stats.upload_ms += elapsed_ms(before_upload);
        ++stats.batches;
        slots.next = (slot + batch) % slots.capacity_;
        start += batch;
    }
    stats.loads += count;
}

RenderStats render_octree(const Index& index, const RenderOptions& options, TraceParameters params,
                          PageCache& pages, std::vector<Ray>& rays) {
    const auto brick_count = index.header.bricks;
    const auto capacity = std::min(options.brick_slots, std::max(1u, brick_count));
    BrickSlots slots(capacity, brick_count, options.gpu);
    std::vector<Voxel> staging(std::min(capacity, upload_batch_bricks) * brick_voxels);
    std::vector<bool> seen(options.gpu ? 0 : brick_count);
    std::vector<unsigned> requests;
    RenderStats stats;
#ifdef CFD_CUDA
    std::unique_ptr<GpuRaycaster> gpu;
    if (options.gpu) gpu = std::make_unique<GpuRaycaster>(index.nodes, rays, capacity, brick_count);
#endif
    const auto pipeline_start = Clock::now();
    while (true) {
        ++stats.rounds;
        std::uint64_t unfinished = 0;
        const auto before_trace = Clock::now();
#ifdef CFD_CUDA
        if (gpu) gpu->trace(params, requests, unfinished);
        else
#endif
            trace_cpu(index, slots, params, rays, requests, seen, unfinished);
        stats.trace_ms += elapsed_ms(before_trace);

        if (!unfinished && requests.empty()) break;
        if (!unfinished || requests.empty())
            throw std::runtime_error("ray traversal stalled: inconsistent unfinished ray and request counts");
        for (const auto brick : requests) {
            if (brick >= brick_count)
                throw std::runtime_error("renderer requested a brick outside its pool");
        }
        stats.requested += requests.size();
        service_requests(requests, options.group_by_page, pages, slots, staging, stats,
            [&](unsigned first, const Voxel* blocks, unsigned count, const unsigned* evicted,
                const unsigned* inserted) {
#ifdef CFD_CUDA
                if (gpu) { gpu->upload(first, blocks, count, evicted, inserted); return; }
#else
                (void)evicted;
                (void)inserted;
#endif
                std::copy_n(blocks, std::size_t(count) * brick_voxels,
                            slots.voxels.data() + std::size_t(first) * brick_voxels);
            });
    }
    stats.pipeline_ms = elapsed_ms(pipeline_start);
#ifdef CFD_CUDA
    if (gpu) {
        gpu->finish(rays);
        stats.gpu_bytes = gpu->memory_bytes();
        stats.map_upload_bytes = gpu->resident_update_bytes();
        stats.kernel_ms = gpu->trace_ms();
    }
#endif
    return stats;
}

std::uint64_t peak_rss_kib() {
#if defined(__linux__)
    rusage usage{};
    if (!getrusage(RUSAGE_SELF, &usage)) return usage.ru_maxrss;
#endif
    return 0;
}

std::uint64_t storage_read_bytes() {
#if defined(__linux__)
    std::ifstream counters("/proc/self/io");
    for (std::string key; counters >> key;) {
        std::uint64_t value;
        if (!(counters >> value)) break;
        if (key == "read_bytes:") return value;
    }
#endif
    return 0;
}

} // namespace

void render(const fs::path& dataset, const fs::path& image, const RenderOptions& options) {
    const auto start = Clock::now();
    const auto storage_start = storage_read_bytes();
    const auto index = read_index(dataset / "index.bin");
    const auto& h = index.header;
    unsigned finest = 0;
    for (unsigned size = h.root_side; size > brick_side; size /= 2) ++finest;
    const unsigned level = options.level < 0 ? finest : options.level;
    if (level > finest) throw std::runtime_error("requested level exceeds octree depth");
    const Vec3 spacing = h.grid.spacing;
    if (!(spacing.x > 0 && spacing.y > 0 && spacing.z > 0) ||
        !std::isfinite(spacing.x) || !std::isfinite(spacing.y) || !std::isfinite(spacing.z))
        throw std::runtime_error("invalid voxel spacing");
    if (!options.width || !options.height || !options.ram_pages || !options.brick_slots ||
        !options.page_bricks || options.page_bricks > 1024)
        throw std::runtime_error("image dimensions and cache budgets must be positive");
#ifndef CFD_CUDA
    if (options.gpu) throw std::runtime_error("build the CUDA renderer with make gpu to use --gpu");
#endif
    const bool dense = !options.dense_speed.empty();
    if (dense && (options.gpu || level != finest))
        throw std::runtime_error("the dense reference requires CPU and the finest level");

    TraceParameters params{};
    params.root_side = h.root_side;
    params.level = level;
    params.opacity_stop = options.opacity_stop;
    params.transfer = read_transfer(options.transfer, h);
    std::vector<Ray> rays(std::size_t(options.width) * options.height);
    initialize_rays(rays, h.grid, options, params);
    if (dense) {
        render_dense(h, params, options, rays);
        write_image(image, rays, options);
        std::cout << "backend=dense_cpu step=" << params.step << " render_ms=" << elapsed_ms(start)
                  << " peak_rss_kib=" << peak_rss_kib() << '\n';
        return;
    }

    PageCache pages(dataset / "bricks.bin", h.bricks, options.ram_pages, options.page_bricks);
    const auto stats = render_octree(index, options, params, pages, rays);
    write_image(image, rays, options);
    const auto storage_end = storage_read_bytes();
    std::cout << "backend=" << (options.gpu ? "cuda" : "cpu") << " level=" << level
              << " step=" << params.step << " page_bricks=" << options.page_bricks << " rounds=" << stats.rounds
              << " unfinished_rays=0 brick_requests=" << stats.requested << " brick_loads=" << stats.loads
              << " page_reads=" << pages.reads << " page_rereads=" << pages.rereads
              << " page_cache_hits=" << pages.hits << " page_bytes_read=" << pages.bytes_read
              << " max_page_end_offset=" << pages.end_offset
              << " process_storage_read_bytes=" << (storage_end >= storage_start ? storage_end - storage_start : 0)
              << " ram_page_peak_bytes=" << pages.peak_bytes << " peak_rss_kib=" << peak_rss_kib()
              << " brick_bytes_copied=" << stats.loads * brick_bytes
              << " upload_bytes=" << (options.gpu ? stats.loads * brick_bytes : 0)
              << " upload_batches=" << stats.batches << " map_upload_bytes=" << stats.map_upload_bytes
              << " gpu_buffer_bytes=" << stats.gpu_bytes
              << " trace_ms=" << stats.trace_ms << " gpu_kernel_ms=" << stats.kernel_ms
              << " upload_ms=" << stats.upload_ms << " page_read_ms=" << pages.read_ms
              << " pipeline_ms=" << stats.pipeline_ms << " render_ms=" << elapsed_ms(start) << '\n';
}

} // namespace cfd
