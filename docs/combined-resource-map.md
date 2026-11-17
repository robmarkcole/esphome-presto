# Combined display/network resource plan

The combined image keeps the baseline name, native API key and CYW43 startup.
The display-only image still sets PRESTO_SKIP_WIFI_INIT; the combined image does
not. Both use the existing 240×240 SRAM buffer, PIO1 timing/pixels, GPIO1–22,
SPI1 commands on GP26/27/28, PWM backlight GP45, 150 MHz CPU and 15 MHz pixel clock.

CYW43 architecture initialization precedes ESPHome setup, but its bus claims
are deferred until Wi-Fi setup. The bus dynamically claims one PIO state
machine/program and two DMA channels. Its GP23/24/25/29 do not overlap the display.
The display claims two PIO1 SMs and two DMA channels during hardware setup.
Initial measurements show display DMA0/1 and PIO1 SM0/1, followed by CYW43
on PIO2 SM0 with the remaining two claimed DMA channels. The shared PIO1
IRQ handlers and their priority remain unchanged. Runtime allocations must be
recorded, not inferred from the isolated display's channel numbers.

Both display IRQs and ESPHome/Wi-Fi/API run on core 0. No PSRAM or core-1 worker
is introduced. Source inspection of the pinned SDK confirms dynamic CYW43 PIO/
DMA claims; display setup rejects an exclusive IRQ owner rather than replacing
one. Combining the consumers still requires hardware latency/underflow testing.

Periodic preferences writes are disabled; globals do not restore to flash.
The pinned IntervalSyncer uses BUS priority 1000 and syncs in on_shutdown.
Display priority is HARDWARE 800. Application runs shutdown in reverse setup
order, so display on_shutdown stops scanout before the preference sync. This
specific safe-restart path is not evidence of OTA or arbitrary runtime flash
write safety. No OTA, settings controls or persistent UI state are added.

The screen imports sun.sun state and its elevation attribute from Home Assistant.
It retains colour bars, a moving square and frame counter, with the imported
values overlaid in the text area. An unavailable/stale source is visibly labelled.
API diagnostics expose scanout/render counts, guards, stall observations, heap,
loop time and source freshness. A diagnostic button provides a controlled five-
second device-side Wi-Fi interruption without restarting the router.

Preflight: prove import/screen correctness and Wi-Fi/API reconnection with
continuous uptime. Soak: one continuous hour, no unexpected reboot/disconnect,
continuous display/API progress, fresh Home Assistant updates, no guard failures
or new FIFO stalls. Exercise one deliberate observer API reconnect while Home
Assistant remains connected. Afterwards check repeated cold boots. Preserve and
sanitize logs and record the exact tested firmware hashes and limitations.
