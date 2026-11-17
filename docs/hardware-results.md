# Baseline hardware results — 17 November 2026

The Wi-Fi/native-API baseline was compiled and flashed on a physical Pimoroni
Presto. Display, touch, PSRAM, LEDs, microSD and OTA were not enabled or tested.

## Hardware and build

| Item | Recorded value |
| --- | --- |
| MCU | RP2350B, QFN80, silicon revision A4 |
| PCB revision | Not read from the board |
| Flash | 16 MiB, reported by boot ROM/picotool |
| Original firmware | Pimoroni MicroPython 1.26.0, `feature/presto-wireless-august-2025`, built 2025-08-18; SDK 2.1.1 |
| Build host | macOS on Apple Silicon; Python 3.13.9 |
| ESPHome | 2026.10.2 |
| PlatformIO Core | 6.2.0 |
| Raspberry Pi platform | `5d4561a05e3b212660ac6fdd3fbfb328d1988aa1` |
| Arduino-Pico | 6.1.1, package `1.60101.0` |
| Pico SDK bundled in framework | 2.3.0 |
| ARM toolchain | GCC 16.1.0, package `5.160100.260719`, toolchain commit `78c24be` |
| CPU | 150 MHz; one application core; no display scanout |
| Linker main SRAM | 512 KiB; scratch banks kept separate |
| PSRAM allocation | 0 bytes |
| Final baseline static RAM | 80,052 / 524,288 bytes |
| Final baseline flash use | 433,628 / 15,724,544 bytes available for sketch |
| Flash layout | Framework-selected 1 MiB filesystem and final 4 KiB EEPROM/preferences sector; sketch occupies the preceding region |

The local board variant is deliberately narrow: it validates this SRAM-only
networking baseline, not arbitrary Presto peripherals. See [baseline.md](baseline.md)
for its source, pin assumptions, licenses and exact commands.

## Backup and recovery

- All 34 filesystem files were copied with mpremote 1.29.0. Each local file's
  SHA-256 matched the hash calculated on the original MicroPython device.
- All 16,777,216 flash bytes were saved with host picotool 2.3.1 using
  `save -a -v`; complete read-back verification passed.
- Backup files, firmware identity, checksums and restore instructions are stored
  outside this repository in a private local backup folder.
- Programmatic entry to BOOTSEL from MicroPython was demonstrated. From the
  Arduino baseline, 1200-baud USB CDC with DTR false was demonstrated, followed
  by verified USB writes and successful execution. `picotool -f` alone did not
  detect/reset the running Arduino firmware.
- A complete write/restore of the original 16 MiB backup has **not** been tested.
  Backup verification and successful baseline flashing do not prove that full
  restoration works. Physical BOOT+RESET remains the documented fallback.

## Network and API evidence

- Wi-Fi associated and received a DHCP address after using the correct local
  credentials. Credentials are kept in ignored `secrets.yaml`.
- A separate test image deliberately disabled Wi-Fi at 45 seconds and enabled
  it five seconds later. Serial logs showed disconnect/rejoin. The encrypted
  API client reconnected; uptime advanced from 43.651 seconds before the gap to
  73.651 seconds afterward, demonstrating no reboot during this test.
- That test image's connected free heap was 438,936–439,800 bytes. Its raw
  VERBOSE logs are private because they include network details and passwords.
  The published [API state evidence](evidence/wifi-reconnect-api.json) excludes
  network addresses and credentials.
- The final baseline was built/flashed afterward, removing the deliberate
  Wi-Fi interruption and restoring DEBUG logging. Its USB log reported an
  initial free heap of 443,248 bytes.
- An incorrect native API encryption key was rejected with
  `InvalidEncryptionKeyAPIError`; see [result](evidence/wrong-key.json).

The final baseline passed four encrypted API sessions over approximately 120
seconds, including a 60-second initial observation, two requested restarts,
and a client disconnect/reconnect without another restart. All six diagnostic
states published valid values and uptime advanced. Both requested restarts
reset uptime; the later client reconnect preserved uptime. See
[final baseline API evidence](evidence/baseline-api.json).

Across those sessions, free heap was 441,232–443,144 bytes, RSSI was -75 to
-73 dBm, and reported maximum loop time samples ranged from 17 to 819 ms
(including startup/network activity). This does not establish a latency bound.
After the requested restarts, the reset-reason entity reported
`Power-on reset|Watchdog timeout`. Arduino-Pico's `RP2040::reboot()` calls
`watchdog_reboot(0, 0, 10)`, so that string is consistent with these intentional
restarts; it should not be silently rewritten as a software-reset label.

## Home Assistant and cold boots

Home Assistant Core 2026.11.2 discovered the device through the existing ESPHome
integration and paired using the device encryption key. The device page was
then inspected: all six
states were visible, API Connected was Connected, and the diagnostic Restart
button was available. At that observation it showed 441,272 bytes free heap,
31 ms loop time, -73 dBm Wi-Fi signal and `Power-on reset`.

The user performed two USB power cycles. Home Assistant's activity list showed
successful reconnections at 10:30:51 and 10:31:31 local time on 17 November,
each with `Power-on reset`. This verifies Home Assistant recovery after both
reported cold boots, rather than treating the two earlier API-triggered
restarts as power cycles. See [sanitized UI observations](evidence/home-assistant.json).

A direct encrypted API check was also run after the cold boots while Home
Assistant remained paired. Its result is recorded in
[post-cold-boot API evidence](evidence/cold-boot-api.json).

## Limits

The reconnect test used device-side Wi-Fi disable/enable. An AP power outage,
router restart, DHCP failure and prolonged outage have not been tested.
An API-client disconnect/reconnect does not restart Home Assistant itself.
This is a short baseline check, not an endurance claim. The one-hour soak
planned for simultaneous display/network operation remains a later milestone.
Persistence/flash-write behavior with a display running and OTA recovery remain
untested. The current screen is intentionally uninitialized.
