# Hardware — Cloudray HQPI V1.4

## Verified / reported facts

| Item | Value | Status |
|---|---|---|
| MCU | GigaDevice GD32F303CCT6 (LQFP48, Cortex-M4F, 120 MHz, 256 KB flash, 48 KB SRAM) | Reported by owner; re-confirm from the chip marking photo |
| Original firmware | Read-protected. A backup attempt caused a mass erase, so the chip is now presumed erased. | Reported by owner |
| Host software | LightBurn (GRBL device) | Vendor |
| Supply | 24 V | Vendor listing |
| Axes | 2 (X/Y), on-board drivers | Vendor listing |
| Stepper drivers | A4988 / HR4988-class | **Unverified.** Read the chip markings. |
| Board revision | V1.4. A Cloudray SKU suffix `V13` suggests V1.3 exists; the layout is *reported* to be identical. | **Unverified.** Treat V1.3 material as a lead, not a fact. |

## Unknowns

See [compatibility-report.md §7](compatibility-report.md#7-information-needed-for-an-accurate-hqpi-v14-board-definition)
for the full checklist, and record the results in [pinout.md](pinout.md).

## Safety-relevant hardware questions

1. Is there a hardware path that holds the laser OFF while the MCU is in reset
   or erased (pull-down/pull-up on the L/TTL line)?
2. Is water-protect (WP) wired straight to the laser PSU, or only read by the MCU?
3. Does anything other than the MCU gate laser power, such as a key switch,
   interlock or E-stop on the machine side?

Until these are answered, assume that **software is the only protection** and
keep the laser PSU's fire input physically disconnected
(see [safety.md](safety.md)).
