# Persistence, OTA and USB recovery results

Tested on the plugged-in Presto on **2026-11-17**, retaining the SRAM display,
software-I2C touch, Wi-Fi, encrypted native API and minimal HA control.
**Guarded persistence, two encrypted OTA updates, interrupted-staging recovery,
physical BOOTSEL/USB recovery and final cold-boot persistence passed.**

Flash operations intentionally pause scanout and inhibit touch. This establishes
recovery of the combined firmware around controlled writes, not continuous panel
or API service while flash is being erased/programmed. See the
[pinned safety audit](flash-audit.md), [repeatable procedure](maintenance.md) and
[machine-readable matrix](evidence/maintenance-summary.json).

## Audit and tested configuration

`presto-maintenance.yaml` uses the same ESPHome 2026.10.2, Arduino-Pico 6.1.1,
Pico SDK 2.3.0, GCC 16.1.0 and platform pin as the preceding milestones. The board
remains RP2350B QFN80, silicon A4, 16 MiB flash; PCB revision was not read.

The audited RP2 preference and LittleFS writers mask interrupts while flash is
unavailable. SRAM display handlers alone cannot keep scanout running then. The
new guard stops only the display's PIO/DMA resources before writing, preserves
the framebuffer, and resumes/warms scanout before restoring the backlight. Touch
is cancelled and release-gated across a write. Shutdown hooks pause before the
preference flush, and OTA pauses before the backend can mount/format LittleFS.

Automatic preference sync remains disabled. Safe mode is explicitly disabled
because its direct boot-counter writes are outside this guard. Static API PSK,
no fast-connect/captive-portal/runtime provisioning and no outgoing API exclude
the other audited direct credential writers. This is a scoped configuration,
not a universal flash-write interceptor.

The pinned updater does not close its failed staging file in `_reset()`.
The OTA error path therefore stays paused and safely reboots before retrying.
The staging-interruption and successful subsequent retry tested this policy.

[Source audit hashes](evidence/maintenance-source-audit.json) and
[compiled symbols](evidence/maintenance-flash-symbols.txt) record the review.
There are no core-1 entry functions or safe-mode/runtime credential-writer
symbols in the tested ELF. The SDK flash functions and display IRQ functions
are in SRAM; no new core-1 worker, PSRAM or second framebuffer was added.

## Images and backup

A private **16,777,216-byte full flash backup**, including existing settings and
filesystem, was read and verified before enabling OTA. The original backup and
known-good UI UF2 were retained. Only [backup metadata](evidence/maintenance-backup.json)
is published; firmware/dumps contain credentials.

Revisions A and B share the functional firmware, preference format, identity and
key; the revision marker and build metadata distinguish the images. Both use
**85,088 bytes static RAM**, **514,592 bytes flash**, and a **526,904-byte OTA BIN**.
The existing framebuffer remains 115,200 SRAM bytes plus 32 guards, observed at
`0x20015820`. Runtime allocations stayed display PIO1 SM0/1 and DMA0/1, radio
PIO2 SM0 with total DMA mask `0xf`; PIO0 remained unclaimed.

[Revision A hashes](evidence/maintenance-build-A.json) and
[revision B hashes](evidence/maintenance-build-B.json) identify the tested images.
Initial A installation and final B USB recovery used `picotool load -v -x`.
The final running/configuration-default revision is **B**.

## Persistence

| Check | Observed result |
| --- | --- |
| First guarded runtime commit | 0 → 1; write portion 49,001 µs; scanout off; resumed two frames |
| First staged/shutdown flush | RAM value 2 restored after safe reboot |
| Complete rerun, runtime commit | 2 → 3; write portion 48,514 µs |
| Complete rerun, staged shutdown | RAM value 4 restored after safe reboot |
| Complete rerun, second commit/reboot | 4 → 5; write portion 49,324 µs; 5 restored |
| Held-touch commit | 5 → 6; write portion 49,271 µs; no HA request |
| Final power cycle | B restored 6; record-valid diagnostic true |

These write times exclude pause/cleanup, the additional 40 ms frame priming and
the touch release/settling gate. They are not measured total visible blackout
latencies. Every recorded runtime resume had two advancing frames, zero priming
stall latches and intact guards. All six preference `Saving` records occurred
with display scanout already paused.

The initial runner timed out awaiting the first reboot disconnect even though
the device restarted and restored value 2. Its callback had ignored expected
disconnects; handling was corrected without changing the device firmware.
A separate readback check and the full rerun then passed. The
[initial observer timeout](evidence/maintenance-initial-observer-timeout.json),
[restored-value check](evidence/maintenance-first-restart-check.json) and
[successful rerun](evidence/maintenance-persistence.json) are all retained.

## OTA and interruption

| Check | Result |
| --- | --- |
| Incorrect encryption key | Rejected before flash start; A/value 5 and existing API connection remained |
| Encrypted/gzip A → B | Success; 360,792 compressed bytes; uploader total 6.73 s |
| B post-boot | B/value 5 restored; UI/HA/API and display/touch health passed |
| Interrupted B → A staging | Loopback relay closed after 98,304 forwarded encrypted-stream bytes; upload failed as planned |
| Error recovery | Guard reported error 255 while scanout remained paused, then rebooted into existing B/value 5 |
| Encrypted/gzip retry B → A | Success; uploader total 6.65 s; A/value 5 restored |

Uploader totals cover prepare/transfer/commit, not subsequent boot-time copy,
Wi-Fi join or complete UI recovery. The relay byte count includes protocol/
encryption overhead, not just firmware payload. The one-shot relay then stopped;
the CLI's later localhost retries reported connection refused, as expected.

The updater's early/error cleanup ran while the display was still paused. The
failed stage never produced a completed OTA command and did not replace the
running image. Subsequent successful A operation and ROM byte verification
established that retry worked after reboot.

Evidence: [wrong-key rejection](evidence/maintenance-wrong-ota-key.json),
[post-B checks](evidence/maintenance-after-ota-B.json),
[relay cut](evidence/maintenance-interruption-proxy.json),
[recovered B](evidence/maintenance-after-interruption.json),
[successful retry A](evidence/maintenance-after-ota-retry-A.json), and
[sanitized uploader excerpts](evidence/maintenance-ota-uploader.log).

## Physical BOOTSEL and USB recovery

The user entered ROM BOOTSEL using the requested physical BOOT/RESET workflow
and reported **“done”**. This entry did not depend on the application's 1200-baud
USB reset handler. In ROM mode:

1. The complete **526,904-byte revision A OTA BIN** passed `picotool verify`.
2. EEPROM sector readback verified record offset 0, magic `0x50525331`, schema 1,
   counter **5**, complement and backend XOR validity.
3. The private revision B factory UF2 was loaded and verified over USB.
4. Native API then confirmed **B/value 5**, restored record and healthy UI/HA,
   display and touch diagnostics.

The initial whole-UF2 comparison reported a mismatch at **0x10080a38**, exactly
after the BIN/loadable-image end. The factory UF2 extends to the next 256-byte
boundary, **0x10080b00**, so its final block includes **200 padding bytes** beyond
the OTA payload. The UF2 and BIN agree throughout the actual BIN, and that BIN's
complete ROM comparison passed. The mismatch was outside the executable/loadable
image; it is recorded rather than described as a successful whole-UF2 comparison.
Use the actual OTA BIN or its exact address range for this check.

[USB/EEPROM verification](evidence/maintenance-usb-recovery.json) and
[post-USB B check](evidence/maintenance-after-usb-B.json) preserve the outcome.
App-only UF2 recovery preserved the preference sector; full-flash restore would
replace it. The OTA staging filesystem is not restored by an app-only UF2.

## Active touch across a write and final cold boot

The user pressed and held the normal UI control and reported **“holding”**.
While that contact was active, the diagnostic commit saved **value 6**. The API
confirmed the finger remained down, the armed gesture was cancelled, UI readiness
was release-gated, and the HA helper state/request count did not change. Scanout
resumed with two priming frames and no stall latches. The later release logged
**zero UI requests** and one cancellation.
[Held-contact evidence](evidence/maintenance-held-touch-write.json).

The user then released, waited, disconnected power for about five seconds,
reconnected and made two normal UI taps. They reported **“all good”**: no action
on the maintenance-spanning release, stable readable screen and working touches.
The final API check confirmed:

- **Revision B, persisted value 6, restored=true**;
- **two UI requests and two acknowledgements**, helper ending OFF;
- UI ready, HA connected, intact guards, zero touch-bus errors and zero pixel/
  timing stall observations.

The two final release-to-import acknowledgement times in USB logs were **16 ms**
and **14 ms**. These are not camera/panel latency measurements.
[Physical report](evidence/maintenance-physical-check.json) and
[final cold-boot/API check](evidence/maintenance-final-cold-boot.json).

## Overall trace and limits

The sanitized [USB trace](evidence/maintenance-serial.log) and
[ordering/display analysis](evidence/maintenance-flash-analysis.json) cover nine
application boot segments, ten deliberate display pauses, four guarded runtime
commits, six preference syncs, three OTA starts, two completions and the one
planned error/reboot. Display guards and active-phase stall counters passed
throughout. The observer issue and file-format padding difference are recorded
above, not concealed as device passes.

The isolated-display regression build and host UI cancellation tests passed,
including cancellation across a health/maintenance inhibit and subsequent
re-enable. Python syntax, negative trace tests, evidence parsing, image hashes
and staged secret scans also passed. No functional firmware changes were made
during the hardware matrix; only a source comment was clarified afterward.

**The RP2 preference write is not power-loss-atomic, and the boot stub installs
in place rather than providing A/B rollback.** The interrupted test cut the
network during staging; it did not cut power during preference programming or
the later boot-time image copy. Those failure modes are outside this test's
guarantee and can require USB recovery. Safe mode remains disabled. This is not
a new long-duration soak or validation of arbitrary flash writers/peripherals.

The Presto is left running the guarded **B** image with counter **6**, working
UI/touch/Wi-Fi/native API and the virtual test helper OFF. No production-device
controls or additional peripherals were enabled.
