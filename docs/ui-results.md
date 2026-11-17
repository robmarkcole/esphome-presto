# Minimal touch UI results

Tested on the plugged-in Presto on **2026-11-17** with display, touch, Wi-Fi and
encrypted native API active. One screen control successfully changed a virtual
Home Assistant helper, and HA-originated changes updated the physical screen.
The user confirmed the interaction checks and the repeated live-state sequence.

## Tested configuration and HA setup

`presto-ui.yaml` layers a minimal single-button UI over the touch milestone.
It retains `presto-baseline` identity/pairing and the pinned ESPHome 2026.10.2,
Arduino-Pico 6.1.1, Pico SDK 2.3.0 and GCC 16.1.0 toolchain. The board remains
the previously identified RP2350B QFN80, silicon A4, 16 MiB flash; PCB revision
was not read.

The test created **Presto UI Test**, entity `input_boolean.presto_ui_test`, through
HA's Helpers UI. It is virtual, with no physical device attached. The Presto's
event entity was verified in HA as `event.office_presto_baseline_ui_test_action`.
The saved/enabled **Presto UI Test - apply touch request** automation
(ID `1794924299489`) maps fresh turn_on/turn_off events only to that helper.
[The saved configuration](../home_assistant/presto-ui-automation.yaml) and
[setup guide](ui.md) make the arrangement reproducible.

The device publishes native API event entities and imports the real helper
state. It does not call HA services directly, and the ESPHome device's HA-action
permission was not changed. Generated firmware defines HA state import support,
without `USE_API_HOMEASSISTANT_SERVICES`. The action in the server-side automation
is an explicit, idempotent set-state, with a two-second event freshness guard.

The UI has one TURN ON / TURN OFF control and displays the actual imported state.
It sends on release, cancels a drag leaving the button, ignores outside starts,
disables while waiting, and never substitutes a locally predicted ON/OFF value.
The scene replaces the diagnostic targets/Sun pane; the underlying diagnostics
and Sun imports remain active over the API.

## Build and resource evidence

Built with `scripts/esphome.sh compile presto-ui.yaml`, then USB-loaded and
verified with `picotool load -v -x`. The final image uses **84,068 bytes static
RAM**, **474,776 bytes flash**, and the existing **115,200-byte SRAM framebuffer
plus 32 guard bytes**, observed at `0x200151f8`. UF2 SHA-256:
`002b2b3b24c890d2f637aba06ccd7a52c789f51bb18968a9eedbc6ecdb227116`.
[Build metadata](evidence/ui-build.json) records the exact image; the credential-
bearing UF2 and recovery image remain private.

Observed display resources stayed PIO1 SM0/1, DMA0/1; CYW43 used PIO2 SM0, with
total DMA mask `0xf` and PIO0 unclaimed. No new PIO/DMA consumer, PSRAM, second
framebuffer or core-1 worker was introduced. No firmware changes occurred after
flashing during the recorded physical/API tests.

The host C++ gesture tests passed for release-only action, no optimistic state,
inside/outside and multi-contact cancellation, debounce, pending timeout, late
state import, reconnect requiring a fresh state, and unsigned timer wrap.
The isolated-display regression build also passed and retained its radio-
isolation flag; the tested UI UF2 digest remained unchanged. Python syntax,
whitespace, evidence and secret scans passed.

## Touch actions and screen observations

The user reported **“all ok”** for normal ON/OFF taps, outside taps, a held
contact, inside-to-outside cancellation, outside-to-inside non-arming, and a
readable/stable screen. Testing included exploratory/repeated touches, so the
capture contains more contacts than the short requested sequence.

The USB analysis retained **24 contacts**:

- **11 accepted requests**, all emitted after an armed release, each with one
  matching imported target state and acknowledgement.
- **13 ignored/cancelled contacts**: 11 outside-start contacts and two armed
  drags that cancelled. Neither cancelled drag produced a request.
- Two accepted held contacts lasting **2689 ms** and **2371 ms**. Neither sent a
  request before release; each sent exactly one after release. These are the
  measured durations, rather than an assertion of exactly three seconds.

The physical UI and telemetry agreed. The actual-state import acknowledged all
**11/11** requests, with **21 ms median**, **12 ms minimum** and **1436 ms maximum**
MCU release-to-import time. The 1.436-second outlier is retained in the evidence;
no request reached the three-second timeout. These figures do not include an
independent camera measurement of visible panel response.

HA's browser trace at **14:07:15 Europe/London** showed the state trigger executed,
freshness condition passed, turn_on branch selected, and **Input boolean: Turn
on input boolean** executed. The turn_off branch was not selected for that run.
[HA verification record](evidence/ui-home-assistant.json).

[Full interaction analysis](evidence/ui-interactions.json),
[sanitized USB log](evidence/ui-serial.log), and
[attributed physical report](evidence/ui-physical-check.json) preserve the checks.

## HA-originated live updates

Exploratory touches left the helper ON after the touch phase. It was then
changed directly in HA to **OFF → ON → OFF**, without touching the Presto.
The user requested a repeat to watch the sequence, then confirmed **“yes all
good”**: the state and opposing button label followed the changes and the screen
stayed stable.

The native API observed all three imported states, while UI Requests and UI
Acknowledgements stayed **11/11**. Thus these were independent HA-originated
updates, not extra touch requests or optimistic UI changes.
[Live-update evidence](evidence/ui-ha-originated-changes.json).

The helper is left **OFF**, with the test automation enabled and the UI firmware
installed for continued testing. The helper and automation are persistent HA
configuration; changing firmware does not remove them.

## Simultaneous operation

The encrypted observer ran for **439.520 seconds**, from
**14:04:22.304 to 14:11:41.824 UTC**. This is the actual UI test observation,
not a new one-hour soak. The physical actions and HA-originated changes occurred
within that observation.

| Measurement | Result |
| --- | --- |
| Native API device-info probes | 214 |
| RPC median / maximum | 10.810 / 1322.646 ms |
| API-observed free heap | 318,192–318,912 bytes |
| Maximum published loop time | 35 ms |
| Maximum reported touch-bus transaction | 3031 µs |
| UI requests / acknowledgements / timeouts | 11 / 11 / 0 |
| Unexpected API disconnects / reboots | 0 / 0 |
| Touch bus/read errors | 0 / 0 |
| Guard failures / pixel stalls / timing stalls | 0 / 0 / 0 |

The separate USB capture spans **575.908 seconds**, with **56.832 Hz scanout**,
**10.000 Hz display callbacks**, and a cumulative maximum render wall time of
**22,793 µs**, including startup. Cached UI regions repaint only on content or
feedback changes, so the callback rate is not a full-screen repaint rate.

[API summary](evidence/ui-api-summary.json),
[API samples](evidence/ui-api-samples.csv),
[API state/event changes](evidence/ui-api-events.json), and
[display analysis](evidence/ui-display-summary.json) preserve those measurements.
RPC timings include host/network scheduling; no indefinite leak-free or latency-
bound claim is made from this one run.

## Limits

This tests one board, one virtual helper and one minimal control. The two-way
screen checks are user observations; no continuous camera capture or independent
physical latency measurement was made. Pending/timeout, offline, multi-contact
and timer-wrap rules have host tests; dedicated UI-image network-outage,
cold-boot, hardware fault-injection and extended-soak tests were not performed.

An acknowledgement correlates the desired state with an imported HA state, not
a service-response transaction ID. Concurrent independent changes can satisfy
that state. The freshness guard may drop delayed requests, and delivery is not
claimed exactly once under arbitrary failures. The software touch bus and
single-buffer display retain their previously documented limits.

No production-device controls, LVGL, OTA, arbitrary flash writes during scanout,
PSRAM or other peripherals are added. Broader controls need their own entity
selection, interaction design and validation.
