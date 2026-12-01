# Validated example: VFE Ocean

The user accepted the artistic quality of an Ocean rendering produced with local ParaView 5.12.1 EGL / OSPRay. This is evidence for the workflow, not a claim of pixel-identical reproduction of the paper.

## Scientific inputs

- Official VFE demo commit: `e5b5e01e324d06d8357bd198502a649c2031ecd5`.
- Native `criticalLines.vtp`: three lines, 104 points each, generated from the official Ocean input.
- `ocean.vti`: 135×150×14; arrays `vectors`, `xPartials`, `yPartials`, `tPartials`. The vector is `(u,v,1)` in lifted space-time.
- Source coordinates displayed after translating x by +1.75, y by +30.5, and multiplying time by 0.25.
- 72 surrounding RK4 pathlines integrated from three rings around each initial seed. Twenty-four displayed more prominently, 48 more faintly; all were retained.
- Core colors: `abs(dv/dx - du/dy)` sampled from supplied derivative arrays, one shared nonlinear RGB mapping over 0.38–1.0. This color definition was not recovered from the paper.
- Floor: LIC of actual `(u,v)` at t=0.2, 640², deterministic seed 20261001, 35 forward/backward steps with Hann weights. Replaced the earlier decorative rings.

## Accepted appearance settings

Core tube radius 0.154, outer tube 0.175, 64 sides. Core PBR roughness 0.10, metallic 0, coat 1. Outer shell opacity 0.24, roughness 0.14. Primary/secondary strand radii 0.012/0.005, secondary opacity 0.12. These dimensions only make sense with the stated scene scaling.

Camera position `[25,4.4,8]`, target `[0,0,4.5]`, Z up, parallel scale 5.55. Neutral environment 0.60, light scale 0.75; emissive off-camera panel and two directional lights. Reflective ground with roughness 0.13. Final 1400×2000, 256 samples/pixel, denoised, approximately 412 seconds on the local 14-thread CPU. Saved PVSM was reloaded and rendered in a fresh process.

## Findings worth reusing

- More samples did not cure flat material response. PBR plus a broad luminous panel made the useful difference.
- Full refractive glass darkened the core in this scene; a translucent coated shell gave a more readable result.
- Lighting, camera elevation, and relative line prominence mattered more than adding further geometry.
- Texture mapping did not show the LIC as intended in early trials; grayscale point data on a resolved plane worked.
- Warm patches remained tied to measured vorticity. Their locations differ from the reference.
- The complete reference teaser contains additional datasets absent from the public demo. Their absence is a data-coverage issue; it should not be disguised with invented scientific geometry.

Local project artifacts, when present: `YOUR_SCIVIS_ARTIFACT_DIR` and `results/official_native/ocean_paraview_teaser.{png,pvsm,json}`. These paths are case-study pointers, not prerequisites for using the skill on another project.

## Transfer check: two-case gallery

The configurable renderer in this skill was exercised on the Ocean assets plus
the official EarthMantle scalar slice and native 2800 K isoline. Each case was
independently scaled and placed over a shared studio ground. Output was
1400×850, 128 samples/pixel, about 66 seconds. A fresh-process PVSM reload
restored all 11 sources and produced a small verification image. The final
helper also generated a separate 280×170 smoke render.

The first gallery preview exposed an emissive panel that had been outside the
portrait view. Relocating it outside the wider crop fixed the white obstruction.
This validates the need to revisit studio furniture when changing composition.
The gallery is a two-case subset, not a reproduction of all cases in the full
paper teaser. Project artifact: `results/official_native/official_cases_teaser.png`.
