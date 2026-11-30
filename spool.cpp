#include "spool.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace cfd {
namespace {

namespace fs = std::filesystem;
constexpr unsigned buckets_per_directory = 1024;
constexpr unsigned record_bytes = 6;

std::uint64_t decimal_id(const std::string& text) {
    std::uint64_t id{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, id);
    if (parsed.ec != std::errc{} || parsed.ptr != end || std::to_string(id) != text)
        throw std::runtime_error("invalid bucket name: " + text);
    return id;
}

std::uint64_t morton(Coord lower) {
    const Coord p{lower.x / brick_side, lower.y / brick_side, lower.z / brick_side};
    std::uint64_t result = 0;
    for (unsigned bit = 0; bit < 15; ++bit) {
        const std::uint64_t octant = ((p.x >> bit) & 1u) | (((p.y >> bit) & 1u) << 1) |
                                     (((p.z >> bit) & 1u) << 2);
        result |= octant << (3 * bit);
    }
    return result;
}

float read_speed(const unsigned char* record) {
    static_assert(sizeof(float) == sizeof(std::uint32_t) && std::numeric_limits<float>::is_iec559);
    const auto bits = std::uint32_t(record[2]) | (std::uint32_t(record[3]) << 8) |
                      (std::uint32_t(record[4]) << 16) | (std::uint32_t(record[5]) << 24);
    float speed;
    std::memcpy(&speed, &bits, sizeof(float));
    if (!std::isfinite(speed) || speed < 0)
        throw std::runtime_error("bucket contains an invalid velocity magnitude");
    return speed;
}

} // namespace

SpoolInput::SpoolInput(const fs::path& spool, Coord size)
    : directory_(spool / "leaf"), size_(size),
      bricks_{(size.x + brick_side - 1) / brick_side, (size.y + brick_side - 1) / brick_side,
              (size.z + brick_side - 1) / brick_side} {
    const auto grid_bricks = std::uint64_t(bricks_.x) * bricks_.y * bricks_.z;
    for (const auto& group : fs::directory_iterator(directory_)) {
        if (!group.is_directory()) throw std::runtime_error("expected a bucket directory");
        const auto group_id = decimal_id(group.path().filename().string());
        for (const auto& bucket : fs::directory_iterator(group.path())) {
            if (!bucket.is_regular_file() || bucket.path().extension() != ".bin")
                throw std::runtime_error("expected a regular bucket file");
            const auto id = decimal_id(bucket.path().stem().string());
            if (id >= grid_bricks || id / buckets_per_directory != group_id)
                throw std::runtime_error("bucket ID does not match the grid or directory");
            buckets_.push_back({morton(lower_corner(id)), id});
        }
    }
    std::sort(buckets_.begin(), buckets_.end(),
              [](const Bucket& a, const Bucket& b) { return a.morton < b.morton; });
}

Coord SpoolInput::lower_corner(std::uint64_t id) const {
    const auto xy = std::uint64_t(bricks_.x) * bricks_.y;
    return {unsigned(id % bricks_.x) * brick_side,
            unsigned((id / bricks_.x) % bricks_.y) * brick_side, unsigned(id / xy) * brick_side};
}

bool SpoolInput::intersects(Coord lower, unsigned side) const {
    const auto first = morton(lower);
    const auto span = std::uint64_t(side / brick_side);
    const auto found = std::lower_bound(buckets_.begin(), buckets_.end(), first,
        [](const Bucket& bucket, std::uint64_t key) { return bucket.morton < key; });
    return found != buckets_.end() && found->morton < first + span * span * span;
}

LeafSamples SpoolInput::read_leaf(Coord lo) {
    const auto id = (std::uint64_t(lo.z / brick_side) * bricks_.y + lo.y / brick_side) *
                    bricks_.x + lo.x / brick_side;
    return read_bucket(id, lo);
}

LeafSamples SpoolInput::read_bucket(std::uint64_t id, Coord lo) {
    const auto path = directory_ / std::to_string(id / buckets_per_directory) /
                      (std::to_string(id) + ".bin");
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("could not open bucket: " + path.string());

    LeafSamples leaf;
    std::array<unsigned char, record_bytes * 4096> bytes;
    do {
        file.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
        const auto count = static_cast<std::size_t>(file.gcount());
        if (file.bad() || count % record_bytes)
            throw std::runtime_error("could not read complete records in bucket: " + path.string());
        bytes_read_ += count;
        for (std::size_t offset = 0; offset < count; offset += record_bytes) {
            const auto* record = bytes.data() + offset;
            const auto local = unsigned(record[0]) | (unsigned(record[1]) << 8);
            if (local >= brick_voxels || lo.x + local % brick_side >= size_.x ||
                lo.y + (local / brick_side) % brick_side >= size_.y ||
                lo.z + local / (brick_side * brick_side) >= size_.z)
                throw std::runtime_error("bucket sample lies outside the grid: " + path.string());
            if (leaf.valid[local]) {
                overlapping_samples_ += count_overlap_;
                continue;
            }
            leaf.speed[local] = read_speed(record);
            leaf.valid[local] = 1;
        }
    } while (file);
    if (!file.eof()) throw std::runtime_error("failed to read bucket: " + path.string());
    return leaf;
}

void SpoolInput::find_range(Header& header) {
    float low = std::numeric_limits<float>::infinity();
    float high = -low;
    for (const auto& bucket : buckets_) {
        const auto leaf = read_bucket(bucket.id, lower_corner(bucket.id));
        for (unsigned i = 0; i < brick_voxels; ++i) {
            if (!leaf.valid[i]) continue;
            low = std::min(low, leaf.speed[i]);
            high = std::max(high, leaf.speed[i]);
        }
    }
    if (std::isfinite(low)) {
        header.min_speed = low;
        header.max_speed = high;
    }
    count_overlap_ = false;
}

} // namespace cfd
