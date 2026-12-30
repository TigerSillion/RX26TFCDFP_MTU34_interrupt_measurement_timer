# Make ten microseconds visible: timing an RX26T MTU3/4 interrupt

[中文教程](README.md) · [Preserved earlier experiment](README_Kim.md)

Suppose you have a 10 kHz motor-control interrupt. The next current-loop calculation is due every 100 µs, and you have just added some code. Did it take 5 µs, 10 µs, or 20 µs? The 120 MHz CPU rating cannot tell you.

This is a small experiment with an unusually useful lesson: **one GPIO and two timer readings turn an invisible piece of code into something you can see on a scope and calculate.** No motor or inverter is needed.

The repository actually contains two generations of that experiment. The original code timed itself with a separate CMTW0. The current code borrows the MTU3 counter that produces the PWM interrupt. The second tick is much finer, but the counter counts in both directions. Follow that real design change and the source makes considerably more sense.

## Start with a probe, not a formula

![Workbench wiring concept: MCU, PB4, E2 Lite and scope](docs/mtu-workbench.svg)

All six MTU PWM outputs are disabled. The only external signal we need to look at is PB4.

| Equipment | Connection/configuration |
| --- | --- |
| RX26T target | The project selects R5F526TFCxFP. Board model, connector and power schematic are not provided. |
| E2 Lite | Saved HardwareDebug.launch selects E2 Lite, FINE at 1.50 (stored interface value), R5F526TF, debugger-supplied power disabled and 3.3 V target setting. These are settings, not a measured voltage. |
| Scope/logic analyzer | Connect a probe to PB4 and reference to board GND. Smart Configurator assigns PB4 to package pin 30. Verify the board routing. |
| Supply | Use the board's correct low-voltage supply; verify IO voltage and common ground. Disconnect any power stage. |

PB4 starts low, is configured as a GPIO output, and uses ordinary CMOS drive. See [Config_PORT.c lines 55–70](src/smc_gen/Config_PORT/Config_PORT.c#L55-L70). Check the board schematic instead of assuming the physical pin is available on a named connector.

With only a scope you can perform half the experiment: observe the PB4 high pulse. The interesting part is comparing it with the MCU's own calculated time.

## A 120 MHz timer is a ruler for time

Every effective timer clock edge changes the count by one. Read it twice, find out how far it travelled and convert counts to time.

- This project's MTU3/4 clock is PCLKC / 1 = 120 MHz.
- One tick is 1/120,000,000 seconds = **8.333 ns**, or 0.008333 µs.
- A distance of 1,200 ticks represents **10 µs**: 1,200 × 0.008333 µs.

| Requested software delay | Ideal ticks | Ideal time |
| ---: | ---: | ---: |
| 5 µs | 600 | 5 µs |
| 10 µs | 1,200 | 10 µs |
| 20 µs | 2,400 | 20 µs |

These are calculated references, not scope captures. Actual values include overhead from counter reads, branches, function calls and memory accesses. HOCO accuracy also affects the conversion to physical seconds. A tick resolution of 8.333 ns is not a measurement-accuracy specification.

## Why use a PWM peripheral for the timing exercise?

Open the [Smart Configurator project](RX26TFCDFP_MTU34_interrupt_measurement_timer.scfg), then inspect Clock, MTU3/4, PORT and CMTW0. Complementary PWM mode 3 provides the periodic event even while every PWM pin output is disabled. It resembles a motor-control ISR without requiring a motor.

The SC clock tree specifies 16 MHz HOCO, PLL multiplier 15 and input divider 1. The PLL is nominally 240 MHz. Dividing by two yields 120 MHz for ICLK, PCLKA and PCLKC; dividing by four yields 60 MHz for PCLKB and PCLKD. Cross-check the [BSP clock macros](src/smc_gen/r_config/r_bsp_config.h) and SC's peripheral clock inputs.

| SC / register | Value | What it means |
| --- | ---: | --- |
| MTU3/4 mode / clock | Complementary PWM mode 3 / Div1 | 120 MHz; bidirectional count |
| Period / TCDRA, TCBRA | 100 µs / 0x1770 = 6000 | Nominal symmetric period 2 × 6000 / 120 MHz = 100 µs, or 10 kHz |
| Dead time / TDDRA | 10 µs / 0x04B0 = 1200 | 1200 × 8.333 ns |
| Initial MTU3.TCNT | 0x04B0 = 1200 | The timer does not simply start at zero as a free-running stopwatch |
| MTU3.TGRA/TGRC | 0x1C20 = 7200 | Compare-event setting; not the actual counter read on ISR entry |
| Other compare values TGRB/TGRD etc. | 100 | Generated configuration; outputs disabled |
| TGIA3 | Priority 15, no skipping | Periodic CPU interrupt; check actual occurrence on PB4 |
| TOERA | Six outputs disabled | No inverter drive |
| CMTW0 | PCLKB/8, 32 bit, CMWCOR=7499 | 7.5 MHz, retained but not used by current ISR |

Read [MTU initialization, lines 68–112](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c#L68-L112) beside this table. The [Start routine](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c#L124-L131) enables TGIA3 in the ICU and starts MTU3 and MTU4 together. Initializing CMTW0 does not start it.

For the exact complementary-mode up/down count, compare point, dead time and event signal timing, consult the [RX26T hardware manual, §22.3.8 and §22.5](https://www.renesas.com/en/document/mah/rx26t-group-users-manual-hardware). The configured 100 µs period is not itself a measured ISR interval.

## Walk through one interrupt

Here is the essential measurement path inside the [actual ISR, lines 96–128](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c#L96-L128). The switch between the counter reads selects 5, 10, or 20 µs using the sample index modulo three.

```c
PORTB.PODR.BIT.B4 = 1;
TIMER_COUNT_START[TIMER_SAMPLE_INDEX] = MTU3.TCNT;
// switch: index % 3 chooses 5, 10, or 20 microseconds
R_BSP_SoftwareDelay(delay_time, BSP_DELAY_MICROSECS);
TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX] = MTU3.TCNT;
TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] =
    TIMER_COUNT_START[TIMER_SAMPLE_INDEX] - TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX];
TIMER_TIME_US[TIMER_SAMPLE_INDEX] =
    TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] * TIMER_TICK_US;
PORTB.PODR.BIT.B4 = 0;
```

One sample per interrupt, then increment the index. When the array is full the ISR sets printf_flag instead of recording another sample. The three delay values run in three different interrupts, not as one combined 35 µs delay.

![Three consecutive interrupt markers](docs/mtu-sampling-sequence.svg)

If TGIA3 occurs at the configured 100 µs interval, the selected delays repeat every 300 µs. The sketch assumes the nominal interval; real marker width includes code overhead.

![What PB4 measures versus what the counter measures](docs/mtu-timing.svg)

There are three separate time measurements:

| Observable | Which time window? |
| --- | --- |
| PB4 rising edge to next rising edge | Interval between interrupt markers, influenced by the time of actual ISR entry |
| PB4 high width | From GPIO high to low; includes counter reads, branch, delay, subtraction and floating-point conversion |
| start-to-stop count distance | Only the interval between the two register reads; excludes later computation and full ISR entry/return overhead |

It is normal for the two inner windows not to be identical. They begin and end at different instructions. If you need complete interrupt latency and execution time, separately observe event-to-entry, entry-to-exit and return overhead.

## A real evolution hidden in the repository

The [August 13, 2025 snapshot](trash/2025-08-13-18-10-46/src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c#L48-L126) matches the early README: clear and start CMTW0, take two readings, subtract stop minus start, convert to ns, stop and clear the timer. In the current version the ISR just reads MTU3.TCNT.

![Two timing implementations compared](docs/mtu-timer-evolution.svg)

| | Old CMTW0 snapshot | Current MTU3 |
| --- | --- | --- |
| Clock | PCLKB/8 = 60/8 MHz | PCLKC/1 = 120 MHz |
| Tick | 133.333 ns | 8.333 ns |
| Counter | CMTW0.CMWCNT, 32 bit | MTU3.TCNT, 16 bit |
| Start/stop | Clear and start per sample; stop and clear afterward | Runs continuously with PWM |
| Subtraction | stop − start | start − stop |
| Output unit | ns (float) | µs (float) |
| Samples | 100 in source | Project macro 500 vs main macro 300; verify |

CMTW0 still has CMWCOR=7499. From zero to compare-and-clear that implies a nominal 7500/7.5 MHz = 1 ms interval, so short calibration windows ordinarily fit within one period; longer intervals still need reset/wrap handling. See [generated CMTW0 configuration](src/smc_gen/Config_CMTW0/Config_CMTW0.c#L55-L75).

The [historical README](README_Kim.md) shows example values 37/75/150 ticks, or 4933.3/10000/20000 ns. The conversion is consistent; a nominal 5 µs delay corresponds to 37.5 ticks at 7.5 MHz, which must be quantized. These are historical illustrative numbers, **not this revision's measured samples**. The current counter has a 16-times finer nominal tick, but its count behavior has changed as well.

## The trap: why start minus stop can represent the wrong time

Think about a timer like an elevator moving back and forth. Its value can go down while time moves forward. With a bidirectional counter, subtracting endpoints only reveals distance along a monotonic segment, not the actual full travel.

![Three counter path scenarios](docs/mtu-counter-pitfalls.svg)

Three invented counter paths (not actual MTU captures):

| Scenario | start → stop | Actual ticks travelled | start − stop |
| --- | --- | ---: | ---: |
| Continuously down | 1600 → 1000 | 600 | 600 |
| Continuously up | 1000 → 1600 | 600 | uint32 underflow, 4294966696 |
| Through a hypothetical lower turn | 1000 → 0 → 200 | 1200 | 800 |

The unsigned underflow in row two, multiplied by 0.008333 µs, produces approximately **35.79 seconds**, despite a true 5 µs interval. Row three is more deceptive: it looks like a perfectly plausible number of microseconds, yet it is wrong.

The entire interval from actual start read to stop read must stay on one down-counting segment. Do not take an absolute value to hide the ambiguity. For measuring longer arbitrary algorithms, an independent continuously incrementing counter can be easier to reason about. Verify its actual clock, width, clear trigger and wrap behavior, and correlate it with a GPIO before using it as a reference.

## A two-minute source audit before running the board

### Should it capture 500 samples or print 300?

[.cproject](.cproject) HardwareDebug defines `TIMER_SAMPLE_NUM=500`; [main line 21](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c#L21-L36) defines the same name again as 300. The ISR array length and stopping test use the project macro, whereas the main print loop uses the local definition. This may produce a macro-redefinition diagnostic, and could capture 500 samples while printing 300. Check actual preprocessing before claiming either count.

500 samples would distribute the selected delays as 167/167/166, while the first 300 would contain 100 of each. Unify the configuration source and verify the array dimensions and ending index.

Some main start/stop extern declarations still refer to old CMTW variable names, although the ISR now defines MTU3 measurement arrays. Those declarations are not referenced by the current main calculation or output; align actual definitions and declarations before using them. Check ISR-to-main flag visibility (e.g. volatile or an appropriate synchronization method). This documentation does not change firmware.

### Which wire carries the printf output?

The [main loop, lines 42–61](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c#L42-L61) prints one batch when printf_flag is set and init_flag is zero, then delays 1000 ms:

```c
printf("TIMER_COUNT_DIFF[%d]: %d, time: %.1f us\r\n",
       i, TIMER_COUNT_DIFF[i], TIMER_TIME_US[i]);
```

This is not proof of a physical UART. BSP_CFG_SCI_UART_TERMINAL_ENABLE and BSP_CFG_USER_CHARPUT_ENABLED are both zero. [lowlvl.c](src/smc_gen/r_bsp/mcu/all/lowlvl.c) waits on and writes to the BSP debugger character port. Verify actual terminal routing; using SCI requires a separate output configuration and appropriate board pins. Without a debugger terminal the waiting character routine could block.

This arrangement keeps expensive, unpredictable printf work out of the periodic ISR. Record samples first, then inspect the data.

## Reproduce it, one observation at a time

| Tools | Evidence from this repository |
| --- | --- |
| Project | [.project](.project), [.cproject](.cproject): e² studio managed build, HardwareDebug |
| Compiler | CC-RX v3.05.00, RXv3, C99, UTF-8; BSP 7.41 |
| SC components | MTU3/4 1.11.0, CMTW0 2.3.0, PORT 2.4.1 |
| Debug | [Saved HardwareDebug launch](RX26TFCDFP_MTU34_interrupt_measurement_timer%20HardwareDebug.launch) uses E2 Lite/FINE; reselect suitable local connection and board supply |
| Historical build | [HardwareDebug MAP](HardwareDebug/RX26TFCDFP_MTU34_interrupt_measurement_timer.map) records October 15, 2025 linker 3.05.00, includes MTU/CMTW/PORT objects and PResetPRG at 0xFFF80000. This establishes a previous linked artifact, not a warning-free current rebuild. |
| Historical capture artifact | measure.atkdl exists but is not decoded in this review; its name does not establish a measured waveform. |

1. Import the existing project; do not start with a blank SC project. Resolve the shared macro/symbol inconsistencies first and preserve generator user-code regions. Clean and build, review compiler diagnostics and the new MAP.
2. Disconnect all power stages. Power the board properly, connect E2 Lite/FINE, check device and voltage, download and confirm that main executes R_Config_MTU3_MTU4_Start().
3. **First look for any PB4 pulse.** If none, check TSTRA, TGIA3 IEN/IPR, ISR entry and GPIO direction before tackling microsecond accuracy.
4. **Then measure consecutive rising edges.** Compare with the SC 100 µs target and keep a full three-sample group.
5. **Only then measure high widths** for the three requested delays. Record scope sample rate, probe connection, trigger, min/max and mean.
6. After collection, inspect actual linked symbols (look at MAP), g_100_count, the raw start/stop, diff, float time and printf_flag. Confirm the compiled array length. For massive or plausible-but-wrong time values, look for counter turning points rather than blaming the oscillator.
7. Repeat with logging inactive and compare PB4 versus counter-derived interval. For comparisons between compiler options or algorithms, use the same clocks, counter and measurement windows; report measured and computed data separately.

| Sample | Requested µs | start | stop | diff | Derived µs | PB4 high µs | Monotonic interval? |
|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | 5 | measure | measure | measure | calculate | measure | check |
| 1 | 10 | ... | ... | ... | ... | ... | ... |
| 2 | 20 | ... | ... | ... | ... | ... | ... |

No new compiler run, flash programming or scope capture was performed for this rewrite. The earlier example, saved MAP and code are useful evidence, but belong to different categories.

Back to that 10 kHz current loop: first calibrate the ruler and agree on the timing window. Then replace the test delay with the algorithm you actually want to compare. Knowing what the number measures matters much more than displaying nanoseconds.

Vendor source and copyright notices remain unchanged; the earlier notes and snapshots have been preserved.
