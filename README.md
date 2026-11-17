# ESPHome for Pimoroni Presto

A proof-of-concept project for turning the [Pimoroni Presto](https://github.com/pimoroni/presto) into a Home Assistant touchscreen using ESPHome and its native API.

**Status: 240×240 SRAM display, Wi-Fi and encrypted native API hardware-tested together, including a real one-hour soak displaying Home Assistant Sun data and two user-confirmed cold boots.** Single-finger touch mapping and down/move/up events are also hardware-tested with display/networking active. A minimal touch control for a virtual HA test helper is also hardware-tested in both directions. A read-only Assist status screen and local touch navigation are also hardware-tested. Guarded persistence, encrypted OTA and physical USB recovery are hardware-tested with deliberate display/touch maintenance pauses. PSRAM is now detected and tested alongside the working SRAM display. Native 480×480 direct PSRAM DMA failed hardware testing and remains an explicitly rejected experiment; see [the investigation](docs/psram.md).

Start with [baseline build and recovery instructions](docs/baseline.md) and
[recorded hardware results](docs/hardware-results.md). The normal configuration
is `presto-baseline.yaml`; `presto-wifi-test.yaml` is a separate test image that
intentionally interrupts Wi-Fi. Keep `secrets.yaml` and all device backups out
of Git.

For the isolated display milestone, use `presto-display.yaml` and read the
[display instructions](docs/display.md), [resource map](docs/display-resource-map.md)
and [display results](docs/display-results.md). This image intentionally has no
Wi-Fi/native API and shows labelled colour bars, text and a moving square.

For simultaneous display and networking, use `presto-combined.yaml`. See the
[combined guide](docs/combined.md), [resource map](docs/combined-resource-map.md)
and [measured results](docs/combined-results.md). It retains the baseline device
identity and existing Home Assistant pairing.

For touch bring-up, use `presto-touch.yaml` and read the [touch guide](docs/touch.md)
and [recorded touch results](docs/touch-results.md). The diagnostic targets do not
control Home Assistant devices.

For the minimal HA control, use `presto-ui.yaml` with the virtual Presto UI Test
helper and scoped HA automation. See the [UI setup guide](docs/ui.md) and
[recorded two-way results](docs/ui-results.md). Normal taps, holds, cancellation
and HA-originated state updates were tested on the plugged-in Presto.

For audited persistence and OTA, use `presto-maintenance.yaml` and read the
[flash-write audit](docs/flash-audit.md), [maintenance procedure](docs/maintenance.md)
and [recorded results](docs/maintenance-results.md). Writes pause display/touch;
power-loss-atomic preferences and A/B rollback are not provided.

For PSRAM qualification, use `presto-psram.yaml`, which retains 240×240 SRAM
scanout, touch, Wi-Fi, the encrypted API and guarded maintenance. Read the
[PSRAM/cache/flash audit and proposed 480×480 path](docs/psram.md) and
[recorded results](docs/psram-results.md). `presto-480.yaml` reproduces a failed
scanout experiment and is not an accepted operating configuration.

For a read-only voice assistant companion screen, use `presto-voice.yaml` and
read the [voice POC guide](docs/voice.md) and [hardware results](docs/voice-results.md).
It shows a real HA Assist satellite's status and provides local touch navigation
on the stable 240×240 SRAM display. The Presto does not process audio.

## Feasibility

The display bring-up uses an RP2350-specific external display component backed by a small SRAM framebuffer. This requires a dedicated PIO/DMA backend, rather than selecting an existing SPI ST7701 component in YAML.

- **Platform and networking:** ESPHome's RP2 platform supports the RP2350 family and CYW43-equipped Wi-Fi boards through Arduino-Pico. That provides a starting point, not proof that Presto's board definition, pin assignments, flash layout, or radio work unchanged. Validate those first.
- **Display:** Presto has a 480×480 ST7701 panel driven by a parallel RGB pixel stream, with a separate command interface. Pimoroni's driver generates scanout using PIO, DMA, and interrupts. An SPI-only ST7701 driver is not a substitute.
- **Existing ESPHome components:** `mipi_rgb` and `psram` currently depend on ESP32. Their presence in ESPHome does not provide an RP2350 display backend or enable Presto's external RAM.
- **Memory:** Presto has 520 KiB SRAM and 8 MB external PSRAM. A 480×480 RGB565 framebuffer alone uses 460,800 bytes (450 KiB), leaving little SRAM for networking, stacks, and ESPHome. A 240×240 RGB565 framebuffer uses 115,200 bytes (112.5 KiB). Start with that smaller logical image, doubled onto the physical panel.
- **Precedent:** The independent [presto-zephyr project](https://github.com/beriberikix/presto-zephyr) reports hardware-tested PIO/DMA display output and simultaneous Wi-Fi at 240×240 logical resolution. This is useful evidence that the hardware can do it, but it is a different framework and is not validation of ESPHome integration.

## Proposed architecture

```text
Home Assistant
    ⇅ ESPHome native API over Wi-Fi
ESPHome entities, automations and display rendering
    ⇅ external Presto display component
SRAM framebuffer → RP2350 PIO/DMA scanout → ST7701 panel
    ↑ touch input through an independently validated I²C driver
```

Keep ESPHome responsible for Wi-Fi, API connections, entities, and automation. Port only the board/display-specific pieces needed from the vendor driver, preserving applicable license notices. Wrap the driver in ESPHome's display lifecycle and drawing interface; do not embed the whole MicroPython firmware.

Begin with simple ESPHome drawing and a single framebuffer. Add touch and then LVGL only after the display and networking are stable. Do not require MQTT, a custom Home Assistant integration, PSRAM, or a full-screen UI for the first proof of concept.

Before implementation, record a resource map covering GPIOs (including RP2350B pins above GP31), PIO blocks/state machines/instruction memory, DMA channels, IRQ handlers, core ownership, clocks, and SRAM. Wi-Fi and optional LEDs can also consume PIO resources. Do not copy exclusive interrupt handlers or whole-PIO cleanup from the vendor driver without checking ownership in the host framework.

## Staged implementation plan

### 1. Establish the board and native API baseline

- Pin an ESPHome version/commit and its Arduino-Pico/toolchain dependencies. Check whether a suitable Presto board definition exists in that exact combination; otherwise add a minimal, explicitly reviewed definition rather than assuming a Pico 2 W is pin-compatible.
- Verify MCU variant, flash size/layout, CYW43 wiring, and recovery method against vendor sources. Keep Wi-Fi credentials and API keys outside the repository.
- Build a minimal configuration with logging, Wi-Fi, native API, and one diagnostic entity. Leave display, touch, PSRAM, LEDs, and OTA out initially.
- **Pass condition:** boot repeatedly using a recoverable USB/UF2 workflow, join Wi-Fi, connect to Home Assistant, expose the entity, and reconnect after an AP or API interruption. Record boot logs, firmware versions, free memory, and reboot reason.

### 2. Bring up display scanout in isolation

Implemented as `presto-display.yaml`; see [measured results](docs/display-results.md).

- Adapt the vendor ST7701 initialization and PIO/DMA scanout to the pinned framework. Confirm timings, pixel format, command pins, backlight control, and generated PIO headers.
- Use a 240×240 RGB565 SRAM framebuffer with pixel/line doubling. Keep the physical 480×480 panel timings intact. Start without Wi-Fi to isolate display failures.
- **Pass condition:** stable colour bars, text, and a moving shape; correct colour order/orientation; no unexplained corruption or watchdog resets. Document any single-buffer tearing separately from scanout underruns.

### 3. Combine display, Wi-Fi and Home Assistant

Implemented as `presto-combined.yaml`; see [measured results](docs/combined-results.md).

- Run the same display backend with the stage-1 API baseline. Render one Home Assistant state and update it without blocking ESPHome's main loop.
- Measure SRAM headroom, loop latency, display update rate, and API responsiveness under simultaneous redraw and Wi-Fi activity. Exercise network reconnection and repeated API updates.
- **Pass condition:** an initial one-hour soak without crashes, persistent corruption, or unexpected disconnects, followed by repeated cold boots. Save logs and observed limits rather than claiming general stability from one run.
- If memory or timing fails here, reduce rendering/update demands or revisit buffer/resource ownership before adding features.

### 4. Add touch, then a minimal UI

Touch diagnostics are implemented as `presto-touch.yaml`; see [measured results](docs/touch-results.md). The minimal virtual-helper control is implemented as `presto-ui.yaml`; see [UI results](docs/ui-results.md). LVGL and production-device controls remain future work.

- Confirm the actual touch controller, I²C address, pins, interrupt/reset behavior, and coordinate transforms from vendor sources and hardware. Evaluate an existing ESPHome driver only after checking those details.
- The Zephyr project reports FT6236 touch clock-stretching problems with hardware I²C and uses software I²C. Treat that as a specific integration risk to reproduce, not proof that ESPHome has the same fault or that a stock driver will work.
- **Pass condition:** reliable down/move/up events at the corners and center, correct mapping to the 240×240 logical display, and no stuck bus during display/network load.
- Add one touch control for a deliberately selected Home Assistant test entity. Consider LVGL after this works; budget its buffers and allocations separately.

### 5. Validate persistence, OTA and recovery

Implemented for the scoped `presto-maintenance.yaml` configuration; see the [audit](docs/flash-audit.md) and [hardware results](docs/maintenance-results.md).

- Audit flash-write and multicore-lockout behavior in the exact Arduino-Pico/Pico SDK combination before enabling unattended OTA or settings writes while scanout runs.
- Test preferences writes, reboot, OTA, and interrupted-update recovery with a known-good USB recovery image available. Determine whether scanout must be safely suspended around flash operations and how it resumes.
- **Pass condition:** repeatable successful updates and settings writes without hangs, plus a demonstrated recovery path. OTA support in the platform alone is not evidence that it is safe with this custom display driver.

### 6. Explore full resolution and optional peripherals

Only after the smaller proof of concept is reliable:

- Investigate PSRAM initialization/allocation and an SRAM scanline or bounce-buffer approach for larger framebuffers. Measure worst-case refill deadlines, not only average throughput.
- Evaluate 480×480 output, alternative pixel formats, and double buffering against memory and bandwidth measurements. Do not assume direct DMA from PSRAM is reliable.
- Add LEDs, buzzer, microSD, or expansion I²C one at a time, with resource-conflict and regression checks.

Full resolution is an optimization goal, not a prerequisite for proving native Home Assistant integration.

## Known risks and evidence

- **PSRAM scanout contention:** [Pimoroni issue #33](https://github.com/pimoroni/presto/issues/33) describes an experimental SRAM scanline cache for a PSRAM framebuffer, with flicker/buffering trade-offs. The Zephyr project also reports corruption when scanning directly from PSRAM over the QMI bus shared with flash access. Neither source establishes a ready-to-use ESPHome solution. Keep SRAM scanout as the baseline.
- **Core/flash lockout:** [issue #121](https://github.com/pimoroni/presto/issues/121) reports Presto V2 firmware hangs on file writes. [PR #122](https://github.com/pimoroni/presto/pull/122) proposes replacing an older custom core-1 lockout mechanism with an SDK-related patch. Both were open when checked on 2026-11-11. These are vendor-firmware findings, not a demonstrated ESPHome bug; audit the relevant lifecycle rather than applying a patch blindly.
- **Integration is the unknown:** porting a display driver entails PIO generation, IRQ scheduling, memory placement, core coordination, and framework ownership, not just panel initialization. A working Zephyr or MicroPython build does not prove these choices work under ESPHome.

## First deliverable and completion evidence

The first implementation milestone should contain a minimal pinned build configuration, documented USB recovery instructions, and recorded Wi-Fi/native-API results. The next should add an external display component and the 240×240 test screen. Do not publish an example as working until its build and hardware results are recorded.

For each tested milestone, record:

- board revision, ESPHome commit/version, Arduino-Pico/Pico SDK and toolchain versions;
- configuration, resource allocation, framebuffer format/location, and memory measurements;
- exact build/flash steps, observed output, soak duration, reconnect/reboot results;
- what passed, what failed, and what remains untested.

**Current verification:** see [baseline results](docs/hardware-results.md) for Wi-Fi/native API tests and [display results](docs/display-results.md) for isolated SRAM scanout tests. See [combined results](docs/combined-results.md) for display/network coexistence, real Home Assistant imports and the one-hour soak. See [touch results](docs/touch-results.md) for single-finger coordinate/event tests and a ten-minute combined observation. See [maintenance results](docs/maintenance-results.md) for guarded persistence, encrypted OTA, staging interruption and physical USB recovery. PSRAM remains untested.

## References

Source review date: **2026-11-11**. Development branches can change; pin dependencies before implementing.

- [ESPHome RP2 documentation](https://esphome.io/components/rp2/) and [platform source](https://github.com/esphome/esphome/blob/ac0dc6fe2e3d2ebf1bdf038dde2e26ed4ee548df/esphome/components/rp2/__init__.py).
- [ESPHome MIPI RGB documentation](https://esphome.io/components/display/mipi_rgb/) and [ESP32 dependency in source](https://github.com/esphome/esphome/blob/ac0dc6fe2e3d2ebf1bdf038dde2e26ed4ee548df/esphome/components/mipi_rgb/display.py).
- [ESPHome PSRAM documentation](https://esphome.io/components/psram/) and [ESP32 dependency in source](https://github.com/esphome/esphome/blob/ac0dc6fe2e3d2ebf1bdf038dde2e26ed4ee548df/esphome/components/psram/__init__.py).
- [Pimoroni Presto ST7701 driver and PIO programs](https://github.com/pimoroni/presto/tree/b96a8cbe3ff0b22213141e3d3810e8217a288b89/drivers/st7701).
- [Independent Presto Zephyr port and reported hardware results](https://github.com/beriberikix/presto-zephyr/tree/168c13c90d931d6ce85da6e2ba7f2ed701feb3c4).

The ESPHome component claims above were checked against source; the documentation links are provided for further reading. Third-party hardware reports are attributed to their authors and have not been reproduced here.
