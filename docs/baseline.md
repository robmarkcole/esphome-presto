# Presto baseline

This milestone tests ESPHome's RP2350 networking and encrypted native API on
Presto. The display remains uninitialized. Touch, PSRAM, LEDs, microSD and OTA
are not enabled. See `hardware-results.md` for measured results and limitations.

## Reproduce the build

Install `uv` and use Python 3.13. The wrapper supplies PlatformIO's custom board
search directory; invoking ESPHome without it will not find `presto`.

```sh
cp secrets.example.yaml secrets.yaml
chmod 600 secrets.yaml
# Edit secrets.yaml locally. Generate a new API key with:
uv run --no-project python -c 'import secrets,base64; print(base64.b64encode(secrets.token_bytes(32)).decode())'
scripts/esphome.sh config presto-baseline.yaml
scripts/esphome.sh compile presto-baseline.yaml
```

The version pins are ESPHome 2026.10.2, Arduino-Pico 6.1.1, and
PlatformIO Raspberry Pi platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`. `requirements.lock` pins the
Python dependencies resolved on macOS/Python 3.13. Regenerate deliberately with
`uv pip compile requirements.txt --python-version 3.13 -o requirements.lock`.
The platform/framework select the ARM toolchain; its installed version is
recorded in the hardware results. This is a version-pinned build, not a claim
of bit-for-bit reproducibility across operating systems.

## Experimental board definition

No Presto Arduino-Pico variant exists in the inspected 6.1.1 release. The local
variant derives from its Pico 2 W support, with the RP2350B package selected,
48 GPIOs, eight ADC channels, I2C0 defaults on GP40/41, and 16 MiB flash.
The linker uses 512 KiB main SRAM, preserving the separate scratch banks.
The CYW43 pins match Pimoroni's board header: REG_ON GP23, DATA/IRQ GP24,
CLOCK GP29 and CS GP25. The CPU runs at the conservative Pico 2 W default
150 MHz rather than the vendor MicroPython's 200 MHz.

The inherited serial/SPI/secondary-I2C aliases are not a validated Presto
peripheral map. They must not be used to initialize peripherals without a
separate pin audit. PSRAM allocation and scanout are not provided. The local
variant is experimental and ESPHome correctly warns that the board is unknown.

Sources:

- [Pimoroni board header, pinned](https://github.com/pimoroni/presto/blob/b96a8cbe3ff0b22213141e3d3810e8217a288b89/boards/presto/presto.h)
- [Arduino-Pico Pico 2 W variant, 6.1.1](https://github.com/earlephilhower/arduino-pico/tree/6.1.1/variants/rpipico2w)
- [ESPHome RP2](https://esphome.io/components/rp2/)

## Flash and recover over USB

Before replacing existing firmware, copy its filesystem and save **all flash**
with `picotool save -a -v full-flash.bin`. Keep the backup outside Git; firmware
and filesystem images may contain private data. A backup from a different board
is not a substitute for the device's own image.

Hold BOOT while tapping RESET to enter BOOTSEL. Confirm `picotool info -a`
identifies the expected RP2350B/16 MiB device. Then:

```sh
picotool load -v -x .esphome/build/presto-baseline/.pioenvs/presto-baseline/firmware.uf2
```

To restore the original firmware **and filesystem**, enter BOOTSEL again:

```sh
picotool load --ignore-partitions -v -t bin -o 0x10000000 /absolute/path/to/full-flash.bin
picotool reboot
```

After flashing this Arduino-based baseline, an automated return to BOOTSEL was
also verified by opening USB CDC at 1200 baud, setting DTR false, and closing it.
`picotool -f` alone did not detect/reset this firmware; use the physical buttons
or a 1200-baud touch before loading another image.

Do not erase flash first. A restore overwrites the current ESPHome firmware and
any subsequent flash changes. The saved raw image requires `picotool`; it cannot
be dragged to the BOOTSEL drive as if it were a UF2. Filesystem-only copies can
also be restored with `mpremote` after reinstalling compatible MicroPython.

## Native API and Home Assistant

The firmware exposes uptime, Wi-Fi signal, free heap, loop time, reset reason,
API connection status, and a diagnostic restart button. Wi-Fi and API reboot
timeouts are disabled so a missing network/client does not cause a reboot loop.
The watchdog remains enabled. OTA is deliberately absent at this stage.

On the same network, add the device through Home Assistant's ESPHome integration
using its IP or `presto-baseline.local`, port 6053, and the encryption key in
local `secrets.yaml`. The cloud dashboard URL is a management interface;
Home Assistant itself must be able to reach the Presto on its LAN.

Use `scripts/probe_api.py` for a direct encrypted handshake, entity enumeration,
state subscription and reconnect check. It reads the key from the ignored
`secrets.yaml` and does not print it:

```sh
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/probe_api.py presto-baseline.local --seconds 60
```

Do not commit secrets, firmware binaries, raw logs containing network identifiers,
or device backups. Review and sanitize recorded evidence before publishing it.

## Controlled Wi-Fi interruption test

`presto-wifi-test.yaml` includes the baseline but raises logging to VERBOSE,
reports radio initialization, and disables Wi-Fi for five seconds 45 seconds
after each boot. It is a test image, not the normal operating configuration.
Its verbose output contains network details and can include the Wi-Fi password;
keep raw logs private. Build/flash it using the same wrapper and USB procedure,
observe the disconnect/rejoin and continuous uptime, then build and flash
`presto-baseline.yaml` to remove the deliberate interruption.

The test exercises a device-side disconnect/re-enable. It does not simulate an
AP power outage, DHCP server failure, or interruption of the router itself.
