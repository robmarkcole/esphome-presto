# Animated local radar screensaver

[presto-radar.yaml](../presto-radar.yaml) extends the 480×480 dashboard.
The radar stays on while fresh data is available. **Tap anywhere** to see
the weather and departures. The animation resumes 60 seconds after the
last tap. Home Assistant's **Show Dashboard** button runs the same action.
Turn off **Radar Screensaver** for a permanent dashboard until the next
boot. **Radar Visible** reports the active page.

The map opens on the latest observation, then plays seven scans from
oldest to newest in ten-minute increments. Each step lasts about 650 ms.
The latest scan pauses for two seconds. **Scan** gives the observation
time in London and the larger clock shows the current time. The gold
segment below the map tracks playback. The loop excludes forecasts.

## Home Assistant

1. Keep the [dashboard package](dashboard.md) installed. Install
   [Rain Radar Nowcast v1.6.0](https://github.com/brunocpadua/rain-radar-nowcast/releases/tag/v1.6.0)
   through HACS or copy the release’s `custom_components/rain_radar_nowcast`
   directory into HA’s `custom_components` folder. Restart Home Assistant.
   This third-party integration polls the [RainViewer API](https://www.rainviewer.com/api.html)
   every five minutes for personal use. No API key is needed.
2. Configure **Malden Manor** at the public station (51.385, −0.261),
   **100 km** radius, **Show map** off. Both HA cameras lose the street map.
   Keep the integration's supplied DejaVu Sans font and HA's London time zone.
   Verify that `camera.malden_manor_radar_loop` has a neutral background and
   `sensor.malden_manor_minutes_until_rain` has a `radar_time` attribute.
   The sensor state itself can be unknown when no rain is expected.
3. Copy [presto_radar_loop.py](../home_assistant/presto_radar_loop.py) to
   `/config/presto_radar_loop.py`. It uses Python 3 and Pillow inside HA Core.
   Install the [radar package](../home_assistant/presto-radar.yaml) beside
   the dashboard package. With named includes add
   `presto_radar: !include presto-radar.yaml` under the existing
   `homeassistant.packages` mapping and put the file in the configuration
   directory. For `!include_dir_named packages`, use `packages/presto_radar.yaml`.
   Replace the earlier package if upgrading.
4. Check configuration and restart HA. **Presto refresh radar** saves the
   GIF to `/media/presto-radar-loop.gif` and runs the helper through HA's
   [shell command](https://www.home-assistant.io/integrations/shell_command/).
   Verify `http://homeassistant.local:8123/local/presto-radar-loop.png`
   exists. It is a packed 40×869 PNG for the board and looks like coloured
   stripes in a browser. Use the HA camera to view the actual weather.
   This requires writable `/media` and `/config/www` directories.

**Privacy** — Anyone who can reach HA can read `/local/` without signing in.
Use only the public station's weather layer. The position, radius and map
projection must match the fixed map in the firmware.

## Presto

Save a private rollback BIN and UF2 first, as described in
[maintenance](maintenance.md). Use the paired node's existing Wi-Fi and API
secrets. If needed, pass `-s radar_url http://HA_LAN_IP:8123/local/presto-radar-loop.png`
before both subcommands, replacing HA_LAN_IP with your server address.

```sh
scripts/esphome.sh compile presto-radar.yaml
scripts/esphome.sh upload presto-radar.yaml --device presto-baseline.local
```

The board fetches the loop every five minutes while enabled. It falls back
to the dashboard without HA, a valid clock or a valid loop, including when
the newest scan is at least 45 minutes old. The switch and idle timer do
not write to flash. Rebuild `presto-dashboard.yaml` to remove the radar
and touch controls. Disable the automation to stop snapshots and disable
the integration entry to stop polling.

## Rendering and limitations

- HA matches the GIF's rendered time and “radar” caption to seven consecutive
  observations ending at `radar_time`. A missing frame or a change in the
  integration's font, caption, timing or image layout can prevent updates.
  The encoder leaves the last complete file in place on failure.
- HA crops and scales each scan to 160×124, filters the grey decorations and
  packs two relative intensity values per byte. Each RGB565 word carries
  four values. The decoder stores seven scans and a header in 69,520 bytes.
  Weak returns may disappear and camera markings can obscure small patches.
  Use the integration for the original observations and alerts.
- The [labelled map](../assets/malden-manor.png) and
  [label mask](../assets/radar-labels.png) live in flash. The mask protects
  the DM Sans labels and marker from the moving rain. A single 480-byte
  row suffices to composite into the native indexed framebuffer.
- The map uses Web Mercator matching the integration's 265×265 grid at
  zoom 7. It shows about 202 km east to west and 155 km north to south.
  The inner ring marks 50 km around Malden Manor. Roads, built-up areas,
  water and coastlines come from z8 vector tiles by
  [OpenFreeMap](https://openfreemap.org/) © [OpenMapTiles](https://openmaptiles.org/)
  with data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)
  under the Open Database License. No map tiles are fetched at runtime.

## Animation trial on 28 December 2026

The paired Presto running `INDEX-RADAR-5` passed a
[165-second API check](evidence/indexed/animated-radar-check.json).
Panel scanout averaged 35.53 Hz with intact guards, zero stalls, zero
incomplete frames and 79,960 bytes of free heap at the end. The first
6,920-byte PNG took 388 ms to fetch and decode. ESPHome logged slow
operations during decoding (219 ms) and map entry (103 ms).

Serial logs confirmed playback from 06:40 to 07:40 in ten-minute steps.
HA recorded 68 seconds of uninterrupted radar before **Show Dashboard**
was pressed and a return to radar after 60.1 seconds. The FT5x06 reported
vendor ID 0x11 with zero bus errors during the logged frames. This test
exercised the shared wake action through HA. Physical touch and longer-term
memory stability across board downloads remain unverified.

## Earlier dark still trial on 28 December 2026

The paired Presto running `INDEX-RADAR-4` passed a
[105-second API check](evidence/indexed/dark-radar-check.json) at 35.52 Hz.
The framebuffer guards stayed intact. Both stall counters and the incomplete
frame count stayed at zero. Free heap ended at 70,920 bytes.

The first live PNG (19,298 bytes) took 669 ms to fetch and decode. Its
RGB565 fingerprint (`d4a8e766`) matched a local render with rain near Luton
and Crawley. The board logged two map draws and two dashboard returns.
HA recorded a full 15-second rotation after the initial download.

ESPHome logged slow operations during PNG processing (up to 222 ms)
and drawing (167 ms). Scanout continued. This short test did not cover
a second board download or long-term memory stability.

## Earlier light map trial on 27 December 2026

The [previous firmware](https://github.com/robmarkcole/esphome-presto/tree/2696c05896e617e6b225a6e72bf31d33de503bf7)
used the integration’s own street map at a 50 km radius and a 208×208 JPEG.

The paired Presto running `INDEX-RADAR-3` passed a
[95-second API check](evidence/indexed/local-radar-check.json) with live HA
data. The panel scanned at 35.52 Hz. The framebuffer guards stayed intact,
both stall counters and the incomplete frame count stayed at zero, and
free heap ended at 70,008 bytes. Across six cycles HA recorded the radar
page switching on and returning to the dashboard 15 seconds later.

The first 18,065-byte JPEG took 437 ms to download and decode. The board
drew the same frame as a local decode of HA's snapshot (`b5b64de3`).
ESPHome reported slow operations during image processing (205 ms)
and a display update (56 ms). Scanout continued during both.

A second [185-second check](evidence/indexed/local-radar-refresh.json)
covered the scheduled five-minute refresh. HA served the same dry scan.
The Presto fetched and decoded it again in 436 ms. Scanout held at
35.52 Hz with zero stalls or incomplete frames and 69,960 bytes free at
the end. A change of observation, rain visibility and longer-term memory
stability still need testing with this configuration.

## Earlier UK-wide map trial on 27 December 2026

The [previous configuration](https://github.com/robmarkcole/esphome-presto/tree/181dd96f769c83c54a2df73885467c51a5369d2f)
used [Weatherdata.ie](https://www.weatherdata.ie/radar.php) and Generic Camera.
The results below apply to that setup.

On the paired Presto, `INDEX-RADAR-2` passed a
[330-second API check](evidence/indexed/radar-check.json) with live HA data.
The sampled frame and uptime counters gave 35.52 Hz, with zero pixel or
timing stalls, zero incomplete frames and intact framebuffer guards.
Free heap ended at 84,088 bytes. Switching the screensaver off during the
radar page returned to the dashboard. Re-enabling it restored the map.

Two downloads of the same 8,063-byte JPEG completed in 286 and 284 ms.
The first decode occupied the foreground for about 200 ms. The longest
display update took 53.4 ms, down from 211 ms with per-pixel rectangles.
ESPHome logged slow-operation warnings while scanout continued.
The test covered one scheduled refetch. Longer-term memory stability and
a change of observation on the board remain unverified.
