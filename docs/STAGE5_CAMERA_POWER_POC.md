# Stage 5 — camera power proof of concept

Status: functional direct-power POC PASS on Sony a6000 (2026-11-27). Baseline v0.411 at `d48da295069a5bd005a6cd30e2d14f7a220f58a7`. The hardware test used the existing firmware, bootloader and fuses; a separate diagnostic firmware commit on this branch was not required for the test. Electrical qualification and final Stage 5 acceptance remain open.

## Evidence and working hypothesis

Previous operation of XIAO from a power bank without a USB data host showed approximately 3.2 V at Sony contact 5. The interval between logic supply becoming available and communication starting was estimated at 2–3 s. Logic supply may remain present for one or two minutes after camera shutdown. These observations motivate direct logic-rail power as the first candidate, not an established current budget or worst-case cold-start margin.

The upstream [E-mount pinout](https://github.com/weiziqian/E-mount-protocol-RE) identifies contact 5 as 3.15 V LOGIC_VCC, contact 3 as LOGIC_GND, contact 2 as motor LENS_POWER (5 V or battery voltage, negotiation not established), and contact 1 as motor ground. A manual lens emulator should not depend on motor power appearing before initialization. The motor-power conductor is parked on an isolated breadboard row, not connected to XIAO.

[Seeed forum guidance](https://forum.seeedstudio.com/t/can-i-connect-an-external-3-3v-power-to-the-3v3-pin/272174) says external supply at 3V3 is possible but recommends regulated VIN. The [linked user report](https://forum.seeedstudio.com/t/xiao-samd21-undervoltage-200mv-output-on-pin-10-with-digitalwrite-high/273514) describes a 3.3 V buck-powered board; it does not establish safe simultaneous USB and external power or a Sony rail's capacity. Review the actual XIAO schematic/revision and regulator behavior. If its LDO is XC6206, [Torex](https://www.torex-europe.com/products/voltage-regulators/low-iq/xc6206/) specifies operating input up to 6 V; never feed unknown motor rail into VIN.

## Hardware measurements — 2026-11-27

With the externally powered v0.411 prototype, 4.87 V was measured between Sony contacts 1 and 2 on the multimeter's 20 V DC range. LENS_POWER disappears when the a6000 enters sleep or is switched off. LOGIC_VCC remains present during sleep and temporarily after shutdown, consistent with previous observations. These are qualitative lifecycle observations and a steady-state voltage measurement; no transient waveform or current capacity was measured.

This strengthens the preference for LOGIC_VCC: using motor power alone would remove MCU supply during sleep, losing the retained protocol state needed by the existing 0x0B short-wake path. Do not assume every native lens subsystem remains powered during sleep; the communication subsystem must remain available or resume in time.

A conventional series diode would reduce the already-low logic supply and may introduce GPIO level mismatches. Prefer a low-drop reverse-current-blocking solution if required after electrical characterization; a diode is not a current limiter. Keep USB physically disconnected for an eventual direct-supply POC, and disconnect the external 3V3 supply path before attaching USB. Neither the current budget nor safe regulator reverse-feed behavior has been established.

## First measurements, no firmware changes

- Keep the existing A0 100k/100k logic-supply divider and USB-powered v0.411 baseline. A0 is both a communication supply gate and a profile programming safety interlock; do not repurpose it for motor-power sensing.
- Use a high-impedance multimeter (DC V) or appropriate isolated measurement setup to measure contact 5 against contact 3, and contact 2 against its motor-ground contact 1. Confirm ground relationship before sharing the MCU reference. Do not connect the uncharacterized rail to MCU power or ADC. Measure during mount/power-on, initial handshake, active shooting, idle, sleep, wake and shutdown. A multimeter may miss short transitions; use a scope or suitably rated high-impedance probe for timing.
- If telemetry is useful, add a separate optional A1 ADC channel on this branch, not A0. Example divider 100k top / 33k bottom yields about 1.24 V at 5 V, 1.84 V at 7.4 V and 2.98 V at 12 V; verify actual maximum/transients and ADC acquisition/reference before connection. For an externally USB-powered board only. Preserve A0 qualification and profile interlocks; avoid ADC sampling in the handshake path. No unpowered MCU input connection.
- Characterize XIAO separately using a current-limited regulated bench supply at the measured logic-rail voltage with USB disconnected and camera wires removed. Record cold-start peak and steady current, board rail stability, regulator reverse-feed behavior and timing; compare with any credible camera rail current rating. Do not test rail capacity by shorting or driving the camera into current limit.
- If adequate current headroom and protection are established, evaluate contact 5 as the candidate direct 3V3 supply path, with USB physically disconnected, independent current limiting/reverse-current protection as required, common logic ground and verified power-off GPIO behavior. Do not tie camera and USB supplies together. Keep the existing divider; ADC readings then track a ratio to MCU VDD and do not independently demonstrate absolute voltage or brownout margin.
- Capture cold rail rise, BODY_CS/VD and first valid reply with external instrumentation; compare fallback and stored profiles. Distinguish power-on reset from warm USB/powerbank tests. Keep the working USB recovery path.

## Decision

Prefer contact 5 for the first protected power POC, subject to measured current margin, reverse-feed checks and cold-start timing. Contact 2 is initially a measurement-only alternative, not an assumed available supply. No final supply design or Stage 5 acceptance is claimed.

## Load characterization observations

Initial observations showed 501 ADC counts (3232 mV estimated) with no additional load and 498 counts (3212 mV estimated) with 1 kOhm. With 470 Ohm the emulator entered Running at 276760 ms and aborted for qualified LOGIC_VCC loss at 276790 ms, then rearmed. This does not identify whether the rail physically fell, the ADC misread, or the body withdrew supply due to a failed session. Do not increase load or disable the electrical gate until independently measured. The current qualification thresholds are 370/310 counts and 3/12 ms. A diagnostic-only change keeps ADC sampling in Off mode and reports the raw sample at an active power-loss abort, without relaxing the output interlock. With USB power, use x to disable emulation before the passive measurement, s to inspect supply state, and measure contacts 5/3 directly; a body may deliberately switch off its rail when no lens responds. The 470 Ohm failure was subsequently traced to a mechanical connection problem; the corrected measurements below supersede that initial observation. Remove the added load before ordinary operation.

## Completed load characterization — 2026-11-27

Measurements used the existing 100k/100k divider and USB-powered XIAO ADC (nominal 3.3 V reference assumption). Currents are calculated from estimated rail voltage and nominal resistor values, not measured directly. No extra load was applied for the direct-power POC.

| Added load | Active ADC | Active estimated V | Active added mA | Sleep ADC | Sleep estimated V | Sleep added mA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| None | 501 | 3.232 | 0 | 477 | 3.077 | 0 |
| 1 kOhm | 498 | 3.212 | 3.21 | — | — | — |
| 470 Ohm | 497 | 3.206 | 6.82 | — | — | — |
| 330 Ohm | 496 | 3.200 | 9.70 | — | — | — |
| 220 Ohm | 497 | 3.206 | 14.57 | 473 | 3.051 | 13.87 |
| 150 Ohm | 496 | 3.200 | 21.33 | 469 | 3.025 | 20.17 |
| 100 Ohm | 492 | 3.174 | 31.74 | 430 | 2.774 | 27.74 |

At 100 Ohm, sleep remained stable near 2.78 V and the camera woke normally with the short handshake while XIAO was externally powered. The sleep rail droops more than the active rail. The 50 Ohm test was deliberately not performed. These readings do not establish absolute rail accuracy, maximum current, or transient margin.

## Direct camera power — functional POC PASS, 2026-11-27

USB and the camera were disconnected, the load resistor was removed, and the A0 100k/100k divider and XDETECT resistor were retained. Sony contact 5 was connected directly to XIAO 3V3, with the existing common logic ground and signal connections. The motor rail remained unused. The initial no-LED attempt was traced to a mechanical electrical connection fault; correcting the connection restored operation. USB-powered recovery also worked before the corrected attempt.

With the existing v0.411 firmware and no USB attached, observations included illumination of the green and yellow LEDs, lens recognition, sleep and wake, removal/reinstallation while the camera was off followed by startup, and live lens exchange with the camera on. These are functional observations on the a6000, not quantified timing or endurance measurements. No firmware change was needed to achieve body-powered operation.

### Follow-up qualification

- Measure actual XIAO supply voltage at its 3V3/GND pads under camera-only power in active, sleep and wake states. The present A0 conversion assumes 3.3 V VDD and becomes ratiometric with direct power; it cannot independently measure absolute supply voltage.
- Characterize current draw, startup transients, cold-start margin, and regulator reverse-feed behavior when suitable equipment is available. Preserve physical USB isolation whenever the direct supply is connected.
- Consider independent internal ADC reference or scaled VDD measurement and a low-duty-cycle undervoltage warning, initially targeting 2.8 V with hysteresis. Verify ADC configuration and calibration, protect timing and the existing profile-programming interlock, and avoid confusing the existing LED meanings. This is a proposed firmware enhancement, not implemented here.
- Repeat photo/EXIF, aperture, sleep/wake and power-cycle tests with retained profiles; test production build and other bodies separately. Final hardware protection, mechanical mounting, and production qualification remain open.

## First body-powered voltage observations and sleep optimization

Approximate readings were 3.2 V in active operation and 3.1 V with the camera asleep or switched off while the rail remained powered. The lowest observed reading was 3.06 V. The handheld meter's accuracy and transient response are not trusted; these are approximate observations, not calibrated minimum voltage or brownout margin.

The first low-risk power optimization is SAMD21 IDLE0, entered with WFI only from the fully Suspended state, at the end of the main loop, with no active USB serial session or trace dump. The existing UART shutdown, LENS_CS/TX LOW, EIC BODY_CS rising-edge ISR, ADC gate, SysTick and short-wake state machine are retained. An interrupt-masked recheck prevents sleeping through an already observed wake; enabled pending interrupts wake the CPU and run when unmasked. IDLE0 stops the CPU clock only; it is not deep standby and periodic interrupts still wake the loop. See [Microchip SAM D21 Power Manager](https://developerhelp.microchip.com/xwiki/bin/view/products/mcu-mpu/32bit-mcu/sam/samd21-mcu-overview/peripherals/pm/) and [Arm Cortex-M0+ WFI](https://support.arm.com/documentation/dui0662/b/The-Cortex-M0--Instruction-Set/Miscellaneous-instructions/WFI?lang=en).

Debug LEDs are suppressed during Suspended; the hardware power LED cannot be disabled by firmware. The SUSPENDED_IDLE_ATTEMPTS status counter records attempted WFI entries, not time asleep or measured energy saved. This change does not alter clock frequencies, ADC reference, protocol timings, flash profiles or USB configuration. Compile both environments and compare repeated sleep/wake, cold start, live exchange, EXIF, and USB diagnostics with the v0.411 baseline before acceptance. Record direct supply voltage during sleep; quantify actual current reduction only when suitable measurement equipment is available. Deep standby and further peripheral clock gating are deferred until this stage is verified.

### IDLE0 functional acceptance — 2026-11-27

Body-powered operation was confirmed with the IDLE0 sleep optimization build at `1eeda80d8b931f4a2fbbdc38e8129c68f9761cc8`: software-controlled LEDs extinguish when the camera enters sleep, half-pressing the shutter wakes the camera and adapter almost immediately, and the normal LED indication returns. The handheld multimeter indicates no discernible change in rail voltage relative to the previous build, within its stated uncertainty. Functional sleep/wake behavior: PASS on a6000. Actual WFI residency, wake latency, supply current reduction, transient voltage and long-duration reliability were not instrumentally measured. Production build, other camera bodies and deeper sleep modes are not covered by this acceptance.

## Core firmware closure decision

The functional Stage 5 prototype was selected for merge as v0.5.0, without an undervoltage LED warning or deeper sleep implementation. Production mode keeps software-controlled LEDs disabled. The next firmware milestone is manual zoom support, followed by systematic cross-body compatibility testing. Mechanical integration proceeds in parallel using separately purchased SELP1650 service contact assemblies rather than a donor lens. Outstanding electrical and production qualification items remain explicitly open.

## Extended body-powered OFF-state retention — 2026-11-29

| Parameter | Observation |
| --- | --- |
| Camera | Sony a6000 |
| Supply | Ukiyo powered directly from body, no USB supply |
| Start (Europe/Warsaw) | 04:17, battery indication 90% |
| Auto power save | 1 minute |
| Initial sleep | Screen extinguished after approximately one minute; only the green hardware power LED remained illuminated |
| Camera switch | Moved to OFF approximately five minutes into the initial observation; exact transition time not recorded |
| End | 13:16, battery indication 60% on wake |
| Elapsed time | 8 h 59 min |
| Indicated battery loss | 30 percentage points; mean 3.34 percentage points/hour across the complete observation |
| Post-wake | Green LED still illuminated before switching ON; normal yellow LED indication returned on wake; battery indication subsequently dropped to 59% with display active |

The persistent hardware power LED indicates that the adapter continued to receive sufficient supply for LED illumination while the camera switch was OFF. Normal wake after the overnight interval is a functional PASS; continuous MCU state and exact protocol wake path were not instrumentally verified. The LED observations are endpoint and initial observations, not a continuous recording. This confirms a substantial whole-system indicated battery loss under this setup, not the adapter's isolated current or a measured IDLE0 energy saving. The exact installed firmware commit, build environment, lens profile, battery condition/capacity, actual current, rail voltage and WFI residency were not recorded. The 59% reading after further active operation is not used for the primary rate. Battery gauge readings may be nonlinear and load-dependent.

A native-lens comparison was planned for the following day and subsequently performed (see below). Use the same battery, similar initial charge, ambient conditions, one-minute sleep timeout, equivalent switch-to-OFF procedure and elapsed time, and record the indication immediately after switch-on and again after a consistent active interval. If feasible, a separate body-only control can distinguish baseline OFF-state consumption from native-lens retention. Do not connect USB to the directly body-powered XIAO. No additional power-management changes were made on the basis of this observation.

## Native-lens overnight reference — 2026-11-29 to 2026-11-30

| Parameter | Observation |
| --- | --- |
| Camera | Sony a6000 |
| Lens | Sony E PZ 18–105 mm F4 G OSS (SELP18105G) |
| Adapter | No Ukiyo attached |
| Start (Europe/Warsaw) | 2026-11-29 22:07, battery indication 90% |
| End (Europe/Warsaw) | 2026-11-30 08:52, battery indication 88% |
| Elapsed time | 10 h 45 min |
| Indicated battery loss | 2 percentage points; mean 0.186 percentage points/hour |

The reference was intended to follow the preceding Ukiyo test procedure (one-minute auto power save and switch to OFF approximately five minutes after starting). The start/end indications and times were recorded; actual switch transition time, sleep behavior, battery identity, ambient conditions and post-wake active interval were not independently confirmed for this reference. No continuous current or rail-voltage measurement was made.

### Comparison with Ukiyo direct-power retention

| Metric | Ukiyo (2026-11-29) | Native SELP18105G (2026-11-29/30) |
| --- | ---: | ---: |
| Elapsed time | 8 h 59 min | 10 h 45 min |
| Initial battery indication | 90% | 90% |
| Final battery indication | 60% | 88% |
| Indicated battery loss (percentage points) | 30 | 2 |
| Mean indicated loss (percentage points/hour) | 3.340 | 0.186 |
| Relative indicated loss rate | 17.95× | 1× |
| Illustrative equivalent average battery current at 1020 mAh nominal capacity | 34.1 mA | 1.9 mA |

The mean indicated loss rate with Ukiyo is approximately 18 times that of the native-lens reference, an excess of approximately 3.15 percentage points/hour. At an assumed nominal battery capacity of 1020 mAh, that difference corresponds to approximately 32.2 mA equivalent average battery-side current. These estimates use the full observation intervals, including the initial active/sleep period, and assume linear battery indication and nominal usable capacity. They are not direct measurements of OFF-state current, XIAO current, LOGIC_VCC current, or energy consumption. The small native-lens indication change is particularly sensitive to gauge resolution and load-dependent readings.

The functional direct-power and IDLE0 sleep/wake PASS results remain valid, but the substantial excess indicated battery drain identifies power retention and suspended-state consumption as unresolved engineering priorities. The observation does not establish whether the dominant cause is MCU consumption, board peripherals or the hardware power LED, persistent camera-side rail retention, or another camera/adapter interaction. The native reference does not demonstrate that the camera removed LOGIC_VCC. Further qualification should distinguish these mechanisms using direct current and voltage measurements over the active, sleep and switch-OFF states, followed by a repeatable overnight comparison. A body-only reference and separate characterization of XIAO at the observed logic-rail voltage would help isolate the sources. Preserve electrical isolation from USB during body-powered operation and existing short-wake functionality.

No firmware changes or final electrical acceptance are implied by these measurements.

## Energy efficiency follow-up — deferred (2026-11-30)

Further power-consumption investigation and firmware power-management optimization are deferred to a later stage, tracked in [issue #8](https://github.com/VitoGrab/Ukiyo-E-mount/issues/8). No specific later stage number is assigned. Stage 6 manual zoom development continues independently.

One additional overnight comparison using the production firmware is planned. Record the exact firmware commit, build environment, initial and final battery indications, elapsed time and sleep/OFF procedure. Use comparable conditions where feasible. No production-build endurance result is available yet.

The existing Stage 5 functional PASS is retained. Energy efficiency and final electrical qualification remain open. No further investigative power tests or power-management changes are planned at the current stage.

## Stage 7 planning evidence — 2026-12-01

Maintainer-reported series current measurements, DEV firmware: Running 27.8 mA; Suspended (IDLE0) 24.7 mA. Production baseline and instrument burden voltage remain unrecorded. Manual XDETECT release while asleep cuts XIAO power almost immediately; reconnecting wakes the body. While awake, release enters the no-lens state and reconnect restores emulation. The Techart [shutdown change](https://github.com/weiziqian/E-mount-impl-on-Techart-EA9/commit/c233b2bd0029472e94ba85a5cce158ca24fe0a14) is a fallback candidate only. Preserve XDETECT resistor and hardware LED for now. Stage 7 should investigate removing the A0 supply divider and polling in production, preserving safe detached USB maintenance, disabling unnecessary USB/peripherals, active IDLE0, retained-RAM standby and optional clock optimization. A0 is reserved for future aperture sensing; do not assume production wiring includes the divider. No implementation or electrical qualification is claimed. Advise users to detach the adapter for extended non-use.
