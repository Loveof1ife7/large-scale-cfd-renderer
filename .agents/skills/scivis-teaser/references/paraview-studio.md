# ParaView studio rendering

Optional implementation guidance for shaded studio scenes. Use the core design
rules with any suitable scientific visualization tool; a flat figure or other
visual style does not need this rendering setup.

Tested originally with ParaView 5.12.1 EGL, OSPRay 2.7.1, and OpenImageDenoise. Verify behavior on the installed build; backend and material availability vary.

## Runtime and data

Run with `pvpython --force-offscreen-rendering script.py`. A conda Python with VTK may prepare VTP assets, while the bundled ParaView Python renders them; these interpreters need not share a Python or VTK ABI. Avoid changing working scientific environments merely to import `paraview.simple`.

Call `UpdatePipeline()` before inspecting bounds and arrays. Color by the verified point/cell association. Meshes without scalars can use `display.ColorArrayName = ['POINTS', '']`; in the tested build, `ColorBy(display, None)` could produce an invalid `NONE` association on some prepared meshes.

## Appearance

```python
view.EnableRayTracing = 1
view.BackEnd = 'OSPRay pathtracer'
view.SamplesPerPixel = 64
view.ProgressivePasses = 1
view.Denoise = 1
view.Shadows = 1
display.Interpolation = 'PBR'
display.Metallic = 0.0
display.Roughness = 0.15
display.CoatStrength = 0.6
display.CoatRoughness = 0.12
```

These are starting values. In the tested OSPRay mapper, PBR maps to a principled material and supports scalar colors and coat. Legacy `Specular`/`SpecularPower` tuning did not yield the same response. The ParaView interpolation enum uses `Gouraud`, `Flat`, or `PBR`; do not assume `Phong` is accepted. Do not set obsolete `CameraClippingRange` on the render-view proxy.

Use dielectric material for colored scientific features unless a metal appearance is intended. High metallic values can make scalar-colored surfaces dark. A translucent outer tube with clearcoat can suggest polished translucency while keeping the encoded core readable. This is a display device, not a physical material model. A true `Glass` shell introduces refraction and may attenuate or obscure the color encoding; test it before adopting it.

Keep background and environment separately controlled. A blue environment tints nominally neutral objects. A bright environment can erase contrast; a broad emissive panel produces structured highlights. Position that panel outside the camera crop and check its reflections. Directional light radius and apparent softness are backend-dependent; inspect the result rather than inferring it from the numeric setting.

## Context and floor

Use an adequately large studio plane and a camera crop that hides its edges. Keep the floor a small distance below the subject base to avoid z-fighting; use the scene scale to choose the offset. Excessive separation makes objects float. Moderate roughness softens reflection.

If a floor texture is absent in a path-traced preview, check UVs, selected texture, mapper support, and material interactions. A sampled grayscale point array on a sufficiently resolved plane is a tested alternative for LIC. That trades file size and mesh memory for predictable scalar rendering; do not use millions of polygons without need.

## Verification and portability

Save explicit camera, transfer-function knots, display transforms, backend/version, samples, denoising, and render duration. Keep data and material paths resolvable. Reload the PVSM in a fresh process and render a small screenshot; inspecting XML alone does not prove the scene works. Check that lights, scalar maps, custom materials, and all expected sources survived.

For UI/API uncertainties, inspect the installed proxy properties or use the version-specific references in `paraview-viz`. Report an unavailable ray tracer; an OpenGL fallback can be useful if it is clearly identified, but it is not equivalent to a verified OSPRay result.
