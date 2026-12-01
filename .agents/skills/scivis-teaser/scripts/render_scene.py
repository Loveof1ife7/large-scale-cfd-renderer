"""Render prepared scientific surfaces from a JSON scene using pvpython.

Paths in the scene are relative to the scene file. See references/scene-format.md.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import time

import paraview
from paraview.simple import (AddLight, ColorBy, CreateView, GetColorTransferFunction,
                            GetMaterialLibrary, OpenDataFile, Plane, SaveScreenshot,
                            SaveState, Show)


def digest(path):
    checksum = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            checksum.update(chunk)
    return checksum.hexdigest()


def inspect_source(source):
    source.UpdatePipeline()
    info = source.GetDataInformation()
    arrays = {}
    for association, attributes in [('POINTS', info.GetPointDataInformation()),
                                     ('CELLS', info.GetCellDataInformation())]:
        arrays[association] = {}
        for i in range(attributes.GetNumberOfArrays()):
            arr = attributes.GetArrayInformation(i)
            arrays[association][arr.GetName()] = {
                'components': arr.GetNumberOfComponents(),
                'range': list(arr.GetComponentRange(0)),
            }
    return {'bounds': list(info.GetBounds()), 'points': info.GetNumberOfPoints(),
            'cells': info.GetNumberOfCells(), 'arrays': arrays}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('scene', type=Path)
    parser.add_argument('--output', type=Path, required=True, help='Output basename without extension')
    parser.add_argument('--width', type=int)
    parser.add_argument('--height', type=int)
    parser.add_argument('--samples', type=int)
    args = parser.parse_args()
    config = json.loads(args.scene.read_text())
    base = args.scene.resolve().parent
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    renderer_bytes = Path(__file__).resolve().read_bytes()
    renderer_hash = hashlib.sha256(renderer_bytes).hexdigest()
    Path(str(output) + '.renderer.py').write_bytes(renderer_bytes)
    width, height = config.get('resolution', [900, 600])
    width = args.width if args.width is not None else width
    height = args.height if args.height is not None else height
    samples = args.samples if args.samples is not None else config.get('samples', 32)
    if min(width, height, samples) <= 0:
        raise ValueError('Resolution and samples must be positive')
    start = time.perf_counter()
    view = CreateView('RenderView')
    view.ViewSize = [width, height]
    view.OrientationAxesVisibility = 0
    view.UseColorPaletteForBackground = 0
    view.BackgroundColorMode = 'Single Color'
    view.Background = config.get('background', [.94, .94, .935])
    view.Backgroundmode = 'Both'
    environment = config.get('environment', [.6, .6, .6])
    view.EnvironmentalBG = environment
    view.EnvironmentalBG2 = environment
    view.EnableRayTracing = 1
    view.BackEnd = 'OSPRay pathtracer'
    view.SamplesPerPixel = samples
    view.ProgressivePasses = 1
    view.Denoise = int(config.get('denoise', True))
    view.Shadows = 1
    view.UseLight = 0
    view.LightScale = config.get('light_scale', .75)
    materials_path = None
    if config.get('material_library'):
        original = (base / config['material_library']).resolve()
        materials_path = Path(str(output) + '.materials.json')
        if original != materials_path:
            shutil.copy2(original, materials_path)
        library = GetMaterialLibrary()
        library.LoadMaterials = str(materials_path)
        view.OSPRayMaterialLibrary = library

    def appearance(source, spec):
        display = Show(source, view)
        display.ColorArrayName = ['POINTS', '']
        display.Representation = 'Surface'
        display.Interpolation = 'PBR'
        display.DiffuseColor = spec.get('color', [.3, .65, .9])
        display.Opacity = spec.get('opacity', 1.)
        for key, prop, default in [('roughness', 'Roughness', .25),
                                   ('metallic', 'Metallic', 0.),
                                   ('coat', 'CoatStrength', .3),
                                   ('coat_roughness', 'CoatRoughness', .15)]:
            setattr(display, prop, spec.get(key, default))
        display.Position = spec.get('position', [0, 0, 0])
        display.Orientation = spec.get('orientation', [0, 0, 0])
        display.Scale = spec.get('scale', [1, 1, 1])
        if spec.get('material'):
            if materials_path is None:
                raise ValueError('Named materials require material_library')
            display.OSPRayMaterial = spec['material']
        return display

    inputs = []
    transfer_functions = {}
    for mesh in config['meshes']:
        path = (base / mesh['path']).resolve()
        if not path.is_file():
            raise FileNotFoundError(path)
        source = OpenDataFile(str(path))
        if source is None:
            raise ValueError('No reader for ' + str(path))
        info = inspect_source(source)
        if not info['points'] or not info['cells']:
            raise ValueError('Expected nonempty surface geometry: ' + str(path))
        display = appearance(source, mesh)
        coloring = mesh.get('color_by')
        if coloring:
            association = coloring.get('association', 'POINTS')
            name = coloring['array']
            arr = info['arrays'].get(association, {}).get(name)
            if arr is None or arr['components'] != 1:
                raise ValueError('Expected scalar array %s/%s in %s' % (association, name, path))
            knots = coloring['rgb_points']
            values = knots[::4]
            if len(knots) < 8 or len(knots) % 4 or any(a >= b for a, b in zip(values, values[1:])):
                raise ValueError('rgb_points require increasing scalar/R/G/B quadruples')
            if name in transfer_functions and transfer_functions[name] != knots:
                raise ValueError('Shared array %s has conflicting color maps' % name)
            transfer_functions[name] = knots
            ColorBy(display, (association, name))
            lut = GetColorTransferFunction(name)
            lut.RGBPoints = knots
            lut.ColorSpace = 'RGB'
            display.LookupTable = lut
            display.SetScalarBarVisibility(view, False)
        inputs.append(dict(path=str(path), sha256=digest(path), data=info, display=mesh))

    for i, spec in enumerate(config.get('planes', [])):
        plane = Plane(registrationName=spec.get('name', 'Stage plane %d' % i))
        plane.Origin, plane.Point1, plane.Point2 = spec['origin'], spec['point1'], spec['point2']
        appearance(plane, spec)
    for spec in config.get('lights', []):
        lamp = AddLight(view)
        lamp.Coords = 'Scene'
        lamp.Type = spec.get('type', 'Directional')
        lamp.Position = spec['position']
        lamp.FocalPoint = spec['target']
        lamp.Intensity = spec.get('intensity', 1.)
        lamp.Radius = spec.get('radius', 0.)
    camera = config['camera']
    view.CameraPosition = camera['position']
    view.CameraFocalPoint = camera['target']
    view.CameraViewUp = camera.get('up', [0, 0, 1])
    view.CameraParallelProjection = int(camera.get('parallel', True))
    view.CameraParallelScale = camera['parallel_scale']
    view.Update()
    print('Rendering %d x %d, %d samples' % (width, height, samples), flush=True)
    SaveScreenshot(str(output) + '.png', view, ImageResolution=[width, height])
    SaveState(str(output) + '.pvsm')
    manifest = {'paraview_version': paraview.__version__, 'backend': str(view.BackEnd),
                'resolution': [width, height], 'samples': samples,
                'seconds': time.perf_counter() - start,
                'scene_path': str(args.scene.resolve()), 'scene': config,
                'inputs': inputs, 'material_library': str(materials_path) if materials_path else None,
                'material_sha256': digest(materials_path) if materials_path else None,
                'renderer_sha256': renderer_hash}
    Path(str(output) + '.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('Saved', output, 'in %.1f seconds' % manifest['seconds'], flush=True)


if __name__ == '__main__':
    main()
