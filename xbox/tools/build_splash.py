"""Render the Xbox boot artwork with the revision that is being packaged."""
import io
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def fork_revision(root):
    try:
        top = subprocess.check_output(
            ["git", "-C", str(root), "rev-parse", "--show-toplevel"], stderr=subprocess.DEVNULL
        ).decode().strip()
        if Path(top).resolve() == root.resolve():
            return subprocess.check_output(
                ["git", "-C", str(root), "log", "-1", "--encoding=UTF-8", "--format=%h  %s"],
                stderr=subprocess.DEVNULL,
            ).decode("utf-8").strip()
    except (FileNotFoundError, subprocess.CalledProcessError):
        pass
    return "Source archive (commit unavailable)"


def render(root):
    fields = dict(line.split(maxsplit=1) for line in
                  (root / "version.txt").read_text(encoding="utf-8").splitlines()
                  if len(line.split(maxsplit=1)) == 2)
    title = "Omega " + fields["VERSION_CODE"]
    if fields.get("VERSION_TAG"):
        title += " " + fields["VERSION_TAG"]

    # Keep the upstream Omega emblem above a caption inside the 4:3 safe area.
    with Image.open(root / "media/splash.jpg") as upstream:
        art = upstream.convert("RGB").resize((1280, 720), Image.Resampling.LANCZOS)
    image = Image.new("RGB", art.size, (14, 14, 15))
    image.paste(art, (0, -74))
    fade = Image.new("L", (1, 105))
    fade.putdata([round(255 * i / 104) for i in range(105)])
    image.paste((14, 14, 15), (0, 468, 1280, 573), fade.resize((1280, 105)))
    ImageDraw.Draw(image).rectangle((0, 573, 1279, 719), fill=(14, 14, 15))

    draw = ImageDraw.Draw(image)
    face = str(root / "media/Fonts/arial.ttf")
    draw.text((640, 512), title, font=ImageFont.truetype(face, 42), anchor="mt", fill="white")
    font = ImageFont.truetype(face, 24)
    subject = fork_revision(root)
    lines = []
    while subject and len(lines) < 3:
        low, high = 1, len(subject)
        while low < high:
            mid = (low + high + 1) // 2
            if font.getlength(subject[:mid]) <= 840:
                low = mid
            else:
                high = mid - 1
        length = low
        if length < len(subject):
            space = subject.rfind(" ", 0, length + 1)
            if space > 0:
                length = space
        lines.append(subject[:length].rstrip())
        subject = subject[length:].lstrip()
    if subject:
        lines[-1] = lines[-1].rstrip() + "…"
    for i, line in enumerate(lines):
        draw.text((640, 579 + i * 30), line, font=font, anchor="mt", fill=(203, 211, 218))
    output = io.BytesIO()
    image.save(output, "JPEG", quality=94, subsampling=0)
    return output.getvalue()
