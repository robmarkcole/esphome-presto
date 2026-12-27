# Local radar screensaver

[presto-radar.yaml](../presto-radar.yaml) extends the 480×480 dashboard.
The map appears for the last 15 seconds of each minute. It centres on
Malden Manor station with rings at 10, 25 and 50 km. The clock in the
header is current local time. The smaller timestamp on the map is the
observation time. The Presto uses the latest observed still. The separate
animated camera in HA can also include projected frames.

## Home Assistant

1. Keep the [dashboard package](dashboard.md) installed. Install
   [Rain Radar Nowcast v1.6.0](https://github.com/brunocpadua/rain-radar-nowcast/releases/tag/v1.6.0)
   through HACS or copy the release’s `custom_components/rain_radar_nowcast`
   directory into HA’s `custom_components` folder. Restart Home Assistant.
   This third-party integration runs inside HA and polls every five minutes.
   It uses the [RainViewer API](https://www.rainviewer.com/api.html) for
   personal use and [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)
   for the basemap. No API key is needed.
2. Add Rain Radar Nowcast in **Settings → Devices & services**. Name it
   **Malden Manor**, select the station (51.385, −0.261), set the radius to
   **50 km** and enable **Show map**. This is the smallest supported radius.
   Verify `camera.malden_manor_radar` and `camera.malden_manor_radar_loop`.
   If you choose a different location, adjust the camera ID in the package
   and the header in the firmware.

   **Privacy** — The integration defaults to HA’s home location and marks
   the centre on the image. Choose a public landmark before enabling the
   package. Anyone who can reach the HA server can read files under
   `/local/` without signing in. Avoid personal cameras or private locations.
3. Install the [radar package](../home_assistant/presto-radar.yaml) beside
   the dashboard package. With named includes, add
   `presto_radar: !include presto-radar.yaml` under the existing
   `homeassistant.packages` mapping and put the file in the configuration
   directory. For `!include_dir_named packages`, use `packages/presto_radar.yaml`.
   If upgrading from the national map, replace the existing package.
   The old Generic Camera can stay installed independently.
4. Check configuration and restart HA. The automation runs when the camera
   becomes available, at startup and every five minutes. It saves the
   observed PNG to `/media/presto-local-radar.png`. The built-in
   [FFmpeg Camera](https://www.home-assistant.io/integrations/camera.ffmpeg/)
   scales and sharpens the map and boosts contrast for the indexed palette.
   Keep `-pix_fmt yuvj420p` for compatibility with the board’s JPEG decoder.
   Verify `camera.presto_radar_frame` and the output at
   `http://homeassistant.local:8123/local/presto-local-radar.jpg`.
   This requires writable `/media` and `/config/www` directories.

## Presto

Save a private rollback BIN and UF2 first, as described in
[maintenance](maintenance.md). Use the paired node's existing Wi-Fi and API
secrets. If needed, pass `-s radar_url http://HA_LAN_IP:8123/local/presto-local-radar.jpg`
before both subcommands, replacing HA_LAN_IP with your server address.

```sh
scripts/esphome.sh compile presto-radar.yaml
scripts/esphome.sh upload presto-radar.yaml --device presto-baseline.local
```

The board fetches the local JPEG every five minutes when enabled.
The 208×208 RGB565 image takes 86,528 bytes and is drawn at 416×416
in the indexed SRAM framebuffer. The panel keeps its native resolution.
The animation remains available in HA. The board shows a single still
to limit memory use.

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

## Local map trial on 27 December 2026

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
