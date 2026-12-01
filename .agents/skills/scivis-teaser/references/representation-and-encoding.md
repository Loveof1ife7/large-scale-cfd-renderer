# Representation and visual encoding

## Let the visual question select the view

| Scientific focus | Useful representations | Interpretation to preserve |
|---|---|---|
| Scalar distribution on a plane | Image, heatmap, filled contours, contour lines | Coordinates, units, interpolation, missing values |
| Scalar structure in a volume | Slices, isosurfaces, direct volume rendering | Slice location, selected level, opacity transfer function, hidden interior |
| Surface geometry | Shaded surface, silhouette, selected edges, cutaway | Topology, scale, clipping and any geometry modification |
| Flow direction or organization | Glyphs, streamlines, pathlines, LIC | Time semantics, seed distribution, integration and sampling |
| Extracted features or topology | Curves, surfaces, critical points, graphs over context | Feature definition, threshold, simplification, placement in the original domain |
| Directional or tensor structure | Oriented glyphs, direction fields, eigenvector-based depictions | Sign ambiguity, degeneracy, which eigenvalue/eigenvector is encoded |
| Change or method comparison | Aligned panels, difference fields, linked views, animation | Correspondence, common scales, time and baseline |
| Uncertainty or variability | Ranges, ensembles, probability fields, separate uncertainty panels | Meaning of uncertainty and distinction from physical magnitude |

Use a 3D view when depth or spatial relationships carry the message. If occlusion hides the evidence, add a slice, cutaway, inset, or a second view. A single elaborate image need not carry every measurement.

## Color

- Use a sequential map for ordered magnitude. Let perceived lightness help convey order; inspect the map against the actual background.
- Use a diverging map when a scientifically meaningful reference value divides the range. State that center and the range.
- Use a cyclic map for periodic quantities and a qualitative palette for categories. Keep category meanings stable across panels.
- Reserve conspicuous accents for the main feature when color is not already encoding a quantitative field. Avoid accidental conflict between decorative color and measured value.
- Use perceptually distinguishable colors and redundant cues for key distinctions. Inspect a grayscale or color-vision simulation when the deliverable warrants it; grayscale alone does not prove accessibility.
- State log, quantile, nonlinear, saturated, or clipped mappings. Prefer a shared physical range in comparisons; show local normalization explicitly if it is needed.
- Mark missing or invalid samples distinctly. Avoid assigning them the same appearance as a legitimate low value.

Light, reflections, and transparency alter displayed colors. If precise scalar reading matters, keep shading restrained or supply an unshaded companion view with a legend.

## Geometry, density, and opacity

Thickness and glyph size can improve legibility or encode a value. Make that role clear. A thickened line or an inflated feature should not silently become an inferred physical boundary.

Seed density, glyph subsampling, line termination, and selection affect perceived flow and structure. Record deliberate changes. Distinguish streamlines at a fixed time from trajectories through a time-dependent field. In a space-time embedding, identify the time axis and any compression.

Use transparency to reveal relevant layers when the overlap remains interpretable. Dense translucent layers can muddle depth and mix scalar colors; cuts or separate views may work better. In volume rendering, the opacity mapping is part of the scientific selection and belongs with the parameters or caption.

If generating LIC, derive it from the intended vector field and time slice. Record enough convolution and noise settings to reproduce it. Context should help locate the focal feature without introducing unsupported structure.

## Quantitative context

Include units and a scale reference when size or magnitude matters. Label panels, views, times, and thresholds unambiguously. Match legend labels to the displayed range and transformation. Use shared legends for shared encodings; use separate legends when meanings differ.

For a minimal teaser, some explanatory detail may live in an adjacent caption or companion figure. Ensure the resulting image still communicates its intended claim without relying on an absent explanation.
