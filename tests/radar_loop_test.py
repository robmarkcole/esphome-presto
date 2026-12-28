"""Exercise the HA helper with a midnight crossing and mixed camera frames."""
from datetime import datetime, timezone
from pathlib import Path
import struct
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "home_assistant"))
import presto_radar_loop as radar

# The bundled font makes this test independent of a local HA install.
radar.FONT = ROOT / "fonts/DMSans-600.ttf"
font = ImageFont.truetype(str(radar.FONT), 15)
latest = int(datetime(2026, 12, 28, 0, 20, tzinfo=timezone.utc).timestamp())


def frame(offset, kind="radar"):
    label = datetime.fromtimestamp(latest + offset * 600, radar.ZONE).strftime("%H:%M")
    image = Image.new("RGB", (600, 600), "white")
    draw = ImageDraw.Draw(image)
    draw.text((6, 4), f"{label} {kind}", font=font, fill="black")
    x = (offset + 7) * 50
    draw.rectangle((x, 200, x + 40, 240), fill=(0, 119, 170))
    return image


def unpack(path):
    with Image.open(path) as image:
        assert image.size == (40, 869)
        out = bytearray()
        for r, g, b in struct.iter_unpack("BBB", image.tobytes()):
            out.extend(struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)))
        return out


assert all(radar.level((i, i, i)) == 0 for i in range(256))
assert radar.level((0, 119, 170)) == 8
assert radar.level((255, 68, 0)) == 15
with tempfile.TemporaryDirectory() as tmp:
    source, target = Path(tmp) / "loop.gif", Path(tmp) / "layer.png"
    first = frame(-7)
    rest = [frame(i) for i in range(-6, 1)] + [frame(1, "forecast")]
    first.save(source, save_all=True, append_images=rest)
    radar.encode(source, latest, target)
    data = unpack(target)
    assert data[:8] == struct.pack("<4sI", b"PR01", latest)
    assert len(data) == 69520
    for i in range(7):
        x = int(((i + 1) * 50 + 20) / 3.75)
        assert data[80 + i * 9920 + 40 * 80 + x // 2] == 0x88

    # A forecast with the correct clock reading must not fill an observation gap.
    rest[5] = frame(-1, "forecast")
    first.save(source, save_all=True, append_images=rest)
    try:
        radar.encode(source, latest, target)
    except ValueError as err:
        assert "matching observations" in str(err)
    else:
        raise AssertionError("Accepted a projection")
    assert unpack(target) == data
