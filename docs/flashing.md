# Building, Flashing and Debugging

## Build (reproducible)

Requirements: VS Code with the PlatformIO extension, or PlatformIO Core
6.1.x, plus Git.

```bash
git clone --recurse-submodules <repo-url> OpenLaser
```

```bash
pio run
```

`pio run` builds the default environments `bringup` and `grblhal_generic`.
Everything is pinned in `platformio.ini`:

- the platform-gd32 commit;
- the GD32 SPL package commit;
- GCC 9.2.1;
- the grblHAL core submodule commit.

Two clean builds on 2026-11-09 produced identical binaries:

| Env | Flash | RAM | firmware.bin SHA-256 |
|---|---|---|---|
| bringup | 1,516 B | 108 B | `fcafcf934222878f222f47472ac89cd11dd2bd748c4d28ed55651ecb44bd1c88` |
| grblhal_generic | 173,676 B | 17,556 B | `2dd39eabc2b588b621d1d0881ffc3c41fb9c1768ce4d875a6cf1b30e40982647` |

`env:hqpi_v1_4` fails on purpose with `#error` until the pin map is verified.

**Paths with spaces:** platform-gd32 writes `firmware.lst` with unquoted
paths. `tools/pio_fix_lst_quoting.py` fixes this. Without it, the build fails
and leaves a stray empty file at the first space in the path.

## Flashing — NOT YET APPROVED

Upload is disabled in every environment. **Do not flash
`grblhal_generic` to the HQPI.** Its generic pin map drives arbitrary pins,
any of which could be the laser.

### Commands that must never be run

These all erase, unlock or change option bytes:

- OpenOCD: `stm32f1x unlock`, `stm32f1x mass_erase`, `stm32f1x options_write`, `flash protect`
- ST-Link utility / STM32CubeProgrammer: "Read Out Protection" changes, "Full chip erase", option-byte edits
- FlyMcu or the serial bootloader "clear" / option operations

### First safe contact (proposed, needs approval)

1. Wire ST-Link to SWDIO (PA13), SWCLK (PA14), GND and NRST. Use the
   board's own 3.3 V as reference; don't power the board from the ST-Link
   unless the circuit has been checked. Keep the laser disconnected and the
   motors unplugged.
2. **Read-only** probe of the chip ID:

   ```bash
   openocd -f interface/stlink.cfg -c "set CPUTAPID 0x2ba01477" -f target/stm32f1x.cfg -c "init; reset halt; mdw 0xE0042000; mdh 0x1FFFF7E0; shutdown"
   ```

   - `0xE0042000` is `DBG_ID`.
   - `0x1FFFF7E0` holds the flash size in KB; expect `0x0100` = 256.

3. Only after approval, write `bringup` (a write to the erased flash, no
   option bytes):

   ```bash
   openocd -f interface/stlink.cfg -c "set CPUTAPID 0x2ba01477" -f target/stm32f1x.cfg -c "program .pio/build/bringup/firmware.elf verify reset exit"
   ```

   Caveat: OpenOCD's `stm32f1x` driver against GD32F303 is still **to be
   validated**. Alternatives are GigaDevice GD-Link with "GD32 All-In-One
   Programmer", or a J-Link with device `GD32F303CC`.

## Debugging `bringup`

Use the PlatformIO debugger (`debug_tool = stlink`) or attach GDB. Inspect:

```
p/x ol_bringup
```

| Field | Expected value | Meaning |
|---|---|---|
| `magic` | `0x4F4C4252` | Initialisation finished |
| `sysclk_hz` | 120000000 | The 8 MHz crystal works |
| `apb1_hz` | 60000000 | APB1 = AHB/2 |
| `uptime_ms` | increasing | SysTick is running |

If the core is stuck in `SystemInit` (in `system_clock_120m_hxtal`), the
crystal is missing or isn't 8 MHz.

The watchdog is frozen while the core is halted (`DBG_FWDGT_HOLD`).
