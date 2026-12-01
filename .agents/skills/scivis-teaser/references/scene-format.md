# Optional JSON scene renderer

Run the helper with the ParaView interpreter:

```sh
pvpython --force-offscreen-rendering /path/to/scivis-teaser/scripts/render_scene.py scene.json --output results/teaser --width 900 --height 600 --samples 32
```

It renders prepared surfaces, scalar-colored surfaces, tubes, and stage planes. Prepare scientific filters upstream. It does not implement raw-volume loading, volume rendering, animation, per-component vector coloring, texture maps, or automatic data relocation. Adapt a task script for those cases.

Mesh and material paths resolve relative to the JSON file. `--output` is a basename relative to the working directory. The renderer copies the material library beside the output; referenced meshes remain external. Preserve them with the PVSM.

Minimal scene (replace path and camera with values established from the data):

```json
{
  "resolution": [900, 600],
  "samples": 32,
  "background": [0.94, 0.94, 0.935],
  "environment": [0.6, 0.6, 0.6],
  "light_scale": 0.75,
  "meshes": [{
    "path": "feature.vtp",
    "color": [0.02, 0.65, 0.9],
    "roughness": 0.18,
    "metallic": 0,
    "coat": 0.5,
    "coat_roughness": 0.12
  }],
  "planes": [{
    "name": "Ground",
    "origin": [-100, -100, -0.02],
    "point1": [100, -100, -0.02],
    "point2": [-100, 100, -0.02],
    "color": [0.9, 0.9, 0.9],
    "roughness": 0.2
  }],
  "lights": [{
    "position": [9, 8, 15], "target": [0, 0, 2],
    "intensity": 0.8, "radius": 18
  }],
  "camera": {
    "position": [15, 3, 8], "target": [0, 0, 2],
    "up": [0, 0, 1], "parallel": true, "parallel_scale": 5
  }
}
```

Optional mesh display transforms: `position`, `orientation` (Euler degrees), and `scale`, all three-element lists; `opacity` is 0–1. They use ParaView representation transforms about the origin; inspect rotated/scaled results. Record these independently of scientific coordinates.

For scalar coloring, add `color_by` with `association` (`POINTS` or `CELLS`), `array`, and `rgb_points` (`[value,R,G,B,...]`, at least two increasing knots). The helper verifies association and scalar component count and rejects conflicting maps for the same array name. This prevents accidental per-object recoloring of quantities intended for comparison.

`material_library` names an OSPRay material JSON. A mesh or plane can select `material`. Named materials can override PBR properties, so choose one approach deliberately. Emissive softboxes are planes with a `Luminous` material, kept outside the camera view. Example library:

```json
{"family":"OSPRay","version":"0.0","materials":{
  "Softbox":{"type":"Luminous","doubles":{"color":[1,0.985,0.96],"intensity":[3]}},
  "Ground":{"type":"Principled","doubles":{"baseColor":[0.91,0.91,0.90],"roughness":[0.13],"metallic":[0.05],"coat":[0.22]}}
}}
```

Output: PNG, PVSM, a renderer source snapshot, copied material JSON when used, and a manifest containing resolved inputs/hashes, bounds, arrays, original config, effective resolution/samples, duration, ParaView version, and renderer hash. Array ranges in the manifest use component zero; the helper only accepts scalar arrays for coloring. Science-specific provenance (units, extraction parameters, missing cases) belongs in the scene's own additional fields or companion manifest.
