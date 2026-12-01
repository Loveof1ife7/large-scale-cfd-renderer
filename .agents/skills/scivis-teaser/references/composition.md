# Composition, appearance, and iteration

## Start from the message

Name the focal evidence and decide what the viewer should notice first. Arrange a main view and supporting information around that priority. Keep enough context to interpret location or scale, and remove redundant framing, decoration, and repeated labels.

A supplied reference can guide crop, visual hierarchy, material response, palette, or panel organization. Identify which aspects the user wants to transfer. Without a reference, choose a visual direction from the data and communication goal; do not make acquiring a reference a prerequisite.

## Layout and camera

- Set aspect ratio and intended viewing size early. Leave usable space for labels, legends, and captions.
- Use alignment, consistent margins, and deliberate spacing in multi-panel figures. Give panels space in proportion to their information needs.
- Choose a camera that exposes relevant structure and minimizes ambiguous overlap. Check silhouettes, intersections, rear structures, and clipped boundaries.
- Orthographic views can stabilize comparisons; perspective can clarify depth. Record camera differences when comparing geometry.
- Use a shared coordinate scale when viewers should compare physical sizes. For independently scaled examples, state that their sizes are compositional.
- Inspect screen directions before assigning left/right positions in world coordinates. Avoid later automatic camera resets that undo an accepted crop.

## Visual hierarchy

| Role | Controls to consider | Review question |
|---|---|---|
| Main evidence | Contrast, position, size, stroke weight, selective accent | Is it visible immediately and still faithful to the data? |
| Context | Reduced contrast, restrained saturation, clipping, a separate panel | Does it explain the evidence without hiding it? |
| Secondary evidence | Consistent smaller marks, limited opacity, inset views | Is it distinguishable without being mistaken for noise? |
| Labels and legends | Clear grouping, stable typography, unit-aware labels | Can they be read at the final display size? |
| Framing and decoration | Subtle edges, optional background or support | Does each element help interpretation or composition? |

Avoid encoding several unrelated meanings through the same color or thickness. Preserve useful local detail while keeping a clear overall pattern. Check both thumbnail-scale hierarchy and full-size artifacts.

## Choose appearance for the representation

| Visual approach | Useful when | Controls that matter |
|---|---|---|
| Flat or minimally shaded | Reading scalar maps, slices, precise comparisons | Legible color scale, clean marks, annotations |
| Restrained 3D shading | Communicating shape and orientation | Broad highlights, silhouette, limited shadowing |
| Technical cutaway or layered view | Interior relationships or mechanism | Cut location, consistent layer order, edge clarity |
| Volume or translucent rendering | Distribution through depth | Transfer function, overlap, depth ambiguity |
| Studio composition | Presenting several spatial examples or a hero object | Lighting, supports, contact, reflection, negative space |

Choose a light, dark, neutral, or transparent background for contrast and the target page. Inspect the exported image on its intended background. Cyan highlights, white floors, glass shells, and mirrors are optional style choices.

For shaded scenes, use light direction and broad highlights to reveal curvature. Avoid clipped highlights that erase scalar information and deep shadows that hide evidence. Introduce reflections or contact shadows only when they improve spatial understanding. Reduce reflective or transparent layers if they compete with the scientific feature.

When using studio furniture, frame the scientific geometry before adding large floors or emissive panels. Recheck those objects after every major framing change: a panel outside a portrait crop may obstruct a wider gallery. Choose floor offsets relative to scene scale to avoid both z-fighting and floating objects.

## Iterate with a diagnosis

1. **Representation:** Is this the right view and encoding for the scientific question?
2. **Composition:** Are crop, camera, overlap, panel arrangement, and scale readable?
3. **Hierarchy:** Do color, contrast, density, and annotation direct attention correctly?
4. **Appearance, when relevant:** Does shading or transparency clarify the data?
5. **Output quality:** Are sampling, antialiasing, resolution, and export settings adequate?

Make a cheap preview at the intended aspect ratio. Keep a saved baseline and change a coherent set of controls per iteration. If useful, compare two plausible alternatives instead of adjusting many settings blindly. Inspect the actual image after each meaningful change.

Before increasing resolution or samples, diagnose the defect. Noise may need more sampling; flat shape may need different lighting; unreadable context may need lower density or another view. A larger render cannot repair an unsuitable encoding.

At final size, check thin features, text, crop, halos, false edges, denoising loss, transparent overlap, and color clipping. Compare the scientific conclusion conveyed by the image with the source data. Preserve user-accepted results and stop when the requested quality is reached.
