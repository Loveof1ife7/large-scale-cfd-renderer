---
name: paraview-viz
description: Create, inspect, and export scientific visualizations with ParaView for volume data, meshes, and vector fields. Use for isosurfaces, slices, volume rendering, streamlines, glyphs, screenshots, and animations. For TTK topology analysis, use ttk-viz.
---

# ParaView visualization

Use ParaView's `pvpython` for reproducible batch work. Launch the GUI only when the user asks for an interactive ParaView session. Check whether `pvpython` is on `PATH` or available at `$PARAVIEW_HOME/bin/pvpython`; if it is unavailable, report the missing prerequisite. Run ParaView scripts with `pvpython`, since a regular Python interpreter may not provide `paraview.simple`.

## Workflow

1. Inspect the input format, bounds, arrays, point or cell association, ranges, and time steps before choosing filters. For raw volumes, establish dimensions, scalar type, and byte order from the user's data or metadata.
2. Build a small script using `paraview.simple`. Call `UpdatePipeline()` before reading data information when needed, especially with EXODUS/IOSS readers. Choose filters and color or opacity mappings based on the task and data.
3. Set the camera to show the intended region. `ResetCamera(view)` is useful for an automatic fit; preserve a user-specified camera or crop.
4. Save the requested image, animation, mesh, or data output. Inspect generated images with an available image viewer and revise if the result is empty, clipped, or misleading.
5. Report the output paths and any assumptions that affect interpretation, such as raw-volume layout or selected array and isovalue.

## References

- Read [operations](references/operations.md) for readers, filters, rendering controls, and exports.
- Read [examples](references/examples.md) for complete `pvpython` scripts.
- Read the [ParaView 5.12.1 API reference](references/api-reference-5.12.1.md) only when a specific API detail is needed; verify version-specific behavior against the installed ParaView version.
- Read [MCP tools](references/mcp-tools.md) only if a ParaView MCP server is actually available in the current environment.

The scripts and references use illustrative field names, paths, and parameters. Replace them with values established from the user's dataset.
