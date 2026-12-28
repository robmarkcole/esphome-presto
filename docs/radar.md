# Local radar screensaver

[presto-radar.yaml](../presto-radar.yaml) extends the 480×480 dashboard.
During the last 15 seconds of each minute it shows observed rain on a
dark map centred on Malden Manor station. The dashed inner circle marks
50 km. The header shows **current local time**. Scans can be several
minutes older. The Presto uses a still, while the separate animated HA
camera can also show projected frames.

## How the map works

- The [480×368 basemap](../assets/malden-manor.png) lives in flash. It
  uses roads, built-up areas, water and coastlines from z8 vector tiles by
  [OpenFreeMap](https://openfreemap.org/) © [OpenMapTiles](https://openmaptiles.org/)
  with data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)
  under the Open Database License. The device makes no map tile requests.
- The map uses Web Mercator at the same scale as the integration’s 265×265
  source grid at zoom 7. At screen scale the full square is 480×480.
  The viewport crops 56 rows from the top and bottom, showing about
  202 km east to west and 155 km north to south.
- Home Assistant publishes a 200×200 PNG. The board uses 80,000 bytes for
  the RGB565 scan and composites one row at a time into the indexed display.
  It filters out neutral decorations and covers the camera’s red dot with a
  gold marker. Town labels, the clock and the legend render at panel resolution.
- The colour scale is qualitative. The [colour mapping](../components/presto_dashboard/radar.h)
  estimates relative strength from the camera’s blended Universal Blue
  colours. Faint returns may disappear and the camera’s rings, text and
  markers can obscure small patches. Use HA for the original scan and alerts.

## Home Assistant

1. Keep the [dashboard package](dashboard.md) installed. Install
   [Rain Radar Nowcast v1.6.0](https://github.com/brunocpadua/rain-radar-nowcast/releases/tag/v1.6.0)
   through HACS or copy the release’s `custom_components/rain_radar_nowcast`
   directory into HA’s `custom_components` folder. Restart Home Assistant.
   This third-party integration runs inside HA and polls every five minutes.
   It uses the [RainViewer API](https://www.rainviewer.com/api.html) for
   personal use. No API key is needed.
2. Add Rain Radar Nowcast in **Settings → Devices & services** or configure
   the existing **Malden Manor** entry. Select the station (51.385, −0.261),
   set the radius to **100 km** and turn **Show map off**. This also removes
   streets from both HA cameras. Verify `camera.malden_manor_radar` shows
   a neutral background. A coloured background can be mistaken for rain.
   The location, radius and projection must match the bundled map and
   [label positions](../components/presto_dashboard/radar_map.h).

   **Privacy** — The integration defaults to HA’s home location and marks
   the centre on the image. Choose a public landmark before enabling the
   package. Anyone who can reach the HA server can read files under
   `/local/` without signing in. Avoid personal cameras or private locations.
3. Install the [radar package](../home_assistant/presto-radar.yaml) beside
   the dashboard package. With named includes, add
   `presto_radar: !include presto-radar.yaml` under the existing
   `homeassistant.packages` mapping and put the file in the configuration
   directory. For `!include_dir_named packages`, use `packages/presto_radar.yaml`.
   If upgrading from an earlier radar demo, replace the existing package.
   The old Generic Camera can stay installed independently.
4. Check configuration and restart HA. The automation runs when the camera
   becomes available, at startup and every five minutes. It saves the
   observed PNG to `/media/presto-local-radar.png`. HA’s
   [shell command](https://www.home-assistant.io/integrations/shell_command/)
   runs FFmpeg once to scale it and atomically replace
   `http://homeassistant.local:8123/local/presto-radar-layer.png`.
   This requires FFmpeg in HA Core and writable `/media` and `/config/www`
   directories. Verify the 200×200 PNG before flashing.

## Presto

Save a private rollback BIN and UF2 first, as described in
[maintenance](maintenance.md). Use the paired node's existing Wi-Fi and API
secrets. If needed, pass `-s radar_url http://HA_LAN_IP:8123/local/presto-radar-layer.png`
before both subcommands, replacing HA_LAN_IP with your server address.

```sh
scripts/esphome.sh compile presto-radar.yaml
scripts/esphome.sh upload presto-radar.yaml --device presto-baseline.local
```

The board fetches the local PNG every five minutes when enabled.
The fingerprint includes the camera timestamp outside the visible map
so that new dry observations normally count as fresh frames.

**Radar Screensaver** turns the rotation off or on. It defaults to on at
boot and does not write flash. **Radar Visible** reports which page is active.
The regular dashboard stays in use until a frame has decoded and HA time and
the connection are available. The board suppresses an unchanged map after
45 minutes, measured from first seeing that frame since boot. This cannot
detect an already stale file immediately after a reboot. A changed frame
enables the radar page again.

To revert, flash the saved dashboard or rebuild `presto-dashboard.yaml`.
Disable the radar automation to stop scheduled snapshots. The integration
continues polling until you disable its entry in Home Assistant.

## Dark map trial on 28 December 2026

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
