"""Draws res/peek.ico: an eye looking over the edge of a page. Needs Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw
S = 1024
im = Image.new("RGBA", (S, S)); d = ImageDraw.Draw(im)
d.rounded_rectangle((40, 40, S - 40, S - 40), 210, fill="#0f766e")
d.ellipse((192, 250, 832, 890), fill="white")
d.ellipse((382, 370, 642, 630), fill="#12302d")
d.ellipse((540, 410, 610, 480), fill="white")
page = Image.new("RGBA", (S, S)); p = ImageDraw.Draw(page)
p.rounded_rectangle((40, 40, S - 40, S - 40), 210, fill="#5eead4"); p.rectangle((0, 0, S, 600), fill=(0, 0, 0, 0))
im.alpha_composite(page)
im.save(Path(__file__).parent.parent / "res" / "peek.ico", sizes=[(n, n) for n in (16, 20, 24, 32, 48, 64, 256)])
