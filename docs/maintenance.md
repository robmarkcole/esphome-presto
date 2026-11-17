# Guarded persistence, OTA and USB recovery

Use `presto-maintenance.yaml` for the audited flash-write paths on top of the
minimal HA touch UI. Read the [pinned safety audit](flash-audit.md) first and
[recorded hardware results](maintenance-results.md) before treating it as tested.

The display, touch, Wi-Fi, native API and virtual-helper control operate normally
between maintenance operations. **Flash writes intentionally pause scanout and
inhibit touch.** OTA also occupies the foreground and reboots; continuous UI/API
service during an update is not promised. A short commit blanks the backlight,
writes, primes two frames and restores it. OTA keeps the old display paused until
reboot, including error cleanup.

## Configuration restrictions

- Keep the pinned toolchain, SRAM framebuffer and single-core/non-FreeRTOS setup.
- Keep `preferences.flash_write_interval: never` and `safe_mode.disabled: true`.
  The guard rejects configuration that enables either automatic sync or safe mode.
- Keep static Wi-Fi/API credentials and the same preference-slot allocation order.
  No runtime credential provisioning, captive portal, factory-reset action, raw
  LittleFS writes or other unguarded flash writer is included.
- Keep all three OTA lifecycle hooks. `on_begin` pauses before backend/filesystem
  work. `on_end` stays paused through installation. Error/abort reboots before retry.
- OTA uses required Noise encryption with the existing ignored API PSK. There is
  no new plaintext/password listener and no key needs to be pasted into chat.

The example's preference record is placed before the later framework Wi-Fi/PSK
reservations. Changing component allocation order or enabling new persistent
components needs a storage-layout review. This is not a global interceptor for
all possible flash calls.

## Build and initial USB install

Preserve a known-good private UF2 and a verified full flash backup before the
first install. The images and flash/EEPROM dumps contain credentials. Keep them
out of Git. The existing original backup remains an independent rollback option.

The configuration defaults to revision **B**. Revision **A** changes only the
reported maintenance marker, providing a distinct OTA test image with the same
record schema, identity and encryption key.

```sh
scripts/esphome.sh -s maintenance_revision A compile presto-maintenance.yaml
# Preserve firmware.uf2 and firmware.bin privately as revision-A.* before rebuilding.
# Enter BOOTSEL using BOOT+RESET or the tested 1200-baud USB path, then:
picotool load -v -x /private/path/revision-A.uf2

scripts/esphome.sh compile presto-maintenance.yaml
# Preserve the resulting B UF2/bin privately too.
```

The shared output directory is `.esphome/build/presto-baseline/.pioenvs/presto-baseline/`.
Rebuilding baseline/UI configurations can overwrite it. Always identify the exact
image and configuration before uploading. No OTA bootloader/partition-table
update is part of this test.

## Persistence checks

The diagnostic controls operate on a dedicated test counter, not the HA helper:

- **Persistence Increment And Save** increments and commits with scanout stopped.
- **Persistence Stage Increment** changes only the SRAM preference cache. A safe
  **Restart** flushes it after the shutdown guard stops the display.
- **Persistence Value**, **Persistence Restored**, **Persistence Commits** and
  **Last Persistence Write Time** expose the outcome. Commits/write time are
  per-boot diagnostics; `Restored` describes loading the record at boot.

```sh
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/test_maintenance.py presto-baseline.local --test persistence --output /private/path/persistence.json
```

This performs two explicit commits and two safe restarts, including one staged
shutdown flush. It increments the starting counter by three and records all
snapshots. Before repeating, account for the current value rather than assuming
an erased device. Verify a cold power cycle separately after the completed writes.

An erase-then-program preference sector is not power-loss-atomic. No claim is
made that an in-progress commit survives a power cut.

## OTA checks

```sh
scripts/esphome.sh upload presto-maintenance.yaml --device presto-baseline.local --file /private/path/revision-B.bin
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/test_maintenance.py presto-baseline.local --expect-revision B --expect-value 5 --output /private/path/after-ota.json
```

Adjust the expected value to the one actually committed. Successful upload alone
is not enough: verify the new marker, persisted counter, guards, zero active
stall/bus errors, advancing frames, HA import and UI readiness after reboot.
The CLI negotiates encrypted/gzip transfer; the tests use the pinned matching
uploader. An incorrect PSK must fail authentication before a guarded flash start.

The controlled interrupted-transfer test uses a loopback-only TCP relay:

```sh
# Terminal 1: forward one connection, close after an encrypted upload prefix.
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/interrupt_ota_proxy.py presto-baseline.local --output /private/path/cut.json
# Terminal 2: the YAML listener port remains 2040; the relay binds localhost:2040.
scripts/esphome.sh upload presto-maintenance.yaml --device 127.0.0.1 --file /private/path/revision-A.bin
```

The failed upload is expected. The relay stops after one connection, so the CLI's
later retries to localhost may report connection refused. Verify the old revision
and persisted value after the guard's reboot, then retry directly against the
Presto. Do not retry while the same failed updater instance is still running.
This test interrupts **staging**, not power during the boot-time in-place copy.

## USB recovery and final physical checks

1. Use physical **BOOT+RESET**, or hold BOOT while reconnecting power. This tests
   ROM entry independently of the application's USB reset handler.
2. Confirm `picotool info`. Optionally verify the OTA-installed image with
   `picotool verify /private/path/revision-A.bin` and read back the EEPROM sector
   privately before loading the recovery image.
3. Load/verify the known-good B UF2 using `picotool load -v -x`.
4. Verify B, the retained counter, API/HA, display guards and touch-bus health.
5. Unplug for about five seconds, reconnect, and check the counter/UI again.
   Confirm readable/stable screen and two real touch actions through HA.

The EEPROM sector is 0x10fff000–0x11000000; app-only UF2 recovery preserves it.
The final factory-UF2 block has padding beyond the OTA BIN payload; after OTA,
compare the actual BIN (or its exact address range), not unused UF2 padding.
A full 16 MiB restore replaces that state. Firmware-only USB recovery does not
restore or remove the reserved staging filesystem.

Safe mode is intentionally disabled; the boot stub is not A/B rollback. A failure
during in-place installation may require this physical USB path. Re-audit before
enabling automatic writers, safe mode or new peripherals.
