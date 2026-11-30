#include "volume.hpp"
#include "spool.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace cfd {
namespace {

using Brick = std::array<Voxel, brick_voxels>;
namespace fs = std::filesystem;

std::uint64_t linear(Coord p, Coord size) {
    return (std::uint64_t(p.z) * size.y + p.y) * size.x + p.x;
}

std::size_t local_index(unsigned x, unsigned y, unsigned z) {
    return (z * brick_side + y) * brick_side + x;
}

class RawInput {
public:
    RawInput(const fs::path& speed, const fs::path& mask, Coord size)
        : size_(size), speed_(speed, std::ios::binary) {
        const auto voxels = std::uint64_t(size.x) * size.y * size.z;
        if (!speed_ || fs::file_size(speed) != voxels * sizeof(float))
            throw std::runtime_error("speed RAW size does not match grid dimensions");
        if (mask != "-") {
            mask_.open(mask, std::ios::binary);
            if (!mask_ || fs::file_size(mask) != voxels)
                throw std::runtime_error("coverage RAW size does not match grid dimensions");
        }
    }

    void read(std::uint64_t offset, std::size_t count, float* speed, std::uint8_t* valid) {
        speed_.seekg(offset * sizeof(float));
        speed_.read(reinterpret_cast<char*>(speed), count * sizeof(float));
        if (!speed_)
            throw std::runtime_error("short read in speed RAW");
        if (mask_.is_open()) {
            mask_.seekg(offset);
            mask_.read(reinterpret_cast<char*>(valid), count);
            if (!mask_)
                throw std::runtime_error("short read in coverage RAW");
        } else {
            std::fill_n(valid, count, 255);
        }
        bytes_read_ += count * (sizeof(float) + mask_.is_open());
    }

    void find_range(Header& header) {
        constexpr std::size_t batch = 1u << 18;
        std::vector<float> speed(batch);
        std::vector<std::uint8_t> valid(batch);
        float low = std::numeric_limits<float>::infinity();
        float high = -low;
        const auto size = std::uint64_t(size_.x) * size_.y * size_.z;
        for (std::uint64_t start = 0; start < size; start += batch) {
            const auto count = std::min<std::uint64_t>(batch, size - start);
            read(start, count, speed.data(), valid.data());
            for (std::size_t i = 0; i < count; ++i) {
                if (!valid[i]) continue;
                if (!std::isfinite(speed[i]))
                    throw std::runtime_error("valid input contains a non-finite value");
                low = std::min(low, speed[i]);
                high = std::max(high, speed[i]);
            }
        }
        if (std::isfinite(low)) {
            header.min_speed = low;
            header.max_speed = high;
        }
    }

    std::uint64_t bytes_read() const { return bytes_read_; }
    std::uint64_t overlapping_samples() const { return 0; }

    bool intersects(Coord lo, unsigned) const {
        return lo.x < size_.x && lo.y < size_.y && lo.z < size_.z;
    }

    LeafSamples read_leaf(Coord lo) {
        LeafSamples leaf;
        const auto nx = std::min(brick_side, size_.x - lo.x);
        const auto ny = std::min(brick_side, size_.y - lo.y);
        const auto nz = std::min(brick_side, size_.z - lo.z);
        for (unsigned z = 0; z < nz; ++z) {
            for (unsigned y = 0; y < ny; ++y) {
                const auto offset = local_index(0, y, z);
                read(linear({lo.x, lo.y + y, lo.z + z}, size_), nx,
                     leaf.speed.data() + offset, leaf.valid.data() + offset);
            }
        }
        return leaf;
    }

private:
    Coord size_;
    std::ifstream speed_, mask_;
    std::uint64_t bytes_read_ = 0;
};

template<class Input>
class Builder {
public:
    Builder(Input& input, Header& header, const fs::path& output)
        : input_(input), header_(header),
          bricks_(output / "bricks.bin", std::ios::in | std::ios::out |
                  std::ios::trunc | std::ios::binary) {
        if (!bricks_)
            throw std::runtime_error("cannot create bricks.bin");
    }

    void run(const fs::path& output) {
        build_node(0, {0, 0, 0}, header_.root_side);
        header_.nodes = nodes_.size();
        bricks_.close();
        if (!bricks_)
            throw std::runtime_error("could not close bricks.bin");

        std::ofstream index(output / "index.tmp", std::ios::binary);
        index.write(reinterpret_cast<const char*>(&header_), sizeof(header_));
        index.write(reinterpret_cast<const char*>(nodes_.data()), nodes_.size() * sizeof(Node));
        index.close();
        if (!index)
            throw std::runtime_error("could not write tree index");
        fs::rename(output / "index.tmp", output / "index.bin");
        std::cout << "nodes=" << header_.nodes << " bricks=" << header_.bricks
                  << " input_bytes_read=" << input_.bytes_read()
                  << " overlapping_samples=" << input_.overlapping_samples()
                  << " parent_bytes_read=" << parent_bytes_
                  << " brick_bytes_written=" << std::uint64_t(header_.bricks) * sizeof(Brick)
                  << " speed_range=[" << header_.min_speed << "," << header_.max_speed << "]\n";
    }

private:
    void build_node(std::uint32_t index, Coord lo, unsigned side) {
        if (!input_.intersects(lo, side)) return;
        if (side == brick_side) {
            nodes_[index] = build_leaf(lo);
            return;
        }
        if (nodes_.size() > none - 8)
            throw std::runtime_error("tree has too many nodes for 32-bit indices");
        const auto first = static_cast<std::uint32_t>(nodes_.size());
        nodes_.resize(nodes_.size() + 8);
        const auto half = side / 2;
        for (unsigned child = 0; child < 8; ++child)
            build_node(first + child, {lo.x + (child & 1) * half,
                       lo.y + ((child >> 1) & 1) * half, lo.z + (child >> 2) * half}, half);

        const auto parent = build_parent(first);
        if (parent.brick != none)
            nodes_[index] = parent;
        else
            nodes_.resize(first);
    }

    Node build_leaf(Coord lo) {
        const auto input = input_.read_leaf(lo);
        Brick brick{};
        const double range = double(header_.max_speed) - header_.min_speed;
        Node node{none, none, 65535, 0};
        bool occupied = false;
        for (unsigned i = 0; i < brick_voxels; ++i) {
            if (!input.valid[i]) continue;
            const double value = range > 0 ? (input.speed[i] - double(header_.min_speed)) / range : 0;
            const auto code = std::uint16_t(std::lround(std::clamp(value, 0.0, 1.0) * 65535));
            brick[i] = {code, 65535};
            node.min_speed = std::min(node.min_speed, code);
            node.max_speed = std::max(node.max_speed, code);
            occupied = true;
        }
        if (!occupied) return {};
        node.brick = append(brick);
        return node;
    }

    Node build_parent(std::uint32_t first) {
        Brick parent{}, child{};
        Node node{first, none, 65535, 0};
        bool occupied = false;
        for (unsigned octant = 0; octant < 8; ++octant) {
            const auto child_node = nodes_[first + octant];
            if (child_node.brick == none) continue;
            occupied = true;
            node.min_speed = std::min(node.min_speed, child_node.min_speed);
            node.max_speed = std::max(node.max_speed, child_node.max_speed);
            bricks_.seekg(std::uint64_t(child_node.brick) * sizeof(Brick));
            bricks_.read(reinterpret_cast<char*>(child.data()), sizeof(Brick));
            if (!bricks_)
                throw std::runtime_error("could not read child brick");
            parent_bytes_ += sizeof(Brick);
            const auto bx = (octant & 1) * (brick_side / 2);
            const auto by = ((octant >> 1) & 1) * (brick_side / 2);
            const auto bz = (octant >> 2) * (brick_side / 2);
            for (unsigned z = 0; z < brick_side; z += 2) {
                for (unsigned y = 0; y < brick_side; y += 2) {
                    for (unsigned x = 0; x < brick_side; x += 2) {
                        unsigned coverage = 0;
                        std::uint64_t sum = 0;
                        for (unsigned i = 0; i < 8; ++i) {
                            const auto v = child[local_index(x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2))];
                            coverage += v.coverage;
                            sum += std::uint64_t(v.speed) * v.coverage;
                        }
                        if (coverage)
                            parent[local_index(bx + x/2, by + y/2, bz + z/2)] = {
                                static_cast<std::uint16_t>((sum + coverage/2) / coverage),
                                static_cast<std::uint16_t>(std::max(1u, (coverage + 4) / 8))
                            };
                    }
                }
            }
        }
        if (!occupied) return {};
        node.brick = append(parent);
        return node;
    }

    std::uint32_t append(const Brick& brick) {
        if (header_.bricks == none)
            throw std::runtime_error("brick pool exceeds 32-bit indices");
        bricks_.seekp(std::uint64_t(header_.bricks) * sizeof(Brick));
        bricks_.write(reinterpret_cast<const char*>(brick.data()), sizeof(Brick));
        if (!bricks_)
            throw std::runtime_error("could not write brick");
        return header_.bricks++;
    }

    Input& input_;
    Header& header_;
    std::fstream bricks_;
    std::vector<Node> nodes_{1};
    std::uint64_t parent_bytes_ = 0;
};

Header make_header(Grid grid, const fs::path& output) {
    const auto max_dim = std::max({grid.size.x, grid.size.y, grid.size.z});
    if (!grid.size.x || !grid.size.y || !grid.size.z || max_dim > (1u << 20))
        throw std::runtime_error("grid dimensions must be between 1 and 1048576");
    if (fs::exists(output))
        throw std::runtime_error("output dataset already exists");
    Header header;
    header.grid = grid;
    header.root_side = brick_side;
    while (header.root_side < max_dim) header.root_side *= 2;
    return header;
}

template<class Input>
void write_dataset(Input& input, Header& header, const fs::path& output) {
    input.find_range(header);
    if (!fs::create_directory(output))
        throw std::runtime_error("cannot create output dataset");
    Builder(input, header, output).run(output);
}

} // namespace

void build(const fs::path& speed, const fs::path& mask, Grid grid, const fs::path& output) {
    auto header = make_header(grid, output);
    RawInput input(speed, mask, grid.size);
    write_dataset(input, header, output);
}

void build_spool(const fs::path& spool, Grid grid, const fs::path& output) {
    auto header = make_header(grid, output);
    SpoolInput input(spool, grid.size);
    write_dataset(input, header, output);
}

} // namespace cfd
