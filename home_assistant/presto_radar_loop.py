"""Pack seven observed Rain Radar Nowcast frames for the Presto's RGB565 decoder."""
from datetime import datetime
from pathlib import Path
import struct
import sys
from zoneinfo import ZoneInfo

from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageSequence, ImageStat

FONT = Path(__file__).parent / "custom_components/rain_radar_nowcast/fonts/DejaVuSans.ttf"
ZONE = ZoneInfo("Europe/London")
FRAMES = 7


def level(rgb):
    """Relative Universal Blue intensity. Zero leaves the street map visible."""
    r, g, b = rgb
    if b - r >= 24 and g > r:
        return 4 + sum(g < v for v in (200, 176, 152, 128, 104, 80))
    if r - b >= 16 and g >= b and r >= g - 4:
        if b >= 88 and r - g <= 36:
            return 1 + (r - b >= 32) + (r - b >= 56)
        if r - b >= 72:
            if g >= 224:
                return 11 if r < 232 else 12
            return 13 + (g < 160) + (g < 72)
    if r >= 192 and b - g > 32 and r > g:
        return 15
    return 0


def observed(gif, latest):
    # The loop may end in projected frames. Match the integration's rendered
    # timestamps AND the "radar" caption, so gaps or forecasts cannot be
    # passed to the display as a continuous observed hour.
    font = ImageFont.truetype(str(FONT), 15)
    wanted = []
    for index in range(FRAMES):
        epoch = latest - 600 * (FRAMES - 1 - index)
        title = Image.new("L", (130, 24), 255)
        ImageDraw.Draw(title).text((6, 4), datetime.fromtimestamp(epoch, ZONE).strftime("%H:%M radar"),
                                  font=font, fill=0)
        wanted.append(title)
    frames = []
    for frame in ImageSequence.Iterator(gif):
        title = frame.crop((0, 0, 130, 24)).convert("L")
        if ImageStat.Stat(ImageChops.difference(wanted[len(frames)], title)).rms[0] > 10:
            continue
        layer = frame.convert("RGB").resize((160, 124), Image.Resampling.BOX, (0, 67.5, 600, 532.5))
        ImageDraw.Draw(layer).rectangle((78, 60, 81, 63), fill=(236, 236, 236))
        frames.append(layer)
        if len(frames) == FRAMES:
            return frames
    raise ValueError(f"Only {len(frames)} matching observations, keeping the previous loop")


def encode(source, latest, output):
    with Image.open(source) as gif:
        if gif.format != "GIF" or gif.size != (600, 600):
            raise ValueError("Expected Rain Radar Nowcast's 600x600 loop")
        layers = observed(gif, latest)

    # One header row followed by four 4-bit intensity indices per RGB565
    # word. ESPHome decompresses this directly into 69,520 bytes of SRAM.
    data = bytearray(struct.pack("<4sI72x", b"PR01", latest))
    for layer in layers:
        values = map(level, struct.iter_unpack("BBB", layer.tobytes()))
        data.extend(lo | (hi << 4) for lo, hi in zip(values, values))
    image = Image.new("RGB", (40, 1 + 124 * FRAMES))
    image.putdata([((v >> 8) & 248, (v >> 3) & 252, (v << 3) & 248)
                   for (v,) in struct.iter_unpack("<H", data)])
    tmp = output.with_suffix(".tmp")
    image.save(tmp, format="PNG")
    tmp.replace(output)


if __name__ == "__main__":
    encode(Path("/media/presto-radar-loop.gif"), int(sys.argv[1]), Path("/config/www/presto-radar-loop.png"))
