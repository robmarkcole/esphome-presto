# Assist status POC — hardware results, 2026-11-17

The read-only voice status POC runs on the plugged-in Presto using the accepted
**240×240 SRAM RGB565** display, touch, Wi-Fi and encrypted native API. PSRAM and
on-device audio processing are disabled. The hardware and toolchain pins remain
unchanged. This is functional POC evidence, not upstream acceptance or a
24-hour endurance qualification.

## Real source and interaction evidence

An authenticated Home Assistant UI lookup found **Home Assistant Voice 09482b**
in **Office**, with entity
`assist_satellite.home_assistant_voice_09482b_assist_satellite`, initially `idle`.
The device subscribes to that entity through the existing native API integration.
No helper automation, HA permission change or custom integration was added.

On firmware **VOICE-1**, serial logs captured **six complete real interactions**:
listening → processing → responding → idle. All four source states arrived in
each cycle. Home Assistant's visible activity history independently showed those
six cycles, ending idle at 16:10:42 Europe/London. No states were injected and no
voice actions were triggered by the observer.

The drawing code produced six LISTENING, four THINKING, six SPEAKING and seven
READY paints, including the initial idle import. Two processing imports were
superseded before the next 50 ms drawing callback; their import numbers are
listed in the analysis. The display follows the latest true state rather than
replaying a phase that has already ended. Neither those imports nor the
state-mask diagnostic alone is treated as proof that every phase was visible.

The user answered **“all good”** to the navigation/hold/drag-cancellation and
readability checks. Six accepted local page changes were logged, including
both directions. The user reported **“I've tried a few, not twenty. Everything
seems to be working fine.”** Accordingly, twenty interactions are not claimed.

The encrypted API observer passed over **517.385 seconds**, with 253 real RPC
probes, all four source states and navigation in both directions. It measured:

| Measurement | Result |
| --- | --- |
| Display FIFO stall windows, pixel/timing | 0 / 0 |
| Touch bus errors | 0 |
| Framebuffer guards | Intact throughout |
| Minimum reported free heap | 316,696 bytes |
| Median / maximum RPC latency | 10.523 / 733.611 ms |
| Median / maximum import-to-draw latency, serial | 27,696 / 62,345 µs |
| Unexpected native API disconnections | 0 |

RPC latency and import-to-draw latency are different measurements. The latter
runs from the ESPHome HA-state callback to completed drawing; it excludes HA
processing, transport and the panel scanout interval. The RPC outlier is retained
in the evidence and its cause was not established. No end-to-end latency bound
is claimed.

## Final firmware and recovery

Firmware **VOICE-2** limits heap measurement to once per second only while the
details page is visible, because the pinned framework's `mallinfo` wrapper masks
interrupts. It also labels a combined hardware-health failure DEVICE ERROR.
The state model, navigation semantics, display timings and flash sequences are
unchanged from the functional test above.

- Encrypted OTA from the prior PSRAM qualification image to VOICE-1 succeeded in
  **8.365 s**. VOICE-1 → VOICE-2 succeeded in **8.222 s**, exercising the new
  maintenance interface. Plaintext upload/fallback was disabled for both.
- The guard quiesced both chained display DMA channels and disabled scanout
  before OTA writes. Navigation was inhibited through installation/reboot.
- On VOICE-2, a deliberate five-second Wi-Fi interruption recovered the encrypted
  API in **16.264 s**, including the reconnect waits. Serial state changed from
  OFFLINE to WAITING and then READY only after a fresh real idle import. Imports
  advanced from 1 to 2, scanout continued, and no display/touch faults occurred.
  The physical offline screen was not separately user-confirmed.
- The persisted diagnostic value remained **10**, with successful restoration;
  this POC did not increment it. The entity list contained no Event entities,
  confirming that the previous helper-action UI was not instantiated.

## Cold boot on the installed VOICE-2 image

The user unplugged/reconnected the Presto, made another real voice request, and
used DETAILS/BACK, reporting **“it all worked, done”**. The cold-boot serial segment
contains one complete listening → processing → responding → idle cycle; all four
phases were drawn, with maximum import-to-draw latency **24,963 µs**. Both local
page changes were logged and no import was superseded without its own drawing
callback in this final test. The six earlier cycles belong to VOICE-1; this is a
separate one-cycle regression check on the installed final image.

A subsequent **69.667-second** encrypted API health window passed with 34 probes,
minimum heap **316,832 bytes**, median/max RPC **10.569 / 47.436 ms**, zero
FIFO/touch-bus faults, intact guards, restored value 10 and the screen left on
status/READY. This observer attached after the voice interaction; it observed
idle only and ran without `--require-live`. The actual voice-cycle evidence is
in the serial segment and the user's physical confirmation above.

## Resources and local checks

VOICE-2 reports **85,164 bytes static SRAM** and **514,536 reported flash bytes**;
its dynamic SRAM framebuffer is 115,200 bytes at `0x200158a8`. The link/build
reports no PSRAM. The display still uses PIO1 SM0/1 and DMA0/1, with CYW43 on
PIO2 SM0 and DMA2/3; no additional PIO/DMA channels or core 1 were added. The
five timing/line ISR functions were verified at SRAM addresses using ELF symbols.

The existing maintenance/helper configuration compiled after extracting the
shared maintenance package and introducing the non-owning `MaintenanceUI`
interface (85,152 static SRAM / 515,240 reported flash bytes). Existing helper
host gesture tests passed. New host tests cover all state mappings, unavailable
and unknown input, fresh imports after reconnect, release-only navigation, holds,
drag cancellation, multiple contacts, maintenance cancellation, debounce and timer
wrap. Python syntax and whitespace checks passed.

## Limits and remaining upstream preparation

Twenty-request testing and the proposed 24-hour endurance run remain outstanding.
Unavailable/unknown mapping and gesture edge cases have host tests; the satellite
was not physically disconnected to exercise its unavailable state. No physical
BOOTSEL recovery or interrupted OTA staging test was repeated in this milestone.
Earlier maintenance evidence remains separate. Fast source phases can be omitted
from the visible frame, as quantified above. Single buffering is not a general
tear-free guarantee.

[The implementation guide](voice.md) describes configuration and reproduction.
Sanitized evidence is under [evidence/voice](evidence/voice); firmware, credentials
and raw network logs remain private. Public API evidence retains the complete
state-change event list and a labelled subset of snapshots; the full private
observation is hashed in the manifest. The serial analyser reproduces the
per-boot import/render/session counts.
