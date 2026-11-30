#include "modules/core/io/vvdvolumereader.h"
#include "modules/core/io/vvodformat.h"
#include "voreen/core/datastructures/octree/octreebrickpoolmanagerdisk.h"
#include "voreen/core/datastructures/volume/volumebase.h"
#include "voreen/core/datastructures/volume/volumedisk.h"
#include "voreen/core/io/serialization/xmlserializer.h"
#include "voreen/core/voreenapplication.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {

namespace fs = std::filesystem;
constexpr unsigned brick_side = 32;
constexpr std::size_t mib = 1024 * 1024;

unsigned positive_integer(std::string_view text) {
    unsigned value = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value == 0)
        throw std::runtime_error("PAGE_MIB, CACHE_MIB and THREADS must be positive integers");
    return value;
}

class OctreeArchive : public voreen::VvodStorageObject {
public:
    OctreeArchive(voreen::VolumeOctree& octree, const voreen::VolumeBase& volume) {
        volumeOctree_ = &octree;
        for (const auto& key : volume.getMetaDataKeys()) {
            if (const auto* value = volume.getMetaData(key))
                metaData_.addMetaData(key, value->clone());
        }
    }
};

void build_octree(const fs::path& input, const fs::path& dataset, unsigned page_mib,
                  unsigned cache_mib, unsigned threads) {
    if (cache_mib / page_mib < 2)
        throw std::runtime_error("CACHE_MIB must fit at least two pages");

    voreen::VvdVolumeReader vvd_reader;
    auto& reader = static_cast<voreen::VolumeReader&>(vvd_reader);
    const std::unique_ptr<voreen::VolumeBase> volume(
        reader.read(voreen::VolumeURL(fs::absolute(input).u8string())));
    if (!volume || volume->getFormat() != "uint16" ||
        !volume->hasRepresentation<voreen::VolumeDiskRaw>())
        throw std::runtime_error("expected a single uint16 VVD with disk-backed RAW data");

    const auto size = volume->getDimensions();
    if (!tgt::hand(tgt::greaterThan(size, tgt::svec3::one)) ||
        tgt::max(size) <= brick_side / 2)
        throw std::runtime_error("grid dimensions must exceed 1 and fit a 32-cubed brick after padding");

    if (!fs::create_directory(dataset))
        throw std::runtime_error("output requires a new dataset directory");
    const auto pool_path = dataset / "brickBuffer";
    fs::create_directory(pool_path);

    voreen::VolumeOctree octree(volume.get(), brick_side, 0.f, voreen::VolumeOctree::MEAN,
        new voreen::OctreeBrickPoolManagerDisk(page_mib * mib, cache_mib * mib,
                                                pool_path.u8string(), "buffer_"), threads);
    if (!octree.getNumBricks())
        throw std::runtime_error("volume was entirely homogeneous and produced no brick pages");

    const auto archive_path = dataset / "volume.vvod";
    const auto pending_path = dataset / "volume.vvod.tmp";
    const OctreeArchive archive(octree, *volume);
    voreen::XmlSerializer serializer(archive_path.u8string());
    serializer.serialize("OctreeVolume", archive);
    std::ofstream output(pending_path);
    serializer.write(output);
    output.close();
    if (!output)
        throw std::runtime_error("could not write the octree archive");
    fs::rename(pending_path, archive_path);

    std::cout << "dataset=" << archive_path.u8string()
              << " nodes=" << octree.getNumNodes()
              << " bricks=" << octree.getNumBricks()
              << " pool_bytes=" << octree.getBrickPoolMemoryAllocated() << '\n';
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 6) {
        std::cerr << "usage: cfd-build-octree INPUT.vvd NEW_DATASET_DIR PAGE_MIB CACHE_MIB THREADS\n";
        return 2;
    }

    voreen::VoreenApplication app("cfd-build-octree", "CFD Octree Builder",
        "Build a persistent disk-backed Voreen octree", 1, argv,
        voreen::VoreenApplication::APP_NONE);
    int status = 0;
    try {
        app.initialize();
        build_octree(fs::u8path(argv[1]), fs::absolute(fs::u8path(argv[2])),
                     positive_integer(argv[3]), positive_integer(argv[4]), positive_integer(argv[5]));
    } catch (const std::exception& error) {
        std::cerr << "cfd-build-octree: " << error.what() << '\n';
        status = 1;
    }
    if (app.isInitialized()) app.deinitialize();
    return status;
}
