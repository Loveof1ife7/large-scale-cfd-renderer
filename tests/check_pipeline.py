"""Check sparse merging, coarse coverage, and fine-level resume end to end."""

import argparse
from array import array
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


HEADER = struct.Struct("<8sI3I6fIII2f")
NODE = struct.Struct("<IIHH")
SAMPLE = struct.Struct("<Hf")
VOXEL = struct.Struct("<HH")
BRICK_BYTES = 32**3 * VOXEL.size
SIZE = 35, 33, 40


def run(binary: Path, *arguments) -> str:
    """Call the normal CLI and return its counters on success."""
    return subprocess.check_output([binary, *map(str, arguments)], text=True)


def fixture(directory: Path) -> None:
    """Create sparse and dense versions of a speed field with partial bricks."""
    buckets = directory / "spool" / "leaf" / "0"
    buckets.mkdir(parents=True)
    with (buckets / "0.bin").open("wb") as stream:
        for local, speed in ((0, 0), (0, 99), (1, 10)):
            stream.write(SAMPLE.pack(local, speed))
    (buckets / "7.bin").write_bytes(SAMPLE.pack(7 * 1024 + 2, 12))

    nx, ny, nz = SIZE
    speed = array("f", [0]) * (nx * ny * nz)
    mask = bytearray(len(speed))
    for i, value in ((0, 0), (1, 10), (len(speed) - 1, 12)):
        speed[i] = value
        mask[i] = 1
    (directory / "speed.raw").write_bytes(speed.tobytes())
    (directory / "mask.raw").write_bytes(mask)


def check_bricks(directory: Path, cpu: Path) -> Path:
    """Check first-valid merging, zero velocity, and coarse coverage."""
    tree = directory / "tree"
    dense_tree = directory / "dense-tree"
    counters = run(cpu, "build-spool", directory / "spool", *SIZE, tree, 1, 1, 1, 0, 0, 0)
    run(cpu, "build", directory / "speed.raw", directory / "mask.raw", *SIZE, dense_tree)
    assert "overlapping_samples=1" in counters

    nodes = (tree / "index.bin").read_bytes()
    bricks = (tree / "bricks.bin").read_bytes()
    assert nodes == (dense_tree / "index.bin").read_bytes()
    assert bricks == (dense_tree / "bricks.bin").read_bytes()
    assert HEADER.unpack_from(nodes)[-2:] == (0, 12)
    children, root_brick, _, _ = NODE.unpack_from(nodes, HEADER.size)
    _, first_brick, _, _ = NODE.unpack_from(nodes, HEADER.size + children * NODE.size)
    assert VOXEL.unpack_from(bricks, first_brick * BRICK_BYTES) == (0, 65535)
    assert VOXEL.unpack_from(bricks, root_brick * BRICK_BYTES) == (27307, 16384)
    return tree


def pixels(image: Path) -> bytes:
    """Strip a P6 header and return its RGB bytes."""
    magic, shape, maximum, rgb = image.read_bytes().split(b"\n", 3)
    assert magic == b"P6" and shape == b"96 80" and maximum == b"255"
    assert len(rgb) == 96 * 80 * 3
    return rgb


def check_render(directory: Path, cpu: Path, gpu: Path | None, tree: Path) -> None:
    """Compare the density field against the tree under two cache budgets."""
    dense = directory / "dense.ppm"
    image = directory / "tree.ppm"
    run(cpu, "render", tree, dense, 96, 80, 1, 1, "--dense",
        directory / "speed.raw", directory / "mask.raw")
    result = run(cpu, "render", tree, image, 96, 80, 1, 1)
    assert "unfinished_rays=0" in result and "rounds=1 " not in result
    expected = pixels(image)
    reference = pixels(dense)
    assert len(set(expected)) > 1
    assert max(abs(a - b) for a, b in zip(reference, expected, strict=True)) <= 1

    if gpu is not None:
        for slots in (1, 8):
            result = run(gpu, "render", tree, image, 96, 80, 1, slots, "--gpu")
            assert "backend=cuda" in result and "unfinished_rays=0" in result
            assert pixels(image) == expected


def main() -> None:
    """Run the CPU regression checks and optionally verify the CUDA route."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpu", type=Path, required=True)
    parser.add_argument("--gpu", type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(prefix="cfd-render-check-") as temporary:
        directory = Path(temporary)
        fixture(directory)
        tree = check_bricks(directory, args.cpu)
        check_render(directory, args.cpu, args.gpu, tree)
    print(f"pipeline checks passed (CUDA {'included' if args.gpu else 'omitted'})")


if __name__ == "__main__":
    main()
