#include "volume.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace {

int positive_integer(std::string_view text) {
    int value = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value <= 0)
        throw std::runtime_error("expected a positive integer");
    return value;
}

float real(const char* text) {
    char* end = nullptr;
    const float value = std::strtof(text, &end);
    if (end == text || *end || !std::isfinite(value))
        throw std::runtime_error("expected a finite number");
    return value;
}

float positive_real(const char* text) {
    const float value = real(text);
    if (value <= 0) throw std::runtime_error("expected a positive number");
    return value;
}

cfd::Vec3 vector(char** values) { return {real(values[0]), real(values[1]), real(values[2])}; }

unsigned positive_size(const char* text) { return static_cast<unsigned>(positive_integer(text)); }

void build(int argc, char** argv) {
    if (argc != 8 && argc != 11 && argc != 14)
        throw std::runtime_error("build expects RAW MASK NX NY NZ DATASET [SX SY SZ [OX OY OZ]]");
    cfd::Grid grid{{positive_size(argv[4]), positive_size(argv[5]), positive_size(argv[6])}};
    if (argc >= 11) {
        grid.spacing = vector(argv + 8);
        if (!(grid.spacing.x > 0 && grid.spacing.y > 0 && grid.spacing.z > 0))
            throw std::runtime_error("voxel spacing must be positive");
    }
    if (argc == 14)
        grid.origin = vector(argv + 11);
    cfd::build(argv[2], argv[3], grid, argv[7]);
}

void build_spool(int argc, char** argv) {
    if (argc != 13)
        throw std::runtime_error("build-spool expects SPOOL NX NY NZ DATASET SX SY SZ OX OY OZ");
    cfd::Grid grid{{positive_size(argv[3]), positive_size(argv[4]), positive_size(argv[5])},
                  {positive_real(argv[7]), positive_real(argv[8]), positive_real(argv[9])}, vector(argv + 10)};
    cfd::build_spool(argv[2], grid, argv[6]);
}

void prepare(int argc, char** argv) {
#if defined(__linux__)
    namespace fs = std::filesystem;
    const auto builder = fs::canonical("/proc/self/exe");
    const char* script = std::getenv("CFD_PREPARE_SCRIPT");
    const auto script_path = script ? fs::path(script) : builder.parent_path().parent_path() / "prepare.py";
    if (!fs::is_regular_file(script_path))
        throw std::runtime_error("cannot locate prepare.py; set CFD_PREPARE_SCRIPT to its path");
    const char* python = std::getenv("CFD_PYTHON");
    std::vector<std::string> arguments{python ? python : "python3", script_path.string(),
                                       "--builder", builder.string()};
    for (int i = 2; i < argc; ++i) arguments.emplace_back(argv[i]);
    std::vector<char*> command;
    for (auto& argument : arguments) command.push_back(argument.data());
    command.push_back(nullptr);
    execvp(command.front(), command.data());
    throw std::runtime_error("cannot run the Python interpreter; set CFD_PYTHON to an interpreter with VTK and NumPy");
#else
    (void)argc;
    (void)argv;
    throw std::runtime_error("run prepare.py with an interpreter with VTK and NumPy and pass --builder");
#endif
}

void render(int argc, char** argv) {
    if (argc < 8)
        throw std::runtime_error("render expects DATASET OUT.ppm WIDTH HEIGHT RAM_PAGES BRICK_SLOTS [LEVEL [DX DY DZ]] [OPTIONS]");
    cfd::RenderOptions options{};
    options.width = positive_size(argv[4]);
    options.height = positive_size(argv[5]);
    options.ram_pages = positive_size(argv[6]);
    options.brick_slots = positive_size(argv[7]);
    int i = 8;
    const auto is_flag = [argv, argc](int j) { return j < argc && std::string_view(argv[j]).substr(0, 2) == "--"; };
    if (i < argc && !is_flag(i)) {
        const std::string_view level = argv[i++];
        if (level == "0") options.level = 0;
        else if (level != "-1") options.level = positive_integer(level);
    }
    if (i < argc && !is_flag(i)) {
        if (i + 3 > argc) throw std::runtime_error("camera direction requires DX DY DZ");
        options.direction = vector(argv + i);
        i += 3;
    }
    while (i < argc) {
        const std::string_view flag = argv[i++];
        if (flag == "--gpu") {
            options.gpu = true;
        } else if (flag == "--step" && i < argc) {
            options.step = positive_real(argv[i++]);
        } else if (flag == "--opacity-reference-step" && i < argc) {
            options.reference_step = positive_real(argv[i++]);
        } else if (flag == "--opacity-stop" && i < argc) {
            options.opacity_stop = positive_real(argv[i++]);
            if (options.opacity_stop > 1) throw std::runtime_error("opacity stop must be at most one");
        } else if (flag == "--transfer" && i < argc) {
            options.transfer = argv[i++];
        } else if (flag == "--page-bricks" && i < argc) {
            options.page_bricks = positive_size(argv[i++]);
            if (options.page_bricks > 1024) throw std::runtime_error("a disk page can contain at most 1024 bricks");
        } else if (flag == "--dense" && i + 1 < argc) {
            options.dense_speed = argv[i++];
            options.dense_mask = argv[i++];
        } else if (flag == "--request-order" && i < argc) {
            const std::string_view order = argv[i++];
            if (order != "direct" && order != "page")
                throw std::runtime_error("request order must be page or direct");
            options.group_by_page = order == "page";
        } else {
            throw std::runtime_error("unrecognized or incomplete render option: " + std::string(flag));
        }
    }
    cfd::render(argv[2], argv[3], options);
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::string_view action = argc >= 2 ? argv[1] : "";
        if (action == "build")
            build(argc, argv);
        else if (action == "prepare")
            prepare(argc, argv);
        else if (action == "build-spool")
            build_spool(argc, argv);
        else if (action == "render")
            render(argc, argv);
        else {
            std::cerr << "Usage:\n"
                      << "  cfd-render prepare CASE DATASET --spacing SX SY SZ [OPTIONS]\n"
                      << "  cfd-render build RAW MASK|- NX NY NZ DATASET [SX SY SZ [OX OY OZ]]\n"
                      << "  cfd-render render DATASET OUT.ppm WIDTH HEIGHT RAM_PAGES BRICK_SLOTS [LEVEL [DX DY DZ]]\n"
                      << "    [--gpu] [--step DISTANCE] [--request-order page|direct] [--page-bricks COUNT] [--dense RAW MASK|-]\n"
                      << "    [--transfer FILE] [--opacity-reference-step DISTANCE] [--opacity-stop FRACTION]\n";
            return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << "cfd-render: " << e.what() << '\n';
        return 1;
    }
}
