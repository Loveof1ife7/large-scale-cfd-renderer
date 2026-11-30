"""Sample OpenFOAM cell velocities into the standalone renderer's octree."""

import argparse
from dataclasses import dataclass
from itertools import chain, product
import math
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic
from typing import Iterator

import numpy as np
from vtkmodules.util.numpy_support import numpy_to_vtk, vtk_to_numpy
from vtkmodules.vtkCommonCore import vtkPoints
from vtkmodules.vtkCommonDataModel import (
    vtkCellLocatorStrategy,
    vtkPolyData,
    vtkStaticCellLocator,
    vtkUnstructuredGrid,
)
from vtkmodules.vtkFiltersCore import vtkProbeFilter
from vtkmodules.vtkIOGeometry import vtkOpenFOAMReader


BRICK_SIDE = 32
BUCKET_DIRECTORY_SIZE = 1024
RECORD = np.dtype([("index", "<u2"), ("speed", "<f4")])
MAX_AXIS = 1 << 20
Int3 = tuple[int, int, int]
Float3 = tuple[float, float, float]


@dataclass(frozen=True)
class Grid:
    """Regular lattice using the physical coordinate of its first center."""

    dimensions: Int3
    spacing: Float3
    origin: Float3


def select_partitions(case: Path, ranks: list[int] | None) -> list[Path]:
    """Return the numeric processing order used for overlapping samples."""
    for directory in (case, case / "raw"):
        if directory.is_dir():
            found = {
                int(path.name[9:]): path
                for path in directory.iterdir()
                if re.fullmatch(r"processor[0-9]+", path.name) and path.is_dir()
            }
            if found:
                break
    else:
        raise ValueError(f"no processor directories under {case}")

    selected = sorted(set(ranks)) if ranks is not None else sorted(found)
    absent = [rank for rank in selected if rank not in found]
    if absent:
        raise ValueError(f"missing processor directories for ranks {absent}")
    return [found[rank] for rank in selected]


def read_partition(partition: Path, time: str, scratch: Path,
                   velocity: bool) -> vtkUnstructuredGrid:
    """Load the internal mesh and optionally the cell field U for one rank."""
    local = scratch / partition.name
    if not local.exists():
        time_directory = partition / time
        if not any((time_directory / f).is_file() for f in ("U", "U.gz")):
            raise ValueError(f"missing {time_directory}/U or U.gz")
        local.mkdir()
        for name in ("constant", time):
            (local / name).symlink_to(partition / name, target_is_directory=True)

    marker = local / "case.foam"
    marker.touch(exist_ok=True)
    reader = vtkOpenFOAMReader()
    reader.SetFileName(str(marker))
    reader.SetCreateCellToPoint(False)
    reader.UpdateInformation()
    reader.DisableAllCellArrays()
    if velocity:
        reader.SetCellArrayStatus("U", 1)
    reader.DisableAllPatchArrays()
    reader.SetPatchArrayStatus("internalMesh", 1)
    reader.UpdateTimeStep(float(time))
    mesh = vtkUnstructuredGrid.SafeDownCast(reader.GetOutput().GetBlock(0))
    if mesh is None or not mesh.GetNumberOfCells():
        raise ValueError(f"missing internal mesh in {partition}/{time}")
    if velocity:
        field = mesh.GetCellData().GetArray("U")
        if (field is None or field.GetNumberOfComponents() != 3 or
                field.GetNumberOfTuples() != mesh.GetNumberOfCells()):
            raise ValueError(f"missing or incompatible cell U in {partition}/{time}")
    return mesh


def lattice_bounds(bounds: tuple[float, ...], spacing: Float3,
                   origin: Float3) -> tuple[Int3, Int3]:
    """Return inclusive-lower and exclusive-upper center indices for a box."""
    lower = tuple(
        math.ceil(math.nextafter((bounds[2*i] - origin[i]) / spacing[i], -math.inf))
        for i in range(3)
    )
    upper = tuple(
        math.floor(math.nextafter((bounds[2*i+1] - origin[i]) / spacing[i], math.inf)) + 1
        for i in range(3)
    )
    return lower, upper


def derive_grid(partitions: list[Path], time: str, spacing: Float3,
                scratch: Path) -> Grid:
    """Scan mesh bounds with constant partition memory to find a common grid."""
    limits = [math.inf, -math.inf] * 3
    for count, partition in enumerate(partitions, 1):
        bounds = read_partition(partition, time, scratch, velocity=False).GetBounds()
        for axis in range(3):
            limits[2*axis] = min(limits[2*axis], bounds[2*axis])
            limits[2*axis+1] = max(limits[2*axis+1], bounds[2*axis+1])
        if count % 32 == 0 or count == len(partitions):
            print(f"scanned_bounds={count}/{len(partitions)}", flush=True)

    anchor = tuple(step / 2 for step in spacing)
    lower, upper = lattice_bounds(limits, spacing, anchor)
    dimensions = tuple(hi - lo for lo, hi in zip(lower, upper))
    origin = tuple(center + index * step
                   for center, index, step in zip(anchor, lower, spacing))
    return Grid(dimensions, spacing, origin)


def tiles(lower: Int3, upper: Int3, budget: int) -> Iterator[tuple[Int3, Int3]]:
    """Cover a half-open lattice box with tiles of at most budget points."""
    extent = tuple(last - first for first, last in zip(lower, upper))
    if min(extent) <= 0:
        return
    nx = min(extent[0], budget)
    ny = min(extent[1], budget // nx)
    nz = min(extent[2], budget // (nx * ny))
    for z, y, x in product(range(lower[2], upper[2], nz),
                           range(lower[1], upper[1], ny),
                           range(lower[0], upper[0], nx)):
        yield (x, y, z), (min(nx, upper[0] - x), min(ny, upper[1] - y),
                          min(nz, upper[2] - z))


def sample_tile(probe: vtkProbeFilter, grid: Grid, first: Int3,
                size: Int3) -> tuple[np.ndarray, np.ndarray]:
    """Return the X-fastest local indices and speeds of valid tile centers."""
    coords = [origin + (start + np.arange(count)) * step
              for origin, start, count, step in
              zip(grid.origin, first, size, grid.spacing)]
    centers = np.empty((*size[::-1], 3), dtype=np.float64)
    centers[..., 0] = coords[0]
    centers[..., 1] = coords[1][:, None]
    centers[..., 2] = coords[2][:, None, None]
    points = vtkPoints()
    points.SetData(numpy_to_vtk(centers.reshape(-1, 3), deep=False))
    lattice = vtkPolyData()
    lattice.SetPoints(points)
    probe.SetInputData(lattice)
    probe.Update()
    data = probe.GetOutput().GetPointData()
    field = data.GetArray("U")
    mask = data.GetArray("vtkValidPointMask")
    if field is None or mask is None:
        raise ValueError("VTK returned no velocity or validity array for a probe tile")
    velocity = vtk_to_numpy(field).astype(np.float32, copy=False)
    occupied = vtk_to_numpy(mask)
    ids = np.flatnonzero((occupied != 0) & np.isfinite(velocity).all(axis=1))
    speed = np.linalg.norm(velocity[ids], axis=1)
    if not np.isfinite(speed).all():
        raise ValueError("a sampled speed overflows float32")
    return ids, speed


class BrickSpool:
    """Append packed sparse records grouped by their destination brick."""

    def __init__(self, directory: Path, grid: Grid) -> None:
        self.directory = directory / "leaf"
        self.directory.mkdir()
        self.bricks_x, self.bricks_y = (
            (length + BRICK_SIDE - 1) // BRICK_SIDE for length in grid.dimensions[:2]
        )
        self.records = 0

    def write(self, first: Int3, size: Int3, ids: np.ndarray,
              speed: np.ndarray) -> None:
        """Write one tile with X-fastest brick and within-brick indices."""
        if not ids.size:
            return
        x = ids % size[0] + first[0]
        y = (ids // size[0]) % size[1] + first[1]
        z = ids // (size[0] * size[1]) + first[2]
        bx, ix = np.divmod(x, BRICK_SIDE)
        by, iy = np.divmod(y, BRICK_SIDE)
        bz, iz = np.divmod(z, BRICK_SIDE)
        brick_ids = (bz * self.bricks_y + by) * self.bricks_x + bx

        order = np.argsort(brick_ids, kind="stable")
        sorted_ids = brick_ids[order]
        records = np.empty(len(order), dtype=RECORD)
        records["index"] = ((iz * BRICK_SIDE + iy) * BRICK_SIDE + ix)[order]
        records["speed"] = speed[order]
        ends = np.flatnonzero(sorted_ids[1:] != sorted_ids[:-1]) + 1
        start = 0
        previous_directory = None
        for end in chain(ends, (len(records),)):
            brick_id = int(sorted_ids[start])
            directory = self.directory / str(brick_id // BUCKET_DIRECTORY_SIZE)
            if directory != previous_directory:
                directory.mkdir(exist_ok=True)
                previous_directory = directory
            with (directory / f"{brick_id}.bin").open("ab") as output:
                output.write(records[start:end].tobytes())
            start = end

        self.records += len(records)


def sample_partition(partition: Path, time: str, scratch: Path, grid: Grid,
                     tile_voxels: int, spool: BrickSpool) -> tuple[int, int]:
    """Probe a rank's box in bounded tiles and spool its valid samples."""
    mesh = read_partition(partition, time, scratch, velocity=True)
    lower, upper = lattice_bounds(mesh.GetBounds(), grid.spacing, grid.origin)
    lower = tuple(max(0, index) for index in lower)
    upper = tuple(min(length, index) for length, index in
                  zip(grid.dimensions, upper))
    if any(first >= last for first, last in zip(lower, upper)):
        return mesh.GetNumberOfCells(), 0

    # A static locator is shared by all probe tiles of this partition.
    locator = vtkStaticCellLocator()
    locator.SetDataSet(mesh)
    mesh.SetCellLocator(locator)
    locator.BuildLocator()
    probe = vtkProbeFilter()
    probe.SetSourceData(mesh)
    if hasattr(probe, "SetCellLocator"):
        probe.SetCellLocator(locator)
    else:
        strategy = vtkCellLocatorStrategy()
        strategy.SetCellLocator(locator)
        probe.SetFindCellStrategy(strategy)
    records_before = spool.records
    for first, size in tiles(lower, upper, tile_voxels):
        ids, speed = sample_tile(probe, grid, first, size)
        spool.write(first, size, ids, speed)
    return mesh.GetNumberOfCells(), spool.records - records_before


def prepare(args: argparse.Namespace) -> None:
    """Convert a case through a temporary sparse spool and invoke the builder."""
    partitions = select_partitions(args.case.resolve(), args.partitions)
    dataset = args.dataset.resolve()
    if dataset.exists():
        raise ValueError(f"output dataset already exists: {dataset}")
    if not dataset.parent.is_dir():
        raise ValueError(f"output parent does not exist: {dataset.parent}")
    builder = args.builder.resolve()
    if not builder.is_file() or not os.access(builder, os.X_OK):
        raise ValueError(f"octree builder is missing or not executable: {builder}")

    start = monotonic()
    with TemporaryDirectory(prefix="cfd-prepare-", dir=args.scratch or dataset.parent) as tmp:
        directory = Path(tmp).resolve()
        cases = directory / "cases"
        cases.mkdir()
        spacing = tuple(args.spacing)
        grid = (derive_grid(partitions, args.time, spacing, cases)
                if args.dimensions is None else
                Grid(tuple(args.dimensions), spacing, tuple(args.origin)))
        if not all(0 < dim <= MAX_AXIS for dim in grid.dimensions):
            raise ValueError(f"grid dimensions must be in [1, {MAX_AXIS}]: {grid.dimensions}")

        spool = BrickSpool(directory, grid)
        source_cells = 0
        for partition in partitions:
            cells, count = sample_partition(
                partition, args.time, cases, grid, args.tile_voxels, spool)
            source_cells += cells
            print(f"{partition.name} cells={cells} records={count}", flush=True)

        sampling_time = monotonic() - start
        geometry = (*grid.dimensions, *grid.spacing, *grid.origin)
        print(f"grid={grid.dimensions} origin={grid.origin} spacing={grid.spacing}", flush=True)
        command = [str(builder), "build-spool", str(directory),
                   *(str(v) for v in geometry[:3]), str(dataset),
                   *(str(v) for v in geometry[3:])]
        subprocess.run(command, check=True)
        print(f"prepared_cells={source_cells} partitions={len(partitions)} "
              f"spool_records={spool.records} spool_bytes={spool.records * RECORD.itemsize} "
              f"sampling_seconds={sampling_time:.3f} "
              f"total_seconds={monotonic() - start:.3f}", flush=True)


def main() -> int:
    """Parse the prepare CLI and propagate input or builder failures."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case", type=Path, help="OpenFOAM case or its raw directory")
    parser.add_argument("dataset", type=Path, help="new output directory for the octree")
    parser.add_argument("--time", default="56.5", help="time directory name (default 56.5)")
    parser.add_argument("--spacing", type=float, nargs=3, required=True,
                        metavar=("SX", "SY", "SZ"), help="positive spacing in meters")
    parser.add_argument("--dimensions", type=int, nargs=3, metavar=("NX", "NY", "NZ"),
                        help="explicit dimensions, paired with --origin")
    parser.add_argument("--origin", type=float, nargs=3, metavar=("OX", "OY", "OZ"),
                        help="explicit first voxel center, paired with --dimensions")
    parser.add_argument("--partitions", type=int, nargs="+", metavar="RANK",
                        help="partition ranks to sample (default all found ranks)")
    parser.add_argument("--tile-voxels", type=int, default=1 << 20,
                        help="maximum probe points per tile (default 1048576)")
    parser.add_argument("--scratch", type=Path,
                        help="spool parent directory (default output parent)")
    parser.add_argument("--builder", type=Path,
                        default=Path(__file__).resolve().parent / "build" / "cfd-render",
                        help="path to the cfd-render executable")
    args = parser.parse_args()
    try:
        if not math.isfinite(float(args.time)) or not re.fullmatch(
                r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?", args.time):
            raise ValueError("--time must be the numeric name of an OpenFOAM time directory")
        if not all(math.isfinite(step) and step > 0 for step in args.spacing):
            raise ValueError("--spacing values must be finite and positive")
        if (args.dimensions is None) != (args.origin is None):
            raise ValueError("--dimensions and --origin must be provided together")
        if args.origin is not None and not all(map(math.isfinite, args.origin)):
            raise ValueError("--origin values must be finite")
        if args.tile_voxels <= 0:
            raise ValueError("--tile-voxels must be positive")
        prepare(args)
    except (OSError, ValueError, OverflowError, subprocess.CalledProcessError) as error:
        print(f"prepare: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
