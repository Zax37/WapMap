"""Draws the toolbar icons in res/copy/games/<game>/toolbar from tools/toolbar-icons/<game>/<item>.svg, and those that
all games share in res/copy/icons from tools/toolbar-icons/editor.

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


FINE = 8  # the drawing is made this many times larger


def draw(svg, size):
    # What is drawn takes 24 or 14 pixels, whatever the space around it in the file, and is right in the middle.
    space = 24 if size == 32 else 14
    big = Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg, output_width=1024, output_height=1024))).convert('RGBA')
    big = big.crop(big.getchannel('A').getbbox())
    scale = space * FINE / max(big.size)
    # An even number of whole pixels, so that both margins are the same.
    width, height = (max(round(side * scale / FINE / 2), 1) * 2 * FINE for side in big.size)
    glyph = Image.new('RGBA', (size * FINE,) * 2)
    lower = FINE if size == 32 else 0  # buttons draw icons one pixel higher
    glyph.paste(big.resize((width, height), Image.LANCZOS), ((size * FINE - width) // 2, (size * FINE - height) // 2 + lower))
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
        files = ROOT / 'res' / 'copy'
        directory = files / 'icons' if source.parent.name == 'editor' else files / 'games' / source.parent.name / 'toolbar'
        target = directory / (source.stem + '.png')
        target.parent.mkdir(exist_ok=True)
        icon.save(target, optimize=True)


if __name__ == '__main__':
    sys.exit(main())
