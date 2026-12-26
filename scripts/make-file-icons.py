"""Draws res/files/*.ico, the icons of the files Peek opens: a coloured page with one sign, and Peek itself at its corner.
In the small sizes the corner stays empty and the sign grows, because that is all that can be read there.
Needs Pillow, and Windows' Segoe Fluent Icons and Segoe UI."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
S = 1024
HERE = Path(__file__).parent.parent / "res"
SIGNS, LETTERS = "C:/Windows/Fonts/SegoeIcons.ttf", "C:/Windows/Fonts/segoeuib.ttf"
KINDS = {"web": ("#e8622c", "\uE774"), "pdf": ("#d9303e", "\uEA90"), "picture": ("#0f9d76", "\uEB9F"), "video": ("#7c5cff", "\uE714"),
         "sound": ("#e2477f", "\uEC4F"), "text": ("#5b6b7f", "\uE8A5"), "data": ("#c98a00", "\uE943"), "markdown": ("#2f6fdb", "M\u2193"), "book": ("#9a5a2c", "\uE82D")}


def middle(d, text, font, box):
    a = d.textbbox((0, 0), text, font=font)
    d.text(((box[0] + box[2] - a[0] - a[2]) / 2, (box[1] + box[3] - a[1] - a[3]) / 2), text, font=font, fill="white")


def badge(size):   # Peek's own icon, on a light rim so it stands off the page
    big = Image.new("RGBA", (S, S)); d = ImageDraw.Draw(big)
    d.rounded_rectangle((0, 0, S - 1, S - 1), 260, fill="white")
    eye = Image.open(HERE / "peek.ico"); eye.size = (256, 256); eye = eye.convert("RGBA"); eye = eye.crop(eye.getbbox()).resize((S - 150, S - 150), Image.LANCZOS)
    big.alpha_composite(eye, (75, 75)); return big.resize((size, size), Image.LANCZOS)


def draw(kind, small):
    colour, sign = KINDS[kind]
    shape = Image.new("L", (S, S)); d = ImageDraw.Draw(shape)
    left, right = (112, 912) if small else (132, 852)
    d.rounded_rectangle((left, 40, right, 984), 90, fill=255); d.polygon([(right - 232, 30), (right + 10, 30), (right + 10, 272)], fill=0)
    im = Image.new("RGBA", (S, S)); im.paste(Image.new("RGBA", (S, S), colour), (0, 0), shape); d = ImageDraw.Draw(im)
    light = tuple(int(int(colour[i:i + 2], 16) * .45 + 255 * .55) for i in (1, 3, 5))
    d.polygon([(right - 232, 40), (right - 232, 220), (right - 180, 272), (right, 272)], fill=light)
    letters = len(sign) > 1
    font = ImageFont.truetype(LETTERS if letters else SIGNS, (470 if letters else 600) if small else (320 if letters else 400))
    middle(d, sign, font, (left, 262, right, 962) if small else (left, 200, right - 60, 700))
    if not small: im.alpha_composite(badge(390), (S - 400, S - 400))
    return im


if __name__ == "__main__":
    (HERE / "files").mkdir(exist_ok=True)
    for k in KINDS:
        big, little = draw(k, False), draw(k, True)
        frames = [(little if n <= 32 else big).resize((n, n), Image.LANCZOS) for n in (256, 64, 48, 40, 32, 24, 20, 16)]
        frames[0].save(HERE / "files" / f"{k}.ico", append_images=frames[1:], sizes=[f.size for f in frames])
    print(len(KINDS), "icons")

    # The same signs as small pictures: for Peek's own pages, and for files, in tabs and on the home screen.
    out = HERE / "marks"; out.mkdir(exist_ok=True)
    PAGES = {"shield": ("#0f766e", "\uEA18"), "settings": ("#5b6b7f", "\uE713"), "accounts": ("#7c5cff", "\uE77B"), "monitoring": ("#d9303e", "\uE9D9"), "extensions": ("#2f7fe0", "\uEA86"),
             "downloads": ("#0f9d76", "\uE896"), "log": ("#c98a00", "\uE9F9"), "about": ("#e2477f", "\uE946"), "agents": ("#d97a12", "\uE99A"), "games": ("#8a4fff", "\uE7FC"), "extras": ("#0b8f8f", "\uECAA"), "shortcuts": ("#3d5afe", "\uE92E")}
    for k, (colour, sign) in PAGES.items():
        im = Image.new("RGBA", (S, S)); d = ImageDraw.Draw(im); d.rounded_rectangle((32, 32, S - 32, S - 32), 230, fill=colour)
        middle(d, sign, ImageFont.truetype(SIGNS, 620), (32, 32, S - 32, S - 32)); im.resize((64, 64), Image.LANCZOS).save(out / f"{k}.png")
    for k in KINDS: draw(k, True).resize((64, 64), Image.LANCZOS).save(out / f"file-{k}.png")
    eye = Image.open(HERE / "peek.ico"); eye.size = (64, 64); eye.convert("RGBA").save(out / "home.png")
