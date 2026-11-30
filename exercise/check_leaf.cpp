#include "workflow.hpp"

#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

} // namespace

int main() {
    using namespace cfd::exercise;
    try {
        constexpr auto full = std::numeric_limits<std::uint16_t>::max();
        RawBrick input{};
        expect(!encode_leaf(input, {0, 4}), "an entirely invalid brick has no payload");

        input[0] = {0, true};
        input[1] = {4, true};
        input[2] = {2, true};
        input[brick_voxels - 1] = {4, false};
        const auto brick = encode_leaf(input, {0, 4});
        expect(brick.has_value(), "valid voxels require a brick payload");
        expect((*brick)[0].speed == 0 && (*brick)[0].coverage == full,
               "zero speed can have full coverage");
        expect((*brick)[1].speed == full && (*brick)[1].coverage == full,
               "the upper endpoint uses the full encoding range");
        expect((*brick)[2].speed == 32768 && (*brick)[2].coverage == full,
               "the midpoint is rounded to the nearest code");
        expect((*brick)[brick_voxels - 1].coverage == 0,
               "invalid padding stays transparent even when the speed is nonzero");

        input[0] = {};
        input[2] = {};
        const auto constant = encode_leaf(input, {4, 4});
        expect(constant && (*constant)[1].speed == 0 && (*constant)[1].coverage == full,
               "a constant valid speed uses code zero and full coverage");
        std::cout << "TODO(1) leaf checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
