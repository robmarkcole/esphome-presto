# Hardware experiments and earlier demos

For daily use, start with the [dashboard and radar builds](../README.md#building-and-flashing).
The configurations below isolate hardware features or reproduce earlier tests.
They share a firmware output directory. Save rollback images before rebuilding.

| Configuration | Purpose | Results |
| --- | --- | --- |
| [Baseline](../presto-baseline.yaml) | Wi-Fi and encrypted API pairing | [Board and networking](hardware-results.md) |
| [Display](../presto-display.yaml) | Test the panel without networking | [Display](display-results.md) |
| [Combined](../presto-combined.yaml) | Show Home Assistant Sun data alongside networking | [Combined test](combined-results.md) |
| [Touch](../presto-touch.yaml) | Map touch targets and inspect bus diagnostics | [Touch](touch-results.md) |
| [Virtual control](../presto-ui.yaml) | Control a Home Assistant helper | [UI](ui-results.md) |
| [Maintenance](../presto-maintenance.yaml) | Exercise guarded persistence, OTA and recovery | [Maintenance](maintenance-results.md) |
| [PSRAM](../presto-psram.yaml) | Stress-test PSRAM with the display running from SRAM | [PSRAM](psram-results.md) |
| [Voice status](../presto-voice.yaml) | Show voice assistant state and test touch navigation | [Voice](voice-results.md) |
| [Wi-Fi interruption](../presto-wifi-test.yaml) | Deliberately disconnect Wi-Fi | [Test procedure](baseline.md#controlled-wi-fi-interruption-test) |

**Avoid [presto-480.yaml](../presto-480.yaml) for normal use.** It reproduces
the failed direct RGB565 scanout from PSRAM, which caused FIFO stalls and
visible corruption. The [native dashboard](indexed-480.md) uses indexed SRAM.

See the [240×240 resource map](combined-resource-map.md), [flash audit](flash-audit.md),
[voice demo guide](voice.md) and [recorded hardware evidence](evidence/).
