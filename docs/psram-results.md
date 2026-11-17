# PSRAM and native-resolution investigation — 2026-11-17

**Decision:** PSRAM qualification can coexist with the working 240×240 SRAM
display, touch, Wi-Fi and encrypted native API. Native 480×480 direct PSRAM DMA
failed and is not accepted. The device was returned to SRAM scanout.

## Setup and scope

The same plugged-in RP2350B A4 Presto was tested with ESPHome 2026.10.2,
Arduino-Pico 6.1.1, SDK 2.3.0, GCC 16.1.0 and the existing pinned platform.
The existing encrypted API identity, virtual HA helper and scoped automation
were retained. PSRAM CS is GP47; the framework detected **8,388,608 bytes**.
The diagnostic covers a separate **2,097,152-byte allocation**, not all 8 MiB.
CPU remained 150 MHz; framework PSRAM timing gives a 75 MHz QMI clock without
an override. No core 1, global external heap routing or new unguarded writer
was enabled. A private verified maintenance-B USB recovery UF2 was kept before
building; firmware and raw logs remain private because they contain credentials
or network identifiers.

## Negative tests and fixes

| Trial | Measured result | Outcome |
| --- | --- | --- |
| Cached writes / uncached verification, allocation after display startup | 12 mismatching words on a 2 MiB pass; one timing stall window | Rejected. Use uncached payload access in both directions and allocate before scanout. |
| Native 480×480 RGB565, uncached PSRAM DMA | 25 scan reports over 120.105 seconds; 6,374 pixel stall windows, zero timing stalls, guards always OK; 23.54–23.80 Hz | Rejected. User saw flicker/corruption/displaced lines. |
| Corrected PSRAM test with 240×240 SRAM scanout | See final observations below | Retained as the qualification configuration. |

A stall window counts a latched FIFO fault seen by the main loop, not each
individual missed pixel. The first integrity result is consistent with RP2350's
write-back cache leaving dirty data uncommitted; subsequent uncached tests
separate actual external-memory checks from cache hits.

The full-resolution trial used a 460,800-byte framebuffer at uncached address
`0x15210a30`, 480 separate rows, 240 DMA words per row, timing divider 12,
pixel divider 6 and a 6.25 MHz pixel clock. This is already slower than the
normal 15 MHz scanout. It still starved the pixel FIFO. Initial full-screen
rendering took up to 215,107 µs. This was a diagnostic trial, not a supported
panel timing or a successful full-resolution UI.

The native-resolution API observer captured 11 encrypted RPC/state snapshots
before the intentional USB rollback interrupted it (its final report records
`TimeoutError`; this is not a passing observation). Its final complete snapshot
showed 18 downs, 53 moves and 18 ups, zero touch bus errors and zero HA requests.
Touch events therefore continued, while UI health gating blocked commands after
scanout faults. The user's report was: “I do see flicker, corruption or displaced
lines. tapping appears to make no difference”.

## Flash, recovery and interaction regression

- The corrected SRAM configuration passed guarded persistence from value 6 to 9,
  including two software restarts and both runtime commits. Commit times were
  49,080 and 46,728 µs; both DMA channels were idle before writes and resume
  priming reported no FIFO latches.
- An encrypted same-image OTA completed in 7.992 seconds, with plaintext fallback
  disabled. Display DMA/PIO remained paused from OTA begin through reboot.
- The user then tested the UI before and after a five-second unplug/reconnect,
  answering “recovered OK” to the requested stable-screen and two-taps-per-boot
  sequence. Actual request/acknowledgement evidence is retained in the serial log.
- A further guarded write during a memory pass checks PSRAM data and QMI recovery
  without a reboot. Counter 9→10 was committed in 46,665 µs while scanout was
  paused, and the next complete memory pass still had zero errors. Resume priming
  again had zero latches.
- USB BOOTSEL entry via the 1200-baud software path then verified all **535,564
  bytes** of the OTA-installed BIN, read back persisted counter **10** with valid
  complement/backend XOR, and rebooted the same image. The physical BOOT button
  sequence was not repeated in this milestone. The post-USB encrypted API check
  confirmed restored value 10 and healthy display/UI state. A further 45-second
  encrypted API observation after that reboot passed with a new complete 2 MiB
  memory pass, zero errors/stalls, and maximum RPC latency 16.627 ms.

## Final combined observation

After the user-confirmed cold boot, a **180-second encrypted API observation**
passed with 18 RPC/state snapshots (first/last reported uptime 51.123/221.123 s).
The 2 MiB test completed **three full passes with zero errors**, including the
pass spanning the runtime flash write. All samples had zero pixel/timing stalls,
zero touch-bus errors and zero UI timeouts; guards stayed intact. The two UI
requests after the cold boot both received real HA acknowledgements and the
helper ended OFF. Minimum measured heap was **313,296 bytes** and maximum
observed RPC latency was **36.351 ms**. No unintended API disconnect occurred.

Serial scan reports in that cold-boot segment span **227.148 seconds**, with
56.65–56.98 Hz between reports and zero active FIFO stalls throughout. The
largest render time was 27,040 µs. The test's largest 1 KiB chunk took 585 µs;
its 960-byte copies took 37–134 µs, and the three 480-row copy totals were
18,864 / 18,747 / 18,773 µs. These timings include interruptions by live scanout
and other firmware work; they are measurements, not worst-case guarantees.

The PSRAM test remains active on the plugged-in Presto with **240×240 SRAM
scanout**, touch, Wi-Fi, the encrypted native API and guarded maintenance. Native
480×480 is not enabled. No additional one-hour soak is claimed.

## Build and resource checks

The installed qualification build uses 87,368 bytes of static SRAM and 523,248
reported flash bytes. The 2 MiB test allocation and 115,200-byte SRAM framebuffer
are dynamic, so the build's static PSRAM report is zero. The SRAM framebuffer is
`0x20016188`. Shared PIO1 SM0/1 and DMA0/1 remain the display resources; CYW43
uses PIO2 SM0 and DMA2/3. PSRAM adds QMI CS1 and main-loop work, no PIO or DMA
channels. Main timing/line handlers were verified in SRAM by ELF symbols.

The default PSRAM-disabled maintenance configuration also compiled successfully
(85,128 bytes static SRAM / 514,880 reported flash bytes). Existing host gesture
tests passed. Python syntax and Git whitespace checks passed. No existing
one-hour-soak result is reused as a PSRAM soak: this milestone has its own short
qualification observations, and 480×480 needs a new soak after its scanout
architecture passes basic tests.

## Safe path forward

[The implementation audit](psram.md) proposes native 480×480 indexed SRAM
scanout, with a SRAM palette and a separately audited vendor-style palette
expansion path. At 230,400 bytes, that framebuffer fits the measured memory
budget much better than full RGB565 SRAM. PSRAM can supply assets outside the
continuous scanout path. This proposal is not yet implemented or hardware-proven.

The measured 960-byte copy times also exceed a 35.33 µs line deadline at the
normal 15 MHz pixel clock, so a simple per-line PSRAM-to-SRAM ISR copy is not an
accepted substitute. Future buffering needs explicit ownership and worst-case
refill tests. Until then, the working configuration remains 240×240 SRAM.

## Evidence

Sanitized evidence is in [evidence/psram](evidence/psram): serial reports and their
analysis, API snapshots (including the failed experiment), persistence/OTA/USB
checks, user observations and image/source hashes. No firmware, API key, Wi-Fi
credentials or raw network logs are published. Re-run `scripts/analyse_psram_log.py`
on `serial-sanitized.log` to reproduce the segment summaries.
