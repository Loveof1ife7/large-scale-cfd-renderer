#!/usr/bin/env python3
"""Export PPTX through bundled LibreOffice with explicit fonts and lossless images."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
from xml.etree import ElementTree as ET

from pypdf import PdfReader


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pptx', type=Path)
    parser.add_argument('--soffice', type=Path, required=True, help='Absolute bundled-runtime executable')
    parser.add_argument('--font-dir', type=Path, action='append', required=True)
    parser.add_argument('--output-dir', type=Path)
    parser.add_argument('--overwrite', action='store_true')
    args = parser.parse_args()
    source = args.pptx.resolve()
    if source.suffix.lower() != '.pptx' or not source.is_file():
        parser.error('Input must be an existing .pptx')
    if not args.soffice.is_absolute() or not args.soffice.is_file():
        parser.error('--soffice must name the bundled executable by absolute path')
    fonts = [p.resolve() for p in args.font_dir]
    if any(not p.is_dir() for p in fonts):
        parser.error('Every --font-dir must exist')
    outdir = (args.output_dir or source.parent).resolve()
    outdir.mkdir(parents=True, exist_ok=True)
    target = outdir / (source.stem + '.pdf')
    if target.exists() and not args.overwrite:
        parser.error(f'Output exists; choose another directory or use --overwrite: {target}')
    options = {name: {'type': 'boolean', 'value': value} for name, value in (
        ('UseLosslessCompression', 'true'), ('ReduceImageResolution', 'false'), ('ExportNotesPages', 'false'))}
    # Stage beside the output; a failed renderer never replaces the existing PDF.
    with tempfile.TemporaryDirectory(prefix='.ppt-pdf-', dir=outdir) as temp:
        stage = Path(temp)
        config = ET.Element('fontconfig')
        for directory in fonts:
            ET.SubElement(config, 'dir').text = str(directory)
        ET.SubElement(config, 'cachedir').text = str(stage / 'font-cache')
        fontconfig = stage / 'fonts.conf'
        ET.ElementTree(config).write(fontconfig, encoding='utf-8', xml_declaration=True)
        env = os.environ.copy()
        env.update(FONTCONFIG_FILE=str(fontconfig), SAL_FONTPATH=os.pathsep.join(map(str, fonts)))
        command = [str(args.soffice), '-env:UserInstallation='+(stage/'profile').as_uri(),
                   '--headless', '--convert-to', 'pdf:impress_pdf_Export:'+json.dumps(options),
                   '--outdir', str(stage), str(source)]
        run = subprocess.run(command, env=env, capture_output=True, text=True, timeout=120)
        rendered = stage / target.name
        if run.returncode or not rendered.is_file():
            raise RuntimeError(f'PDF export failed: {run.stdout}\n{run.stderr}')
        with rendered.open('rb') as stream:
            reader = PdfReader(stream)
            if not reader.pages:
                raise RuntimeError('Renderer produced an empty PDF')
            page_count = len(reader.pages)
            font_names = sorted({str(font.get_object().get('/BaseFont', ''))
                for page in reader.pages if '/Font' in page['/Resources']
                for font in page['/Resources']['/Font'].values()})
        rendered.replace(target)
    print(json.dumps({'pdf': str(target), 'pages': page_count, 'fonts': font_names,
                      'lossless_images': True, 'downsampling': False}, ensure_ascii=False))


if __name__ == '__main__':
    main()
