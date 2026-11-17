# Minimal Home Assistant touch control

`presto-ui.yaml` adds one control for the virtual `input_boolean.presto_ui_test`
helper. It retains the tested SRAM display, software-I2C touch bus, Wi-Fi and
encrypted native API pairing. The display shows the actual imported ON/OFF
state and a single TURN ON / TURN OFF button. It does not optimistically change
the displayed state when a touch is accepted.

## Set up Home Assistant

1. In Settings → Devices & services → Helpers, create a **Toggle** named
   **Presto UI Test**. Verify its entity ID is `input_boolean.presto_ui_test`.
   This helper is virtual; do not attach production-device automations to it
   while using this test configuration.
2. Build and USB-flash `presto-ui.yaml` with the [pinned toolchain](baseline.md).
   Preserve the working touch UF2 privately first: these images share the
   `presto-baseline` build directory, and firmware contains credentials.
3. In HA's entity list, locate the Presto's **UI Test Action** event entity and
   inspect its actual entity ID. Area prefixes can affect the ID. On the tested
   installation it is `event.office_presto_baseline_ui_test_action`.
4. Create an empty HA automation, choose **Edit in YAML**, paste
   [the supplied automation](../home_assistant/presto-ui-automation.yaml), and
   adjust the event/helper entity IDs if needed. Save and verify it is enabled.

```sh
scripts/esphome.sh compile presto-ui.yaml
# Enter BOOTSEL with the tested USB workflow, then:
picotool load -v -x .esphome/build/presto-baseline/.pioenvs/presto-baseline/firmware.uf2
```

The Presto publishes a native API event requesting **turn_on** or **turn_off**.
The dedicated HA automation applies that explicit state only to the test helper.
The helper's real state returns through a Home Assistant text-sensor import.
The device does not invoke HA services directly; enabling the ESPHome device's
broad Home Assistant action permission is not part of this setup.

The automation accepts only the two configured event types with a timestamp
less than two seconds old. It uses idempotent set-state actions rather than
`toggle`, so duplicate deliveries of the same request cannot invert the state.
The freshness condition also discards old timestamp restorations. This is not
an exactly-once delivery guarantee under arbitrary HA/network failures; a queued
request delayed beyond two seconds is deliberately ignored.

Sources: [ESPHome template event](https://esphome.io/components/event/template/),
[Home Assistant event entities](https://www.home-assistant.io/integrations/event/).

## Interaction rules

The button bounds are X 24–215, Y 108–175 in the 240×240 logical display.
A single contact must begin inside the button and remain inside until release.
Leaving the bounds permanently cancels that gesture, even if the finger returns.
A gesture beginning outside cannot become armed by sliding into the button.
Multiple active contacts cancel an armed gesture; multi-touch usability is not
otherwise validated.

Holding a contact sends nothing; release sends at most one request. A 300 ms
request debounce prevents rapid repeats. An imported state change while a
contact is held cancels it, avoiding a command against a changed state. The
button is disabled while a request is pending and until a valid HA state has
been received after connection/reconnection. HA disconnection, an invalid state,
a sticky touch-bus error or a display guard/stall fault disables actions.

A matching imported state acknowledges the request. If it does not arrive
within three seconds the UI shows **NO RESPONSE**, retains the actual known
state and permits a retry. A late real state import still updates the screen,
but does not retroactively increment the timed-out request's acknowledgement.
There is no automatic replay on reconnect. An acknowledgement means the target
state was observed from HA; it is not a service-response transaction identifier.
Concurrent external changes could satisfy the same desired state.

Rendering is cached and updates the state/button/status areas only when their
contents change. Scanout and ESPHome display updates continue independently.
The screen replaces the earlier diagnostic targets and Sun pane; the Sun imports
and low-level diagnostics remain available over the native API.

## Verify both directions

With the helper initially OFF and the automation enabled:

1. Tap → ON, then tap → OFF, waiting for each returned state.
2. Tap outside the button; OFF must remain unchanged.
3. Hold inside for three seconds; OFF must remain while held. Release → ON once.
4. Drag from inside to outside and lift; ON must remain unchanged.
5. Drag from outside to inside and lift; ON must remain unchanged.
6. Tap normally → OFF.
7. Change the helper directly from HA to ON, then OFF, without touching the
   Presto. Verify both changes appear on screen without increasing UI Requests.

Record physical observations alongside `UI_REQUEST`, `UI_STATE`, `UI_ACK`,
`UI_DOWN` and `UI_UP` USB messages. UI acknowledgement latency is MCU elapsed
release-to-import time; it does not measure panel/camera response latency.
Keep raw USB logs private and publish only whitelisted, sanitized evidence.

```sh
# Hardware-independent gesture/timeout/reconnect checks:
c++ -std=c++20 -Wall -Wextra -pedantic -I . tests/ui_gesture_test.cpp -o /private/path/ui-test
/private/path/ui-test

# Physical-device observation; this sends no touch/control requests:
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/observe_ui.py presto-baseline.local --output /private/path/ui.json --stop-file /private/path/ui.stop
# After finishing the physical and HA-originated tests (at least 60 seconds):
touch /private/path/ui.stop
```

The observer checks actual HA client presence, display progress, guards, stalls,
bus errors, API responsiveness, pending requests and final request/ack counts.
It records state changes and native events without simulating a touch. The test
helper and scoped automation remain in HA for continued testing. Disable/remove
that automation and helper through HA if retiring this example; removing the
firmware alone does not remove their server-side definitions.

See [recorded UI results](ui-results.md) for actual observations and limits.
