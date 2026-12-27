# UK radar screensaver trial

[presto-radar.yaml](../presto-radar.yaml) extends the 480×480 dashboard.
It shows the latest available UK and Ireland radar frame for the last
15 seconds of each minute. The clock is local time.
The timestamp embedded in the map is the radar observation time in UTC.
The map covers the region at a fixed zoom. It shows recent observations,
which can lag the weather outside.

## Home Assistant

1. Keep the [dashboard package](dashboard.md) installed. Add a
   [Generic Camera](https://www.home-assistant.io/integrations/generic/)
   named UK Rain Radar with this **Still image URL** and no credentials or
   stream. Leave **Limit refetch to URL change** disabled.

   ```text
   https://www.weatherdata.ie/data/metoffice_radar/metoffice_radar_animation.gif
   ```

2. Confirm the preview animates. Check that the entity is
   `camera.uk_rain_radar`. Install the [radar package](../home_assistant/presto-radar.yaml)
   alongside the dashboard package. For individually named includes, add
   `presto_radar: !include presto-radar.yaml` under the existing
   `homeassistant.packages` mapping and place the file in the configuration
   directory. For `!include_dir_named packages`, use `packages/presto_radar.yaml`.
3. Check configuration and restart Home Assistant. The automation runs at
   startup and every five minutes. It snapshots the GIF to
   `/media/presto-radar.gif`. The built-in [FFmpeg Camera](https://www.home-assistant.io/integrations/camera.ffmpeg/)
   reverses the frames so its snapshot starts at the newest observation.
   Keep `-pix_fmt yuvj420p` for compatibility with the board's JPEG decoder.
   Check the entity ID `camera.presto_radar_frame` and the output at
   `http://homeassistant.local:8123/local/presto-radar.jpg`.

The package expects writable HA media and `/config/www` directories. Files under
`/local/` can be read without authentication by anyone able to reach that HA
server. Use this only for the public weather map. Keep personal cameras and
credentials out of this path. The board makes a local HTTP request every five
minutes while enabled. No HA token or extra weather account is required.

## Presto

Save a private rollback BIN and UF2 first, as described in
[maintenance](maintenance.md). Use the paired node's existing Wi-Fi and API
secrets. If needed, pass `-s radar_url http://HA_LAN_IP:8123/local/presto-radar.jpg`
before both subcommands, replacing HA_LAN_IP with your server address.

```sh
scripts/esphome.sh compile presto-radar.yaml
scripts/esphome.sh upload presto-radar.yaml --device presto-baseline.local
```

The 192×210 RGB565 image takes 80,640 bytes and is drawn at 384×420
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
Disable the radar automation to stop scheduled camera requests.

Source and attribution are embedded in the [Weatherdata.ie radar](https://www.weatherdata.ie/radar.php)
map. British Crown copyright, Met Office. Weatherdata.ie rendered overlays
are available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
The snapshot selects the last frame and changes its size and encoding.

## Hardware trial on 27 December 2026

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
