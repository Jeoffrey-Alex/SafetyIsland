# SafetyIsland

AXERA M57 Safety Island (Cortex-R5F, core 0): Axera AUTOSAR MCAL + Trampoline RTOS,
built with SEGGER Embedded Studio.

## mcal_tpl

| File / folder | What it is |
|---|---|
| `main.c` | MCAL side: Mcu, Port, Uart, Irq init; registers the TMR32_6 interrupt; print helpers |
| `os_app.c` | Trampoline side: `StartOS`, task `Read_GPIO3_A17` |
| `port/tpl_machine_m57si.c` | Trampoline port: TMR32_6 tick timer, IRQ dispatch to MCAL `gic_handle_irq` |
| `port/vectors_tpl.S` | Exception vectors: SVC -> `tpl_primary_syscall_handler`, IRQ -> `tpl_primary_irq_handler` |
| `app/app.oil` | Trampoline OIL: task `Read_GPIO3_A17`, alarm `Alarm_1s` |
| `app/app/` | goil output (regenerate after changing `app.oil`) |
| `trampoline/goil_templates/` | goil templates incl. the `cortex-a-r/armv7/m57si` target |
| `macl_trampoline.emProject` | SEGGER project |
| `make_img.py` | Signs the .bin for AXDL (keys are NOT in this repo) |

### Not in this repo
- Axera SDK / MCAL sources, expected at `D:\Jeoffrey\SafetyIsland\SafetyIsland\mcal`
- Trampoline sources, expected at `D:\Jeoffrey\trampoline-master\trampoline-master`
- Signing keys

The project references them with paths relative to `D:\Jeoffrey\Segger\mcal_tpl`,
so build from a copy placed at that depth.

### Regenerate the Trampoline config (goil 3.1.16)
Run in `mcal_tpl\app` (from Git Bash, prefix with `MSYS_NO_PATHCONV=1`):

    goil.exe --target=cortex-a-r/armv7/m57si --templates=/D/Jeoffrey/Segger/mcal_tpl/trampoline/goil_templates app.oil

## Timer: TMR32_6 as the Trampoline OS tick

MCAL Gpt is not used; the Trampoline port drives TMR32_6 (base `0x006C9000`, 24 MHz) directly.

1. **Timer running**: `tpl_set_systick_timer()` releases reset (`0x0060092C`), enables clocks
   (`0x00600448`), sets `CFG_VAL = 23999` (1 ms) and starts it.
2. **Interrupt -> tick**: GIC ID 63 (IRQ 31) -> `tpl_primary_irq_handler` -> MCAL `gic_handle_irq`
   -> `ARM_TIMER_Handler` (SystemCounter +1) -> `ARM_TIMER_ClearFlag` (`INT_CLR`).
3. **Alarm**: `Alarm_1s` activates `Read_GPIO3_A17` every 1000 ticks; the task prints once and
   calls `TerminateTask()`.

Confirmed on the board: `[n] tick=n*1000` once per second.
