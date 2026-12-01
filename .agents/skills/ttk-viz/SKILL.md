---
name: ttk-viz
description: Analyze and visualize scalar-field topology with the Topology ToolKit in ParaView. Use for persistence diagrams, contour or merge trees, critical points, persistence-based simplification, and Morse-Smale segmentation. For ordinary ParaView rendering, use paraview-viz.
---

# TTK topology visualization

Use ParaView's `pvpython` for reproducible TTK analysis. TTK must be installed and its ParaView plugin loadable; check the local plugin name rather than assuming one installation path. Launch the GUI only when the user requests an interactive session.

## Workflow

1. Inspect the dataset and identify the scalar array and its point or cell association. The recipes use `Scalars_` as a consistent example name; select the actual array explicitly, renaming it only when a particular pipeline needs that name.
2. In a `pvpython` script, import `paraview.simple`, load the TTK plugin before constructing TTK filters, and call `UpdatePipeline()` before inspecting filter output.
3. Choose the requested topology operation and verify output ports and arrays from the actual filter results. Size glyphs and tubes from spatial bounds; size persistence thresholds from the scalar range.
4. Render or export the requested result. Inspect generated images with an available image viewer and revise the camera, visibility, or mappings when needed.
5. Report the output paths, scalar array, threshold or other analysis parameters, and any plugin or version limitations encountered.

## References

- Read [TTK recipes](references/recipes.md) for filter setup, critical-point color maps, complete workflows, exports, and troubleshooting.
- For general ParaView readers, rendering, or API details, use the neighboring [paraview-viz skill](../paraview-viz/SKILL.md) and its references when relevant.

The recipes illustrate particular TTK and ParaView versions. Verify property names and available filters against the installed environment before relying on them.
