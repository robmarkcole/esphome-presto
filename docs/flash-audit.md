# Pinned flash-write safety audit

Audited on 2026-11-17 against the installed/pinned ESPHome 2026.10.2,
Arduino-Pico 6.1.1, Pico SDK 2.3.0, GCC 16.1.0 and platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`. This applies to the supplied
`presto-maintenance.yaml`, not arbitrary components or later framework versions.

## Findings and controls

| Path | Pinned implementation | Required control |
| --- | --- | --- |
| RP2 preferences `save()` | Copies into a 512-byte SRAM cache and marks it dirty | Staging is RAM-only; keep periodic sync disabled |
| RP2 preferences `sync()` | Masks interrupts, idles the other core, erases a 4096-byte sector and programs 512 bytes | Stop display PIO/DMA before sync; inhibit/cancel touch |
| Preference reset | Erases the same sector under the same lock | Not exposed by this example; raw reset remains outside the guard |
| IntervalSyncer | Calls sync periodically and at shutdown | `flash_write_interval: never`; stop scanout before shutdown sync |
| Safe mode | Can directly save/sync its boot counter | Explicitly disabled; do not enable without extending the guard |
| ESPHome OTA start | Notifies `on_begin` before backend `begin()` | Pause before mounting/opening/formatting staging LittleFS |
| RP2 OTA backend | `Update.begin/write/end`, suppresses preference writes once begin succeeds | Flush staged preferences first, while already paused |
| LittleFS erase/program | Masks interrupts and idles the other core | Keep scanout stopped throughout OTA staging and finalization |
| OTA success | Closes image, creates OTA command file, then safe-reboots | Do not resume old scanout before installation/reboot |
| OTA error | Aborts backend before notifying `on_error` | Remain paused through cleanup, then reboot before retry |
| OTA boot stub | Copies staged image into application flash at boot, then removes its command record | Boot-time operation; app display/touch are not running yet |

The display's SRAM-resident IRQ handlers do not solve interrupt masking: the
timing FIFO and line/DMA bookkeeping still need those IRQs to execute. Running
scanout through a sector erase is therefore not supported. The intended result
is a controlled dark maintenance window followed by verified recovery, not an
uninterrupted screen or native API service during a write/update.

The Arduino-Pico updater's `_reset()` does not close the failed staging `File`.
A failed-transfer retry in the same boot is consequently avoided. The guarded
error callback schedules a safe reboot after backend cleanup; the display and
touch remain suspended until the old image boots again. This is a scoped
workaround in the pinned example, not an upstream updater fix.

## Core, memory and ownership

The non-FreeRTOS Arduino startup launches core 1 only when `setup1` or `loop1`
exists. Neither is defined in the tested ELF; no core-1 worker is added here.
The FIFO helper's `idleOtherCore()` returns immediately in single-core mode, so
the vendor-firmware custom core-1 lockout is not copied into this implementation.

The ELF places display timing/line/frame handlers and SDK flash erase/program
functions in SRAM. The new maintenance transition still runs with XIP available;
it stops only the display's own PIO1 sources/SMs and DMA channels, respecting
shared IRQ ownership. Both chained DMA channels are disabled before either is
aborted (RP2350-E5 ordering). Each recorded pause reports both display DMA channels
idle before the flash writer runs. CYW43 retains its separate PIO2/radio resources.

Compiled linker symbols locate LittleFS at **0x10eff000–0x10fff000** (1 MiB) and
EEPROM at **0x10fff000** (the final 4 KiB sector of 16 MiB flash). OTA stages its
image and command file in LittleFS. The preference sector is outside that
region. Application-only OTA/UF2 images must not overwrite the EEPROM sector.
A full-flash restore would intentionally replace it.

LittleFS may format its reserved staging region on first use. It is not offered
as general user-file storage by this example. A private, verified 16 MiB snapshot
was made before enabling the maintenance image; the original device backup is
also retained. Firmware/flash dumps contain credentials and are not published.

## Guarded runtime persistence

`presto_flash_guard` owns a versioned 16-byte record: magic, schema, counter and
counter complement, stored through the RP2 backend's positional preference slot.
The backend adds its one-byte XOR validity check. Magic/schema/complement checks
reject incompatible records; they are not cryptographic integrity or journaling.
The example keeps this the only application-written record, allocated at DATA
priority before Wi-Fi/API setup, with stable allocation order across revisions
A/B. The framework still reserves later slots for saved Wi-Fi settings and Noise
PSKs; those reservations must not be mistaken for additional guarded writers. Adding/reordering persistent components
requires a storage-layout review because RP2 slots are positional.

`Persistence Increment And Save` inhibits touch, pauses scanout, saves/syncs the
record, then restarts the existing PIO/DMA allocation. Resume resets both SMs and
FIFOs, restores the pixel loop count, re-enables both chained channels and primes
two frames with the backlight off. Priming latches are logged separately; existing
stall observations are captured before pause and are never reset to hide faults.
Normal post-resume stalls remain sticky diagnostics.

The framebuffer and guards are retained. The backlight is restored only after
frames advance and guards pass. Touch contacts are cancelled before the write;
a held contact cannot become an action after recovery. A short release/settling
gate prevents accepting contacts that span the maintenance window.

`Persistence Stage Increment` changes only the SRAM preference cache. The guard's
`on_safe_shutdown` pauses before any component's `on_shutdown` runs. Independently,
the display's HARDWARE priority stops/frees its resources before the BUS-priority
IntervalSyncer flush in the reverse shutdown order. This covers the tested safe
restart path as well as explicit runtime commits.

The backend erases before programming and is **not power-loss-atomic**. This
milestone validates completed writes and subsequent resets/power cycles; it does
not prove preservation if power fails during the preference erase/program.
A transactional journal or separate storage strategy would be additional work.

## OTA authentication, staging and recovery limits

The maintenance OTA listener uses required Noise encryption and the existing
API PSK. Generated firmware enables `USE_OTA_ENCRYPTION_REQUIRED`; no plaintext
fallback or password endpoint is added. Authentication precedes the flash-start
hook. An invalid key must leave the running image and API connection unchanged.
The PSK authenticates the uploader/transport; no secure-boot or independent
vendor-image-signature guarantee is claimed. A `.bin.signed` build filename alone
is not evidence of a cryptographic signature.

The successful uploader negotiates gzip staging and checks transfer integrity.
The boot stub copies into the application region in place; it is **not an A/B
rollback scheme**. The tested interruption is a closed TCP stream during staging,
before a valid completion/OTA command is committed. It is not a power cut during
the subsequent boot-time copy. A failure during that copy can require physical
BOOTSEL/USB recovery. Safe mode is disabled in this configuration, so USB is the
explicit fallback if the application cannot run its OTA listener.

Wi-Fi and API source also contain direct credential-save/sync paths. In this
configuration `fast_connect` and outgoing API are absent, the Noise PSK comes
from YAML, and no captive portal or `wifi.configure` action is added. The tested
ELF has no `save_wifi_sta`, runtime Noise-key update, safe-mode, `setup1` or
`loop1` definitions. Those excluded paths must be reviewed before enabling
credential provisioning or runtime key changes.

No unguarded runtime LittleFS writes, factory reset, OTA partition-table changes,
PSRAM or core-1 operations are enabled. The guard does not intercept every possible
future raw flash call. Keep those restrictions and re-audit before adding writers.

## Primary source references

- [ESPHome RP2 preferences](https://github.com/esphome/esphome/blob/2026.10.2/esphome/components/rp2/preferences.cpp), [IntervalSyncer](https://github.com/esphome/esphome/blob/2026.10.2/esphome/components/preferences/syncer.h), [safe mode](https://github.com/esphome/esphome/blob/2026.10.2/esphome/components/safe_mode/safe_mode.cpp).
- [ESPHome native OTA lifecycle](https://github.com/esphome/esphome/blob/2026.10.2/esphome/components/esphome/ota/ota_esphome.cpp), [RP2 OTA backend](https://github.com/esphome/esphome/blob/2026.10.2/esphome/components/ota/ota_backend_arduino_rp2.cpp), [application shutdown](https://github.com/esphome/esphome/blob/2026.10.2/esphome/core/application.cpp).
- [Arduino-Pico Updater 6.1.1](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/libraries/Updater/src/Updater.cpp), [LittleFS](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/libraries/LittleFS/src/LittleFS.cpp), [PicoOTA](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/libraries/PicoOTA/src/PicoOTA.h), [boot stub](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/ota/ota.c), [core startup](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/cores/rp2040/main.cpp), [core lockout helper](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/cores/rp2040/RP2040Support.h).

Local-source hashes, compiled symbols and actual hardware results accompany the
[maintenance results](maintenance-results.md).
