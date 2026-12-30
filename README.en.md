# RX26T MTU3/4 interrupt execution-time measurement

[中文](README.md) | [Preserved historical notes](README_Kim.md)

## 1. Purpose and measurement boundaries

Periodic motor-control software needs measured execution times, not merely a CPU-frequency rating. This sample exercises 5/10/20 µs BSP software delays inside the MTU3 TGIA3 interrupt and records the counter difference. A separate PB4 high pulse gives an independent scope marker. Compiler settings, function-call overhead, memory access and the timer phase all affect the observed result. This is a timing calibration experiment, not a motor FOC benchmark.

> The current ISR reads MTU3.TCNT. The earlier README_Kim.md describes a CMTW0/100-sample implementation; preserve it as historical context, not the current configuration. No new target build, programming, or measured waveform is claimed.

![Counter versus GPIO measurement windows](docs/mtu-timing.svg)

## 2. Hardware and software

| Item | Checked repository configuration |
| --- | --- |
| MCU | RX26T; project device R5F526TFCxFP |
| IDE/compiler | e² studio Managed Build, HardwareDebug, CC-RX v3.05.00; C99, UTF-8, RXv3 |
| BSP | r_bsp 7.41 |
| Clocks | 16 MHz HOCO; PLL ×15, divider 1, 240 MHz PLL; ICLK/PCLKC/PCLKA 120 MHz, PCLKB/PCLKD 60 MHz |
| MTU | Complementary PWM mode 3, PCLKC/1, TGIA3 priority 15, no interrupt skipping |
| GPIO | PB4, pin allocation 30 in Smart Configurator; CMOS GPIO, initial low |
| Output stage | All six MTU PWM outputs disabled; no motor or inverter is required |
| CMTW0 | Generated but unused by the current ISR; PCLKB/8, 32-bit, CMWCOR=7499 |
| Logging | printf with BSP user charput disabled; default debugger I/O, not a verified physical UART |

Use a compatible board, supported RX26T debugger and an oscilloscope/logic analyzer. Leave all power stages disconnected. Confirm the PB4 connector and I/O supply in the actual board schematic before probing (board model and schematic are not supplied here). Attach the signal probe to PB4 and reference to board GND; do not connect the probe to a high-voltage switching node.

## 3. Smart Configurator and register values

Configuration: [.scfg](RX26TFCDFP_MTU34_interrupt_measurement_timer.scfg). Generated sources: [MTU](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c), [PORT](src/smc_gen/Config_PORT/Config_PORT.c), [CMTW0](src/smc_gen/Config_CMTW0/Config_CMTW0.c), [BSP](src/smc_gen/r_config/r_bsp_config.h).

| Parameter | Source value | Interpretation |
| --- | ---: | --- |
| MTU3/4 divider | 1 | 120 MHz; ideal 8.333 ns/tick |
| PWM period | 100 µs | SC shows 12000 ticks; TCDRA=TCBRA=0x1770=6000, nominal symmetric 10 kHz period |
| Dead time | 10 µs | TDDRA=0x04B0=1200 |
| Initial MTU3.TCNT | 1200 | Not a general monotonic free-running counter |
| TGRA/TGRC | 0x1C20=7200 | TGIA3 compare configuration; confirm actual count direction and ISR phase |
| TGRB/TGRD and others | 100 | PWM outputs disabled; no duty claim |
| TOERA | six disabled | No power-stage drive in this sample |
| CMTW0 | nominal 7.5 MHz | 60 MHz/8, about 133.33 ns/tick; not the current conversion clock |

The present conversion is `T_us = ΔCNT × 1e6 / 120e6`. The unsigned difference is **start − stop**, valid only if MTU3 continuously counts down throughout the window without turning or wrapping. Counting up or crossing a turning point can produce an underflow and an implausibly large result. Taking abs() is not a valid fix for ambiguous counter direction. PB4 remains high over the counter reads, delay, difference and float conversion, so its width is not exactly the start-to-stop measurement and does not encompass all ISR entry/return overhead.

| Requested delay | Ideal ticks (calculated only) | Ideal time |
| ---: | ---: | ---: |
| 5 µs | 600 | 5 µs |
| 10 µs | 1200 | 10 µs |
| 20 µs | 2400 | 20 µs |

These are calculated reference values, not observed board results.

## 4. Source structure and control flow

- [main](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c): start MTU3/4; wait for `printf_flag`; print once, then execute the 1000 ms delay in the main loop.
- [TGIA3 ISR](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c): raise PB4, read MTU3.TCNT, choose delay using index % 3, read TCNT again, compute difference/time, lower PB4, increment index; assert the completion flag when the array is full.
- [Generated hardware setup](src/smc_gen/general/r_cg_hardware_setup.c): initializes PORT, MTU3/4, CMTW0; CMTW initialization does not imply it is started.
- [Default character output](src/smc_gen/r_bsp/mcu/all/lowlvl.c): BSP default uses debugger I/O. Configure and verify an independent UART output before claiming serial logging.

## 5. Reproduction checklist (resolve configuration inconsistency first)

1. Import the existing project into e² studio; select HardwareDebug. Confirm CC-RX 3.05.00 and the target device. Preserve generator user-code regions.
2. Inspect preprocessor settings: **.cproject defines TIMER_SAMPLE_NUM=500, while main defines 300 again.** The ISR uses the project macro, and main uses its local definition. Harmonize the shared configuration, inspect preprocessor output/warnings and verify buffer/print lengths; neither number is a verified sample total.
3. Some main start/stop extern declarations retain older CMTW variable names while the ISR now records MTU3. Distinguish unused declarations from actual linked symbols. Align names if accessing those arrays; this documentation does not modify source.
4. Connect debugger and probe, build, download and verify TGIA3 entry. Measure consecutive PB4 rises to compare the trigger period with configuration, then collect high-width distributions for the three requested delays.
5. After capture, inspect sample index, start/stop/relative count arrays, float time and printf_flag in the debugger. Verify the output backend; the wait loop for debugger character transmission may block if no suitable console is attached.
6. Compare the per-group min/max/mean count differences and PB4 high widths; log the measurement setup and check whether TCNT crosses an up/down turning point. Do not confuse configured carrier period, theoretical tick resolution or actual interrupt latency.

## 6. Limitations and improvements

- This is not full ISR entry-to-return timing. Add suitable entry and exit markers and account for assembly overhead if that is the required measurement.
- MTU3 counts bidirectionally; a continuous independent up-counter can simplify longer windows once clock, width, resets and wrap are verified.
- Unify sample length and names, check ISR/main shared-flag visibility (e.g. volatile or appropriate synchronization), then run regression tests.
- CMTW0 nominal 7.5 MHz with CMWCOR=7499 clears at approximately 1 ms; if used as an independent timebase, do not retain the 120 MHz conversion.
- Actual board, probes, compiler optimization, waveform, and current build results are unverified. Preserve all original vendor copyright and license notices.

