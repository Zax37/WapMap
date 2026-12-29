"""Draws the toolbar icons in res/copy/games/<game>/toolbar from tools/toolbar-icons/<game>/<item>.svg.

The drawings only have shades of grey; the gradient and the shadow, the same as those of the editor's own icons, are
added here. Every file has the 32x32 icon for the toolbar and the 16x16 one for menus next to it. Requires Pillow and
CairoSVG.
"""
import io
import sys
from pathlib import Path

import cairosvg
from PIL import Image, ImageChops, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
TOP, BOTTOM = 178, 128  # of the editor's icons


def draw(svg, size):
    big = Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg, output_width=size * 8, output_height=size * 8))).convert('RGBA')
    # Room for the shadow, and the same size as the other icons.
    margin = size * 8 // 16 if size == 32 else 0
    big = big.resize((big.width - 2 * margin,) * 2, Image.LANCZOS)
    glyph = Image.new('RGBA', (size * 8,) * 2)
    glyph.paste(big, (margin, margin - (4 if size == 32 else 0)))
    glyph = glyph.resize((size, size), Image.BOX)
    gradient = Image.new('L', (1, size))
    gradient.putdata([round(TOP + (BOTTOM - TOP) * y / (size - 1)) for y in range(size)])
    grey, alpha = ImageChops.multiply(glyph.convert('L'), gradient.resize((size, size))), glyph.getchannel('A')
    front = Image.merge('RGBA', (grey, grey, grey, alpha))
    shadow = ImageChops.offset(alpha, 0, 1).filter(ImageFilter.GaussianBlur(1 if size == 32 else 0.5)).point(lambda a: a * 55 // 100)
    result = Image.merge('RGBA', (Image.new('L', (size, size)),) * 3 + (shadow,))
    result.alpha_composite(front)
    return result


def main():
    for source in sorted((ROOT / 'tools' / 'toolbar-icons').glob('*/*.svg')):
        svg = source.read_bytes()
        icon = Image.new('RGBA', (48, 32))
        icon.paste(draw(svg, 32), (0, 0))
        icon.paste(draw(svg, 16), (32, 0))
        target = ROOT / 'res' / 'copy' / 'games' / source.parent.name / 'toolbar' / (source.stem + '.png')
        target.parent.mkdir(exist_ok=True)
        icon.save(target, optimize=True)


if __name__ == '__main__':
    sys.exit(main())
