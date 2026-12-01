# ParaView skills for Codex

This repository contains two Codex skills for scientific visualization:

- [`paraview-viz`](./SKILL.md) for ParaView rendering and export.
- [`ttk-viz`](../ttk-viz/SKILL.md) for topology analysis with TTK.

Each skill has a `SKILL.md` entrypoint. Detailed examples and API notes live under `references/` and are read only when relevant.

## Requirements

- ParaView with `pvpython` available on `PATH`, or set `PARAVIEW_HOME` to its installation directory.
- TTK's ParaView plugin for `ttk-viz` tasks.
- Any Python packages required by an optional ParaView MCP server, if that server is used.

The included ParaView API notes target version 5.12.1. Check the installed version when a property or filter differs.

## Use in Codex

The source folders remain in this repository. To make them discoverable by Codex, link each one into your Codex skills directory:

```bash
mkdir -p "${CODEX_HOME:-$HOME/.codex}/skills"
ln -s /absolute/path/to/auto-vis/src/skills/paraview-viz "${CODEX_HOME:-$HOME/.codex}/skills/paraview-viz"
ln -s /absolute/path/to/auto-vis/src/skills/ttk-viz "${CODEX_HOME:-$HOME/.codex}/skills/ttk-viz"
```

Invoke them as `$paraview-viz` or `$ttk-viz`, or let Codex select one for a matching task.

## Example images

The [tooth isosurface](assets/tooth-isosurface-case/tooth_isosurface.png) and [adjusted isosurface](assets/tooth-isosurface-case/tooth_half_of_original.png) show two results produced from a RAW tooth volume.
