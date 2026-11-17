# Display resource plan (before hardware bring-up)

Scope: a single 240×240 RGB565 SRAM framebuffer; 480×480 panel scanout using
horizontal and vertical doubling. No PSRAM, touch, LVGL, LEDs or network stack.
The display-only build skips the board variant's CYW43 initialization with a
compile-time flag. The baseline build keeps its existing Wi-Fi initialization.

| Resource | Planned ownership |
| --- | --- |
| GPIO1–16 | RGB565 parallel data, driven by PIO1 |
| GPIO17–18 | Remaining panel data pins held low, matching vendor RGB565 path |
| GPIO19/20 | HSYNC/VSYNC from timing state machine |
| GPIO21/22 | DE and pixel clock |
| GPIO26/27/28 | SPI1 command clock/data/chip select, 9-bit command/data words |
| GPIO45 | Backlight PWM, initially off, enabled only after scanout starts |
| PIO1 | Two dynamically claimed state machines; timing (5 instructions, origin 0) and RGB565 output (8 instructions) |
| PIO internal IRQs | 0=line preparation, 1=frame restart, 4=timing-to-pixel synchronization |
| CPU IRQs | PIO1 IRQ0/IRQ1, shared handlers filtering only this driver's enabled sources; reject existing exclusive handlers |
| DMA | Two dynamically claimed channels: pixel data and next-line pointer reload; no DMA CPU interrupt |
| Core | Core 0 only, including display IRQs and ESPHome rendering; no core-1 launch/lockout |
| Clocks | 150 MHz system; divisor 5 gives 30 MHz state-machine clock and 15 MHz physical pixel clock |
| Panel timing | H: 4 front +16 pulse +30 back +480 active; V: 8 pulse +5 back +480 active +5 front; nominal 56.83 Hz |
| SRAM | 115,200-byte framebuffer plus 32 bytes of guard words; no second framebuffer |
| Flash writes | Periodic preferences sync disabled in the display-only configuration; no OTA or settings controls |

Pixel storage follows Pimoroni's byte-swapped RGB565 format, DMA byte swap and
PIO bit reversal. Each logical pixel occupies two physical pixel clocks; each
logical row is transmitted twice. Diagnostic counters record frame progress,
render progress, FIFO stall latch observations and buffer guards. A stall latch
is evidence of an observed hardware condition, not an exact count of dropped
pixels or a substitute for looking at the panel. Tearing is possible with a
single framebuffer and is reported separately from scanout corruption.

Cleanup stops only the claimed channels/state machines, removes only the
registered handlers and programs, and leaves other PIO instruction memory and
IRQ sources alone. Interrupt-time routines and their mutable data reside in
SRAM. Full flash-write/OTA safety with scanout remains outside this milestone.

Adaptation source: [Pimoroni ST7701 driver, pinned](https://github.com/pimoroni/presto/tree/b96a8cbe3ff0b22213141e3d3810e8217a288b89/drivers/st7701),
with board pins from `modules/c/presto/presto.h` at the same commit. The driver
and PIO programs carry Pimoroni's MIT license; this port excludes MicroPython,
palette modes, PSRAM and the vendor's exclusive IRQ replacement/whole-PIO reset.
