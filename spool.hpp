#pragma once

#include "volume.hpp"

#include <vector>

namespace cfd {

// Reads spatial buckets produced by prepare.py. Each bucket stores valid
// samples in partition order and is merged independently of the others.
class SpoolInput {
public:
    SpoolInput(const std::filesystem::path& spool, Coord size);
    void find_range(Header& header);
    bool intersects(Coord lower, unsigned side) const;
    LeafSamples read_leaf(Coord lower);
    std::uint64_t bytes_read() const { return bytes_read_; }
    std::uint64_t overlapping_samples() const { return overlapping_samples_; }

private:
    struct Bucket {
        std::uint64_t morton;
        std::uint64_t id;
    };

    Coord lower_corner(std::uint64_t id) const;
    LeafSamples read_bucket(std::uint64_t id, Coord lower);

    std::filesystem::path directory_;
    Coord size_;
    Coord bricks_;
    std::vector<Bucket> buckets_;
    std::uint64_t bytes_read_ = 0;
    std::uint64_t overlapping_samples_ = 0;
    bool count_overlap_ = true;
};

} // namespace cfd
