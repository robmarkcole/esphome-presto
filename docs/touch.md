# Touch with display, Wi-Fi and native API

`presto-touch.yaml` layers the touch diagnostic scene over the tested combined
configuration. It retains the existing device identity, encrypted API and real
Home Assistant Sun imports. Build/flash uses the same pinned toolchain and
USB recovery path as [the combined image](combined.md):

```sh
scripts/esphome.sh compile presto-touch.yaml
picotool load -v -x .esphome/build/presto-baseline/.pioenvs/presto-baseline/firmware.uf2
```

Preserve a known-good combined UF2 privately before building: both configs share
the `presto-baseline` build directory, and the UF2 contains credentials.

## Controller and bus

The [pinned vendor driver](https://github.com/pimoroni/presto/blob/b96a8cbe3ff0b22213141e3d3810e8217a288b89/modules/py_frozen/touch.py)
identifies the controller as FT6236 at **0x48**, SDA **GP30**, SCL **GP31** and
INT **GP32**. The firmware uses the pinned ESPHome `ft5x06` touchscreen parser
with a dedicated `presto_touch_bus` software I2C implementation. It polls every
20 ms; GP32 interrupt and the reported GP42 reset line are not configured.

The independent [Zephyr port](https://github.com/beriberikix/presto-zephyr/blob/168c13c90d931d6ce85da6e2ba7f2ed701feb3c4/README.md)
reports hardware-I2C clock-stretching trouble. Our initial hardware-I2C preflight
read vendor ID 0x11 but also recorded a display timing FIFO stall during startup;
it was rejected before physical touch testing. This does not establish the
cause or demonstrate that all Arduino-Pico hardware-I2C use fails.

The software bus is restricted to the local `presto` board and address 0x48.
It also avoids the pinned ESPHome unknown-board GPIO validator's GP29 ceiling:
GP30/31 are fixed in the board-specific component, without patching ESPHome.
`i2c: []` prevents an unintended default bus from being generated; the external
component explicitly registers the bus used by `ft5x06`.

Each GPIO is either driven low or released with a pull-up; it is never driven
high. Clock-high waits observe SCL, allowing stretching. The five-microsecond
half-period delays provide a conservative software clock, slowed by GPIO work
and enabled interrupts. This is not a measured 100 kHz bus rate. No interrupt
mask, PIO, DMA, core-1 worker or PSRAM allocation is introduced.

A whole transaction uses a wrap-safe 5 ms deadline, checked at clock-high
transitions; actual wall time can exceed it by interrupt servicing and a short
cleanup phase. Errors increment a sticky counter and impose a 100 ms backoff.
A busy bus gets up to nine recovery clocks and a STOP within the deadline.
`Touch Bus Errors` and `Touch Bus Max Time` expose observed errors and maximum
transaction wall time. Fault recovery is a bounded implementation path, not a
hardware-validated recovery guarantee. The upstream parser may release a touch
on a failed read, so any bus/read error fails the reliability observation.

## Coordinates and diagnostic screen

Raw panel coordinates span 0–479; explicit calibration uses that range and the
240×240 display dimensions. ESPHome's integer normalization maps to 0–239 with
at most one logical pixel of rounding relative to raw/2. There is no swap,
mirror or rotation configured. Validate orientation on the physical panel.

The five green crosshairs are at (16,16), (223,16), (120,120), (16,223) and
(223,223). A nearby active touch highlights its target magenta. The screen
shows the last logical X/Y, DOWN/UP and cumulative D/M/U counts. UP coordinates
are the last active point, not a fresh controller coordinate. A moving square,
FRAME counter and cached HA text continue during testing. This scene replaces
the earlier colour bars for this milestone.

`TOUCH event=DOWN/MOVE/UP` USB records carry MCU uptime, raw/logical points and
counters. MOVE means a changed logical point in an active contact; stationary
polls are not moves. Single-finger gesture semantics are tested; multi-touch is
not validated by this protocol. One-second API diagnostic publications are
observability, not a low-latency remote touch event stream.

## Physical test protocol

Keep the display, Wi-Fi, encrypted API and HA connection running throughout:

1. At TL, TR, centre, BL, BR, in that order, make three separate slow taps.
2. At each target immediately after its taps, hold for two seconds, wiggle
   slightly without lifting, then release. Pause two seconds before the next target.
3. Make one continuous drag TL → TR → BR → BL → centre, then lift.
4. Confirm X increases rightwards, Y downwards, targets highlight, release shows
   UP, and the HA text and animation remain visually stable.

This requests 21 complete down/up gestures (extra deliberate taps are retained in the evidence), including five holds with movement
and one continuous route. Capture USB privately; full logs contain network
identifiers. Publish only the whitelisted, sanitized touch/display/HA records.

```sh
# Real physical-device/API observation, including bus-error checks:
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/observe_touch.py presto-baseline.local --seconds 600 --output /private/path/touch-api.json

# Analyse the requested gesture order, coordinate tolerances and event pairing:
python3 scripts/analyse_touch_log.py /private/path/sanitized-touch.log > /private/path/touch-events.json
```

The analyser checks all points are in bounds and within one pixel of raw/2,
at least 21 balanced gestures, three short taps per target within 20 logical
pixels, at least two active MOVE records within each 25-pixel target region,
and a one-second minimum hold per target (allowing human timing
variation around the requested two seconds), and the continuous route within
25 logical pixels. MOVE coverage can come from the continuous drag; the report
separately records whether each local hold itself moved. These tolerances accommodate finger placement; they do not
establish subpixel accuracy or test the extreme physical glass edges. Inspect
captured events and the user's report alongside the numeric pass/fail result.

The API observer checks imported HA source freshness, actual HA client presence,
display/uptime progress, guards, sticky display stalls and bus errors. It replaces
only its own API connection halfway through. Record actual duration and overlap
with the physical gestures; an idle run alone does not prove touch under load.
See [touch results](touch-results.md) for hardware observations and limitations.
