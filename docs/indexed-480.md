# Native 480×480 dashboard

[`presto-dashboard.yaml`](../presto-dashboard.yaml) selects the native
indexed SRAM display by default. [`presto-indexed-480.yaml`](../presto-indexed-480.yaml)
remains a compatibility alias. The [240×240 fallback](../presto-dashboard-240.yaml)
uses the same [Home Assistant feeds](dashboard.md) and encrypted pairing.
The earlier [`presto-480.yaml`](../presto-480.yaml) reproduces the failed
PSRAM experiment.

| Property | 240×240 fallback | 480×480 default |
| --- | --- | --- |
| Logical pixels | 240×240, doubled in both directions | 480×480 |
| Pixel storage | RGB565 | 8-bit index into 256 RGB565 colours |
| Framebuffer | 115,200 bytes | 230,400 bytes |
| Panel clock | 15 MHz | 9.375 MHz |
| Nominal refresh | 56.83 Hz | 35.52 Hz |
| Display resources | 2 PIO1 SMs, 2 DMA channels | 3 PIO1 SMs, 3 DMA channels |

## Data path

- A single allocation in internal SRAM contains the framebuffer with 16-byte
  guards on each side, alignment padding and a 1,024-byte palette. The measured
  heap includes this dynamic allocation. The build's static SRAM figure does not.
- Each pixel stores an RGB332 index. The fixed palette expands the three
  channels to the full RGB565 ranges. Red, green and blue use 8, 8 and 4 levels.
- The input DMA channel reads 57,600 words per frame. A PIO state machine
  consumes the low byte first and emits `(base >> 10) << 10 | (index << 2)`.
  The 1 KiB alignment makes every generated address a word in the palette.
  A second channel writes that address to the colour DMA trigger register.
  The colour transfer writes one word into the output FIFO, then chains back
  to the address channel. The output SM reverses the high 16 bits onto GPIO1–16
  to match the existing panel wiring. GPIO17–18 stay low.
- PIO1 uses 14 instructions (5 timing, 6 output, 3 palette). The timing SM
  uses divider 8, the output SM divider 4 and the palette SM divider 1 at
  150 MHz. The CPU primes the next input transfer in vertical blank. It skips
  rearming and counts an incomplete frame if the pipeline has not drained.
  The timing FIFO still uses the shared timing interrupt. The indexed frame
  path has no line pointer interrupt or per-pixel CPU work.
- Display IRQ entry points and the indexed frame path are in SRAM. The
  colour/address channels wait on the two FIFO requests. Waiting for new
  indices in vertical blank is normal, so only the timing and output TX
  stalls count as display faults. The maintenance guard stops all three SMs
  and disables all channels before aborting any. Resume clears the FIFOs,
  restarts the SMs with the saved palette base and primes the chain again.

## Run and check

Follow the [backup and guarded installation instructions](maintenance.md).
Copy the previous BIN and UF2 to a private location first because the builds
share an output directory. Use the existing Wi-Fi and API secrets.

```sh
scripts/esphome.sh compile presto-dashboard.yaml
scripts/esphome.sh upload presto-dashboard.yaml --device presto-baseline.local
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/check_indexed.py presto-baseline.local --pause
```

The optional `--pause` invokes **Test Display Resume**. The panel briefly
blanks without writing preferences. Verify the pause and resume messages on
serial. The API check covers frame and render progress, HA connection, guards,
stalls, incomplete frames and the persistence counter.

Update the [HA package](dashboard.md) before checking the hourly icons.
Compare the displayed time, temperature and condition for each hour
against `sensor.presto_forecast`. Check the smaller text for missing
strokes, shifted lines or flicker. The dashboard redraws changed sections
of a single buffer and has no touch controls.

To revert to 240×240, build and install `presto-dashboard-240.yaml` or use
a saved 240×240 image. Use guarded OTA for the BIN or USB BOOTSEL for the UF2.

## One-hour soak test

The [recorded results](evidence/indexed/soak-1h.json) cover 09:34:55 to
10:34:55 UTC on 27 December 2026. The board was already running the
[INDEX-4 image](evidence/indexed/images.json) when monitoring began. A
read-only observer took 361 encrypted API samples about ten seconds apart
and captured 720 USB display reports about five seconds apart.

- The frame counter advanced by 127,870 over 3,600.01 seconds of device
  uptime, averaging 35.52 Hz. The dashboard ran 3,600 update cycles.
  Neither stall counter increased. The incomplete frame count stayed at
  zero, and all framebuffer guard checks passed.
- Both sources reported a minimum free heap of 199,944 bytes and the same
  median in every ten-minute interval. No sustained loss was observed.
  These samples cannot exclude fragmentation or brief allocation failures.
- Home Assistant stayed connected. All six weather messages supplied six
  hourly slots, and all 20 rail messages reported no trains. Neither feed
  expired between updates. This run did not exercise a wet forecast or
  populated train rows.
- Median API response time was 9.17 ms. One request took 4.53 seconds at
  10:25 UTC. The USB reports spanning that delay recorded 178 more frames
  and five more update cycles in 5.01 seconds with unchanged free heap.

This test monitored counters and feed updates. It did not inspect the
physical image or test cold boots, indexed touch mapping or overnight use.
The default change is limited to the read-only dashboard.

## Hardware observations on 27 December 2026

The original 240×240 dashboard had zero latched stalls after 2,961 seconds.
The first indexed image reached 4,981 frames at 140.6 seconds with no observed
timing or pixel stalls. Encrypted OTA from that image to INDEX-2 succeeded.
The second build used 84,820 static SRAM bytes and 507,300 reported flash
bytes. Wi-Fi and the encrypted HA connection recovered. Both live feeds
arrived, including a valid empty departures board. The pause test reported
all three DMA channels idle, advanced two frames during priming, recorded
zero stall latches and resumed with intact guards.

The [60-second encrypted API check](evidence/indexed/api-resume.json)
measured 35.52 Hz and 200,680 bytes of free heap at the end. Both stall
counters and the incomplete frame count remained zero. The diagnostic
persistence value remained 10. See the filtered serial observations for
[INDEX-1](evidence/indexed/first.log) and [INDEX-2](evidence/indexed/second.log)
and the [image hashes](evidence/indexed/images.json). The first image exposed
the frame counters. The second added the non-writing resume test and reports
the colour DMA busy flag during a pause.

The longest reported dashboard draw on INDEX-2 took 68 ms. The 35.5 Hz figure
measures hardware refresh. The dashboard checks its inputs once per second
and redraws changed text. It has not been tested for full-screen animation.

The owner confirmed the INDEX-2 image looked good. Subsequent builds
replace its resolution label and reference strip with the local clock,
hourly weather icons, temperatures and a larger departures board.

The first native weather layout (INDEX-3) took up to 194 ms to redraw on
connection. INDEX-4 clears changed rectangles a row at a time in SRAM.
The maximum observed draw took 41.5 ms with live weather and a valid
empty departures list. See the [filtered serial log](evidence/indexed/weather.log)
and [one-minute API check](evidence/indexed/api-weather.json). A first check
started 4.2 seconds after reboot before HA reconnected, so it failed the
continuous connection check. The repeat with both feeds connected measured
35.52 Hz with no recorded stalls or incomplete frames. The build used 85,168
bytes of static SRAM and 582,324 reported flash bytes. Hourly weather
data came from HA. The populated train layout was checked with sample data.
