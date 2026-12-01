---
name: scivis-teaser
description: Design and improve scientific visualizations for clear visual communication and publication-quality figures or teasers. Use for choosing visual encodings, composition, color, depth cues, annotations, and visual refinement across datasets and rendering tools, with or without a reference image.
---

# Scientific visualization design

Make the scientific message easy to see while preserving the meaning of the data. Apply these rules to individual figures, comparative panels, and teaser compositions. Choose the rendering tool and visual style to fit the task; reference images are optional.

## Establish the visual task

Identify what the viewer should notice or compare, the intended audience, and the final display size. Use available context to decide whether the focus is shape, magnitude, direction, change, uncertainty, or a relationship between quantities. Ask only when an unresolved choice materially changes the result.

Inspect the data needed for that message: dimensions, coordinates, units, arrays, associations, ranges, missing values, and time. Preserve accepted geometry or appearance as a baseline. When inputs are incomplete, identify the unsupported part and proceed with what can be represented faithfully.

## Choose a representation and encoding

Read [representation and encoding](references/representation-and-encoding.md) when selecting views, scalar maps, flow depictions, or comparison methods.

Select geometry, color, size, opacity, and annotation according to their scientific roles. Assign visual emphasis to the main evidence and use supporting layers only when they aid interpretation. Use consistent encodings for quantities being compared, or clearly explain differences. Include the legend, scale, orientation, time, or uncertainty information needed to interpret the figure.

## Compose and refine

Read [composition and iteration](references/composition.md) for layout, camera, visual hierarchy, appearance, and review criteria.

Build a low-cost preview at the intended aspect ratio. Resolve representation, framing, overlap, and hierarchy before polishing shading or increasing render quality. Inspect the actual output at its intended viewing size. Change a coherent group of settings at a time and compare against a saved baseline.

Use lighting and material effects when they improve shape and depth perception. Choose backgrounds, reflections, transparency, and surface finishes deliberately. A clean flat figure, a technical cutaway, a volume view, and a studio scene can all be appropriate outcomes.

## Preserve scientific meaning

- Keep original data and analysis outputs. Distinguish scientific transformations from display choices such as tube thickness, exaggerated axes, or independent panel scaling.
- Record selections, sampling, smoothing, thresholds, clipping, normalization, and transfer functions that affect interpretation. Treat missing values separately from valid zeros.
- Keep comparisons consistent in camera, units, scalar range, time, and sampling where those differences are not the subject of comparison. Disclose necessary exceptions.
- Preserve data-driven locations and values. A reference guides appearance; its underlying data and analysis cannot be inferred from appearance alone.
- Use clear labels or captions for illustrative geometry, missing cases, uncertainty, and independent scales. Choose the amount of provenance appropriate to the deliverable.

## Review and deliver

Check that the main message is visible, essential features are not occluded or clipped, quantitative encodings remain readable, and annotations survive the final output size. Check technical integrity separately from aesthetics: smoothing, transparency, lighting, or denoising can conceal or suggest structure.

Stop when the requested quality and acceptance criteria are met. Deliver the figure plus enough source/configuration to reproduce it. For editable scenes, retain dependencies and verify reopening when an editable scene is part of the requested output. Summarize material assumptions and unresolved limitations.

## Optional implementation references

Load these only when relevant:

- **ParaView:** use `paraview-viz`, when available, for readers and scientific filters. [ParaView studio rendering](references/paraview-studio.md) contains optional headless rendering techniques and version-specific pitfalls.
- **Prepared surface meshes in ParaView:** [scene format](references/scene-format.md) documents the optional [example renderer](scripts/render_scene.py). Its studio defaults cover one style and a limited representation set.
- **Revisiting the original experiment:** [VFE case study](references/vfe-case-study.md) records validated Ocean/EarthMantle choices. Its palette, materials, dimensions, and timings are case-specific examples.
