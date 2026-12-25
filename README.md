<h1 align="center">stm32-sync-buck-converter</h1>
<p align="center"><b>Synchronous buck converter with constant-voltage and constant-current control on an STM32F103.</b></p>

> [!IMPORTANT]
> **In development.** Testing and tuning are not finished. Efficiency, temperature and load-step response have not been measured yet, and values in this repository may change.

> [!NOTE]
> **How this page was made.** The circuit design, the measurements and the test reports behind this page are my own work. Claude compiled this repository and prepared this README from them. It also added the calculations and the simulation in [`analysis`](analysis), and the values read back from the oscilloscope pictures. I have not personally checked the compilation or this README.

![The assembled board](docs/img/board-top.jpg)

A 12 V input test board with two IRFZ44N MOSFETs and an IR2110S driver. An STM32F103 reads the output voltage and current from an INA226 every 2 ms and adjusts the duty cycle. It is the first stage of a four-switch buck-boost supply, and this page follows it from the first PWM signal to the closed loop.

> [!WARNING]
> There is no hardware over-current or over-voltage protection. The firmware limits react in milliseconds, so a hard short can destroy the MOSFETs.

**Stages:** [1 PWM](#stage-1-variable-pwm) · [2 Low-side test](#stage-2-low-side-switching-and-dead-time) · [3 Design](#stage-3-design) · [4 Schematic](#stage-4-schematic) · [5 Board](#stage-5-circuit-board) · [6 Open loop](#stage-6-open-loop) · [7 Closed loop](#stage-7-closed-loop) · [Results](#calculated-and-measured) · [Limits](#design-limits) · [Next steps](#next-steps) · [References](#references)

## Specifications

| | |
|---|---|
| Input | 12 V |
| Output | Set from 0 to 6 V. Reaches 5.26 V with an 11 Ω load, because duty is capped at 50 % |
| Tested current | 0.63 A closed loop, 1.11 A open loop |
| Current limit | 0 to 600 mA, 300 mA at power-up |
| Switching | 50 kHz, 597 ns dead time |
| Control | Voltage and current errors share one integrator, about 30 Hz crossover |
| Firmware trips | 700 mA, 7 V, or loss of the INA226. Reset to restart |
| Board | 100 × 50 mm, single-sided, etched at home |

## How it works

![One switching cycle: current path, gate signals, switch node and inductor current](docs/img/switching-cycle.gif)

Q1 connects the inductor to the input. When Q1 is off, Q2 carries the inductor current instead of a diode, which is what makes the converter synchronous. The two must never conduct together, so both stay off for 597 ns at every transition. The waveforms in this animation are calculated.

## Stage 1: Variable PWM

The first step was a PWM signal with a fixed frequency of 50 kHz and a duty cycle that follows a rotary encoder.

![PWM duty cycle from 2 % to 95 %, oscilloscope captures](docs/img/pwm-duty.gif)

These are captures of the STM32 output at 2, 32, 50, 72 and 95 % duty.

| Encoder module | Its outputs A and B while turning |
|---|---|
| <img src="docs/img/encoder-module.jpg" width="400" alt="Rotary encoder on a small module with three resistors and three capacitors"> | <img src="measurements/scope/18-encoder-a-b.png" width="440" alt="Encoder outputs A and B on the oscilloscope"> |

The encoder was turned into a small plug-in module. Each contact has a 10 kΩ resistor and a 100 nF capacitor, a time constant of 1 ms, to smooth the contact bounce. TIM2 counts the pulses. In the finished converter the same module sets the output voltage and the current limit.

## Stage 2: Low-side switching and dead time

Before building a half bridge, a single low-side IRFZ44N was driven through the IR2110. A small incandescent lamp was the load, so the effect of the duty cycle could be seen by eye. The gate resistor is the same 22 Ω as on the final board.

![Hand-drawn low-side test circuit: STM32, IR2110, IRFZ44N and a lamp](docs/img/low-side-test-circuit.jpg)

| PWM and gate | PWM and drain |
|---|---|
| ![PWM above, MOSFET gate below](measurements/scope/10-low-side-gate.png) | ![PWM above, MOSFET drain below](measurements/scope/11-low-side-drain.png) |

First the gate was compared with the PWM, then the drain. The MOSFET does not follow the PWM immediately. This matters in a synchronous buck, because two MOSFETs conducting at once would short the input supply. Zooming in on the drain shows how long the delay is:

![Switching delays of the MOSFET: 640 ns to turn off, 300 ns to turn on](measurements/scope/08-mosfet-delay-low-side-test.png)

The drain starts to rise 440 ns after the turn-off command and finishes after 640 ns. The MOSFET starts to conduct 300 ns after the turn-on command. The last 200 ns also depend on the lamp, which has to charge the output capacitance, so taking the full 640 ns is the cautious choice. In a half bridge, Q2 may only be told to turn on once Q1 is certain to be off first:

```math
t_{dead}>t_{off}-t_{on}=640-300=340\ \text{ns}
```

600 ns was chosen, close to twice the minimum. An earlier firmware version had used 400 ns. TIM1 inserts the dead time in hardware [[1]](#references), in 43 steps of 13.9 ns, which gives 597 ns and a margin of 257 ns.

## Stage 3: Design

The target was 5 V from a 12 V LED power supply, up to 2 A at 50 kHz, with first tests at 1 A and below. Several parts are salvaged and their limits are unknown, so the target was kept modest.

### Part choices

"Chosen because" is the reason recorded while the board was designed. "Check" is a calculation redone for this page by [`analysis/design_calc.py`](analysis/design_calc.py).

| Part | Chosen because | Check |
|---|---|---|
| **Q1, Q2: IRFZ44N** | In stock, 55 V rating, low on-resistance [[3]](#references). The parts are of uncertain origin, so their timing was measured | No heatsink. With [all the losses](#calculated-and-measured) counted, Q1 dissipates at most about 0.2 W at 1.11 A, a rise of about 13 °C. Not measured |
| **U2: IR2110S** | In stock. Drives both sides and has separate HIN and LIN inputs, so the firmware sets the dead time | 10 ns channel mismatch [[2]](#references) against 597 ns |
| **D1: UF4007** | Fast enough for a bootstrap diode: 75 ns [[5]](#references), where 100 ns is allowed [[4]](#references). FR107 was too slow, and a hot Schottky would leak charge | At 12 V that leakage hardly matters. The 10 mA maximum of a hot 1N5819 [[13]](#references) would drain about 20 mV per cycle, and its lower drop would give the driver about 0.5 V more |
| **C3 + C4: 4.7 µF + 100 nF** | In stock. The ceramic supplies the fast edge and the electrolytic holds the charge | [0.37 to 1.1 µF](#bootstrap-supply) with a ×15 margin |
| **L1: 60 µH toroid** | Salvaged, with a suitable core and thick wire. Estimated from the core first, then measured | [0.97 A](#inductor) of ripple |
| **C7: 1000 µF low-ESR** | Two 1000 µF parts were measured and the one with the lower ESR was fitted | [49 mV](#output-capacitor) instead of 126 mV |
| **C9 + C10: 100 µF + 100 nF** | Enough for a 1 A start. The ripple rating of the salvaged part is unknown | 0.49 A RMS at 1 A, 0.99 A at 2 A |
| **R3, R4: 22 Ω** | The 220 Ω and 330 Ω parts in stock would switch too slowly | 0.55 A peak gate current |
| **R5, R6: 10 kΩ** | Hold the gates low while the driver has no supply | |
| **R1, R2: 10 kΩ** | Hold the driver inputs low while the STM32 pins float during reset | |
| **R9, R10: 330 Ω** | Damp the ringing seen on the PWM pins and protect the driver inputs | HIN still sees 3.19 V |
| **R7: 0.1 Ω** | Makes the inductor current visible on an oscilloscope. The 5 and 10 mΩ shunts in stock would give only 10 mV at 1 A | 128 mW at 1.11 A |
| **R8: 4.7 kΩ** | Discharges C7 when the input is removed | Time constant 4.8 s |
| **INA226** | High-side sensing, see [stage 7](#current-and-voltage-sensing) | Full scale is 0.84 A with this shunt |

No reason was recorded for the exact values of C5 and R8, or for choosing 50 kHz.

### Inductor

<img src="docs/img/inductor-sketch.jpg" width="620" alt="The salvaged inductor beside a sketch of its dimensions: 17 mm outside, 8.8 mm inside, 9.5 mm high, 25 turns of 1.5 mm wire">

<img src="docs/img/inductor-tester.jpg" width="620" alt="Component tester reading 0.06 mH, with the inductor beside it">

The inductor had no markings. The core type, its dimensions and 25 turns gave an estimate of 56.6 µH, and an LCR-T4 tester read 0.06 mH. Repeating the estimate with a permeability of 75, the value for yellow and white iron powder [[7]](#references), gives 59 µH.

The ripple current was meant to stay within 40 % of the maximum output current, the upper end of the usual 20 to 40 % range [[6]](#references). With 60 µH it is

```math
\Delta I_L=\frac{(V_{in}-V_{out})\,D}{L\,f_{sw}}=\frac{(12-5)\cdot 0.417}{60\,\mu\text{H}\cdot 50\,\text{kHz}}=0.97\ \text{A}
```

That is 49 % of 2 A, a little above the criterion, which would need 73 µH. The [measured ripple](#inductor-current) is lower and meets it. The peak current at 2 A would be 2.49 A, and the saturation current is unknown.

### Output capacitor

| Fitted: 1014 µF, 0.05 Ω | Not used: 880 µF, 0.13 Ω |
|---|---|
| ![Component tester reading of the fitted capacitor](docs/img/capacitor-fitted.jpg) | ![Component tester reading of the capacitor that was not used](docs/img/capacitor-rejected.jpg) |

At 50 kHz almost all of the output ripple comes from the ESR [[6]](#references)[[8]](#references):

```math
\Delta V_{ESR}=\Delta I_L\cdot ESR=0.97\cdot 0.05=49\ \text{mV}\qquad
\Delta V_C=\frac{\Delta I_L}{8\,f_{sw}\,C}=2.4\ \text{mV}
```

L1 and C7 resonate at 645 Hz.

### Bootstrap supply

The source of Q1 follows the switch node, so its gate has to be driven about 10 V above 12 V. C3 and C4 store that supply and recharge through D1 whenever Q2 pulls the switch node to ground. The charge taken per cycle is

```math
Q=Q_g+\frac{I_{QBS}}{f_{sw}}+Q_{ls}=63+4.6+5=72.6\ \text{nC}
```

About 11 V should reach the capacitor, and the IR2110 asks for at least 10 V [[2]](#references). Two ways of sizing it give different numbers, because they allow a different drop:

| Method | Minimum | With the ×15 margin of [[4]](#references) |
|---|---|---|
| 1 V of drop, so the driver stays above 10 V: *C* = *Q* / 1 V | 73 nF | 1.09 µF |
| Equation 2 of [[4]](#references): twice (2*Q*<sub>g</sub> + *I*<sub>QBS</sub>/*f*<sub>sw</sub> + *Q*<sub>ls</sub>), divided by the whole 10.9 V supply | 25 nF | 373 nF |

The fitted 4.8 µF is well above both and droops by 15 mV per cycle.

## Stage 4: Schematic

![Schematic of the power stage](docs/img/schematic.svg)

R7 sits between the inductor and the output capacitor, where it shows the inductor current. The driver supply comes straight from the 12 V input. The microcontroller, INA226, OLED and encoder are on a breadboard:

| STM32 pin | Goes to |
|---|---|
| PA8 | J3, high-side input |
| PB13 | J2, low-side input |
| 3.3 V, GND | J1, J8 |
| PA0, PA1 | Encoder A, B |
| PB0 | Encoder button, to GND |
| PB6, PB7 | SCL, SDA of the INA226 (address 0x44) and the SSD1306 128×32 OLED |

## Stage 5: Circuit board

![Board layout in the KiCad editor](docs/img/pcb-kicad.png)

- Single-sided, so it can be etched at home. A printed board was chosen over perfboard because parts are easier to replace on it.
- The path carrying the inductor current is 2 mm wide. The 12 V feed is 1 mm at its widest, and signals are 0.8 mm.
- The ground of C5, C6 and C10 sits on a separate island. A wire link, the short red track, joins it to the main ground.
- The IR2110S is a 16-pin SOIC and sits on a [home-made adapter](hardware/ir2110s-adapter).

![The same board as a KiCad layout, toner, etched copper, solder side and finished assembly](docs/img/design-to-board.gif)

| Solder side | Lit from behind |
|---|---|
| ![Tinned solder side](docs/img/solder-side.jpg) | ![Solder side with light behind the board](docs/img/solder-side-backlit.jpg) |

![Inductor, output capacitor and shunt on the finished board](docs/img/power-stage.jpg)

## Stage 6: Open loop

![Open-loop test with the multimeter at 5.000 V and the oscilloscope](docs/img/open-loop-bench.jpg)

In the first tests the encoder set the duty cycle directly, which also made it possible to look at other output voltages than 5 V. The load was increased in three steps:

| Load | Current | Notes |
|---|---|---|
| none | | 5.149 V at the output |
| 22 Ω | 0.22 A | 4.988 V at the same setting |
| 5.6 Ω | 0.89 A | |
| 4.2 Ω | 1.11 A | 111.0 mV across R7. The aim was 1.2 A, to push the board a little. Ran for a long time without problems |

<img src="docs/img/load-test.jpg" width="420" alt="Test with a 4.2 Ω load on a heatsink. The multimeter reads 111.0 mV across R7">

| Dead time, 600 ns | Q1 gate-source voltage, 9.6 V |
|---|---|
| ![Dead time between the two driver inputs](measurements/scope/01-dead-time-600ns.png) | ![Q1 gate, Q1 source and their difference](measurements/scope/03-q1-vgs-bootstrap.png) |

The first capture shows the dead time between the two driver inputs. The second shows that the bootstrap supply works and the high-side MOSFET switches cleanly: Q1 sees 9.6 V between gate and source. At 20 V per division the oscilloscope reads in steps of 0.8 V, so this can't tell whether the supply is just below or just above the 10 V recommended for the driver. Either way there is [little margin](#design-limits).

Dead time also costs duty. With load, the gap subtracts from the high-side pulse, so 5 V needs a commanded duty of about 0.447 instead of 0.417.

![Output voltage, DC coupled above and AC coupled below](measurements/scope/05-vout-dc-and-ripple.png)

The output ripple is about 40 mV, less than 1 % of the output. The large bursts are not included in that figure. They are not the switching edges of this converter: they come every 42 to 46 µs in four different captures, while the converter switches every 20 µs. The 12 V supply is a possible source, but this has not been checked.

### Inductor current

R7 is on the high side, so one probe goes on each end and the oscilloscope subtracts the two. The difference, in purple, is the inductor current.

![Both ends of R7 and their difference, with cursors 80 mV apart](measurements/scope/09-inductor-current-200mV-scale.png)

![Measured and calculated inductor ripple](docs/img/chart-inductor-ripple.png)

Cursors on the outer peaks gave 80 mV, or 0.8 A, which meets the 40 % criterion. Reading the trace itself back from the captures gives 59 to 65 mV, or about 0.65 A. The ripple is the same at 22 Ω and 11 Ω, as it should be, because it does not depend on the load. The calculation predicts 0.97 A.

The slopes narrow this down. The rising slope depends on the input voltage and the falling slope does not, yet they imply 94 µH and 91 µH. An error in the input voltage would affect only one of them.

The likely reason is the core itself. The permeability of this iron powder rises with the AC flux in it, and its rated value is taken at 10 gauss. Here the peak is about 300 gauss, where the manufacturer's curve gives 1.39 times the rated value [[12]](#references). That turns the 59 µH from the core into 81 µH and the ripple into 0.72 A, close to what was measured. It assumes that the core really is this material. Measuring the inductor in use at 50 kHz would confirm it.

## Stage 7: Closed loop

![Closed-loop setup with the STM32, INA226, OLED and encoder](docs/img/closed-loop-bench.jpg)

### Current and voltage sensing

The current is measured on the high side so that the ground connection stays intact. An op-amp with a high CMRR could do it, but it would need a supply above the measured rail, and a boost converter just for that makes little sense in the final design. The INA226 accepts rails up to 36 V and has its own ADC, so the STM32 reads it over I²C [[9]](#references). One extra wire gives it the output voltage, without a divider.

R7 was placed in series with the inductor to see its waveform, and was reused here. In steady state the average inductor current equals the load current. Each 332 µs conversion spans more than 16 switching periods, so the reading is the load current.

The input range of the INA226 is ±81.92 mV, or 0.84 A with this shunt. Without a filter, the ripple peaks would pass that limit at a load of about 0.5 A. Behind the filter described below there is room up to about 0.78 A, which is why the current limit stops at 600 mA and the trip is at 700 mA.

### Sense filter

![Wiring between R7 and the INA226, with the filter](docs/img/ina226-wiring.png)

The wiring combines three sources:

- **Filter:** the datasheet puts up to 10 Ω in each input and 0.1 to 1 µF between them, and asks for a Kelvin connection at the shunt [[9]](#references).
- **Module:** a diagram on the Particle forum shows the same filter on this type of module with an external shunt [[10]](#references).
- **Leads:** the wiring diagram of a Japanese INA226 module asks for the sense leads to be twisted [[11]](#references).

| Capacitor on the module pads | Resistors and twisted leads |
|---|---|
| <img src="docs/img/ina226-filter.jpg" width="340" alt="Film capacitor soldered to the pads of the INA226 module"> | <img src="docs/img/ina226-twisted-leads.jpg" width="340" alt="Two 10 ohm resistors and a twisted pair going to R7"> |

The two 10 Ω resistors were matched. The capacitor sits where the module's own shunt used to be, right at the inputs. The twisted leads pick up less noise. The corner frequency is

```math
f_c=\frac{1}{2\pi\,(2R)\,C}
```

| Capacitor | Corner | 50 kHz ripple left, calculated | Measured |
|---|---|---|---|
| 0.1 µF | 80 kHz | 85 % | no visible change |
| 1.427 µF, marked 1.5 µF | 5.6 kHz | 11 % | 22 to 24 % |

With 0.1 µF the corner is above the switching frequency, so the ripple goes straight through. The larger one was a film capacitor marked 155, measured at 1.427 µF before it was fitted, a little above the range in the datasheet. It removes most of the ripple:

| Across R7, before the filter | At the INA226, after 1.427 µF |
|---|---|
| ![Ripple across R7 with an 11 ohm load](measurements/scope/12-sense-before-filter-11ohm.png) | ![Ripple after the filter with an 11 ohm load](measurements/scope/13-sense-after-1427nF-11ohm.png) |

![Sense filter response, calculated and measured](docs/img/chart-sense-filter.png)

Both capacitors seem to attenuate less than calculated. Part of this must be measurement error, because a passive filter cannot give the 104 % read with 0.1 µF. The readings are 5 to 9 mV too high, one or two steps of the oscilloscope at 100 mV per division. Whether the filter itself is also weaker than calculated is still open.

### Calibration

Even with a quiet input the INA226 did not agree with the multimeter. Three loads show the same ratio, so it is a gain error and not noise:

| Load | R7, multimeter | R7, INA226 | Error |
|---|---|---|---|
| 22 Ω | 21.4 mV | 18.55 mV | −13.3 % |
| 11 Ω | 40.1 mV | 34.8 mV | −13.2 % |
| 7.6 Ω | 55.5 mV | 48.1 mV | −13.3 % |

The voltage reading was about 5 % high, with the same ratio at [six points](measurements/ina226-voltage-calibration.csv) from 1.5 to 6 V. The datasheet allows 0.1 % for both [[9]](#references). The cause is not known, but some explanations can be ruled out:

- **Filter resistors:** without them the current reading fell by another 1.5 %.
- **Wires and solder joints:** the multimeter showed the full shunt voltage at the pins of the module too.
- **Ripple:** the reading at 22 Ω stayed at about 185 mA after the larger filter capacitor was fitted.
- **A shared reference error:** it would move both readings in the same direction.

A faulty or non-genuine chip is possible, but it has not been tested. Two factors in the firmware, 1.153 for current and 0.951 for voltage, bring the readings in line.

![INA226 shunt voltage before and after calibration](docs/img/chart-current-calibration.png)

The output was then swept between 0 and 6 V and compared again at many points. Both instruments read the same two points on R7, so its exact value does not affect this comparison. It does affect the current, and an ammeter in series gave 0.098 Ω. The component tester had shown 0.11 Ω.

### Control

```mermaid
flowchart LR
    VS["Voltage set point<br>2 V/s ramp"] --> EV(("−")) --> KV["× Kv"] --> MIN{"smaller"}
    CS["Current limit"] --> EI(("−")) --> KI["× Ki"] --> MIN
    MIN --> INT["Integrator<br>0 to 50 % duty"] --> PWM["TIM1<br>50 kHz"] --> STAGE["Power stage"]
    STAGE --> INA["INA226<br>every 2 ms"]
    INA -- Vout --> EV
    INA -- Iout --> EI
```

Every 2 ms the firmware turns the voltage and current errors into duty steps and adds the smaller one to a single integrator. When the load draws less than the limit, the voltage error wins. Otherwise the current error does. With only one integrator there is no jump when the two change over.

**Voltage loop.** The gain is set for a 30 Hz crossover, well below the 645 Hz resonance:

```math
k=2\pi f_c T_s=2\pi\cdot 30\cdot 0.002=0.377
```

The output filter settles within a few milliseconds, so the power stage can be treated as a plain gain. With one sample of delay the gain could then rise 2.65 times before the loop oscillates. This gain depends on the input voltage and not on the load. This is a simplified model, and the load-step response has not been measured.

**Current loop.** The shunt also carries the capacitor current, which made this loop oscillate in simulation at full gain. The gain was cut to 0.2, which with the 7.6 Ω design load gives the factor of 1.52 in the firmware. Unlike the voltage loop, its gain rises as the load resistance falls. See [design limits](#design-limits).

**Soft start.** The set point rises at 2 V/s, so charging C7 takes only about 2 mA.

**Operation.** The encoder no longer sets the duty cycle. It sets the target voltage in 100 mV steps, or the current limit in 10 mA steps, and pressing it switches between the two. The display shows the new setting for 1.5 s and then returns to the measured voltage and current. A `CC` in front of the voltage means that the current limit is active.

### Constant voltage

The voltage loop was tested first, without a current limit. Set to 5 V, the output stays there with and without a load:

![Display and multimeter at 5 V, without a load and with 11 ohm](docs/img/cv-5v.jpg)

The same check was repeated over the whole range:

![Output voltage error against the set point](docs/img/chart-cv-error.png)

| Load | Set | Measured | Current |
|---|---|---|---|
| none | 5.000 V | 5.001 V | |
| 11 Ω | 5.000 V | 4.995 V | 448 mA |
| 11 Ω | 1.000 V | 0.999 V | 90 mA |
| 7.6 Ω | 5.000 V | 4.992 V | 631 mA |

Of 23 loaded points up to 5 V, 17 are within 8 mV, about one timer step. The other six are off by 14 to 96 mV and have not been repeated. The largest, 3.496 V at a setting of 3.4 V, is exactly 100 mV above the pattern of its neighbours and may be a typing error. All readings are in [the CSV](measurements/cv-closed-loop.csv). The loop was also checked at 22 Ω, but those readings were not kept.

### From constant voltage to constant current

![The operating point moving between constant voltage and constant current with an 11 Ω load](docs/img/cv-cc.gif)

The set voltage and the limit were raised in turn, first without a load and then with 11 Ω. The display shows what the INA226 reads, and the multimeter shows the voltage across R7.

| Load | Set | Limit | R7 voltage | Current from R7 | Output | Mode |
|---|---|---|---|---|---|---|
| none | 2.0 V | 300 mA | 0.0 mV | 0 mA | 2.000 V | CV |
| 11 Ω | 2.0 V | 300 mA | 17.5 mV | 179 mA | 2.000 V | CV |
| 11 Ω | 3.3 V | 300 mA | 29.0 mV | 296 mA | 3.300 V | CV |
| 11 Ω | 3.7 V | 300 mA | 29.5 mV | 301 mA | 3.357 V | CC |
| 11 Ω | 4.1 V | 300 mA | 29.5 mV | 301 mA | 3.357 V | CC |
| 11 Ω | 4.1 V | 390 mA | 36.0 mV | 367 mA | 4.100 V | CV |
| 11 Ω | 6.0 V | 390 mA | 38.3 mV | 391 mA | 4.360 V | CC |
| 7.6 Ω | | 500 mA | 49.1 mV | 501 mA | 3.961 V | CC |

## Calculated and measured

| Quantity | Calculated | Measured |
|---|---|---|
| Inductance | 59 µH from the core, 81 µH with the AC flux | 0.06 mH on the tester, 91 to 94 µH from the slopes |
| Inductor ripple | 0.97 A at 60 µH, 0.72 A at 81 µH | 0.65 to 0.8 A |
| Output ripple | 49 mV | about 40 mV |
| Dead time | 597 ns | 600 ns |
| Q1 gate-source voltage | about 11 V | 9.6 V, in steps of 0.8 V |
| Shunt | 0.1 Ω, marked | 0.098 Ω |
| Output at the 50 % duty limit | 5.64 V, ideal | 5.26 V at 11 Ω |
| Efficiency | | not measured |

Estimated losses at 5 V and 1.11 A, without the inductor:

| R7 shunt | Reverse recovery, Coss | Switching overlap | Gate drive | Dead time diode | MOSFET conduction | Sum |
|---|---|---|---|---|---|---|
| 128 mW | up to 105 mW | 60 to 98 mW | 76 mW | 50 mW | 23 mW | 442 to 479 mW |

These come from datasheet values [[2]](#references)[[3]](#references) and are not a measurement. The reverse recovery figure is for 25 A, so the real one should be lower. They show where to look first: the shunt is the largest single loss, and MOSFET conduction is the smallest.

## Design limits

- **Current:** the INA226 can measure up to 0.84 A with this shunt. The 2 A target needs a smaller one.
- **Current limit at a near short:** the current loop was tested with 7.6 and 11 Ω loads. Its gain rises as the load resistance falls. In [a simulation](analysis/cc_loop.py) it settles down to 0.2 Ω and oscillates at 0.05 Ω. A simpler model puts the limit at about 0.4 Ω. Nothing below 7.6 Ω has been tested in this mode.
- **Gate supply:** the IR2110 may switch its output off anywhere between 7.0 and 9.4 V [[2]](#references). An input below 12 V brings Q1 closer to that.
- **Bypass capacitors:** C5, C6 and C10 return to ground through a 4.6 mm wire link, which adds a few nanohenries. C9 is on the main ground. The next layout should keep all of them on the same copper.

## Next steps

- Measure efficiency, and the temperature of the MOSFETs, inductor and shunt
- Record the load step and soft start on the oscilloscope
- Measure the inductor again at 50 kHz and find its saturation current, then test at 2 A
- Repeat the six voltage readings that are off
- Read the Q1 gate-source voltage again on a finer scale
- Find the source of the bursts on the output
- Find the cause of the INA226 gain errors, and measure the filter again on a finer scale
- Add hardware over-current and over-voltage protection

## In this repository

| Folder | Contents |
|---|---|
| [hardware](hardware) | KiCad schematic and board, parts list, toner print, driver adapter |
| [firmware](firmware) | Open-loop and closed-loop firmware |
| [measurements](measurements) | Oscilloscope captures and measured data |
| [analysis](analysis) | Scripts behind the calculations and charts on this page |

Drawn in KiCad, etched at home by toner transfer. The firmware was written with Claude and tuned on the board.

## References

1. STMicroelectronics, *RM0008: STM32F101xx, STM32F102xx, STM32F103xx, STM32F105xx and STM32F107xx reference manual*. Advanced-control timers, complementary outputs and dead-time insertion.
2. International Rectifier, [*IR2110/IR2113 High and Low Side Driver*](<https://sy-dep-epc-lpc.web.cern.ch/components/datasheets/epc-lpc%20(converters)/IR2110(IR2113)_IC-High-Low-Side-Driver_(IRF).pdf>), datasheet PD60147, rev. T.
3. International Rectifier, [*AUIRFZ44N HEXFET Power MOSFET*](https://www.farnell.com/datasheets/1445136.pdf), datasheet PD-96378. Automotive version of the IRFZ44N, used here for its values.
4. J. Adams, [*Bootstrap Component Selection for Control IC's*](https://www.thierry-lequeu.fr/data/DT98-2.pdf), International Rectifier, Design Tip DT 98-2.
5. Vishay General Semiconductor, [*UF4001 to UF4007 Ultrafast Plastic Rectifier*](https://www.vishay.com/docs/88755/uf4001.pdf), document 88755, 2020.
6. B. Hauke, [*Basic Calculation of a Buck Converter's Power Stage*](https://ti.com/lit/pdf/SLVA477), Texas Instruments, application report SLVA477.
7. Micrometals, [*Power Conversion Iron Powders*](https://www.micrometals.com/products/materials/pc/). Material -26: permeability 75, yellow and white.
8. J. Arrigo, [*Input and Output Capacitor Selection*](https://ti.com/lit/pdf/slta055), Texas Instruments, application report SLTA055, 2006.
9. Texas Instruments, [*INA226 High-Side or Low-Side Measurement, Bi-Directional Current and Power Monitor*](https://www.ti.com/lit/gpn/INA226), datasheet SBOS547. Input filtering in section 6.4.2, layout in section 8.4.1.
10. Particle Community, [*INA226 Current/Power Monitor with Electron: Library and Wiring Help*](https://community.particle.io/t/ina226-current-power-monitor-with-electron-library-and-wiring-help/43436?page=2), forum thread, wiring diagram in post 32, 2020.
11. Strawberry Linux, [*INA226iso-250 isolated I²C current measurement set*](https://strawberry-linux.com/catalog/items?code=14226), product page with wiring diagram, in Japanese.
12. Micrometals, [*Power Conversion & Line Filter Applications*](https://ee6131b.mit.edu/document/micrometals.pdf), issue L, 2007. Permeability of material -26 against AC flux density, curve on page 27 and fit on page 28.
13. onsemi, [*1N5817, 1N5818, 1N5819 Axial Lead Rectifiers*](https://www.onsemi.com/pdf/datasheet/1n5817-d.pdf), datasheet.
