# Design notes

[Türkçe](design.tr.md)

How the parts were chosen and what the numbers say about them. Two kinds of statement are kept apart:

- **Chosen because** is the reason recorded while the board was being designed, in October 2026.
- **Check** is a calculation redone for this document. All of these are printed by [`analysis/design_calc.py`](../analysis/design_calc.py), which lists the source of every input.

## 1. Starting point

| | |
|---|---|
| Input | 12 V LED power supply |
| Output | 5 V, fixed duty at first, closed loop later |
| Current | 2 A target, first tests at 1 A and below |
| Switching frequency | 50 kHz |
| Purpose | Try the half bridge, driver and control before a four-switch buck-boost supply |

The target was kept modest on purpose: several parts are salvaged and their limits are unknown.

## 2. Part choices

| Part | Chosen because | Check |
|---|---|---|
| **Q1, Q2: IRFZ44N** | In stock, 55 V rating against a 12 V rail, low on-resistance. The parts are of uncertain origin, so timing was measured instead of taken from the datasheet | 17.5 mΩ gives 23 mW of conduction loss at 1.11 A, so no heatsink |
| **U2: IR2110S** | In stock. Drives both sides, and has separate HIN and LIN inputs, so the dead time stays under firmware control | 10 ns channel mismatch against 597 ns of dead time |
| **D1: UF4007** | Fast enough for a bootstrap diode (75 ns; the IR note asks for 100 ns or less). FR107 was too slow, and a hot Schottky would leak charge back out of the capacitor | Blocks 12 V, rated 1000 V |
| **C3 + C4: 4.7 µF + 100 nF** | Both in stock and through-hole. The ceramic supplies the fast edge and the electrolytic holds the charge | 73 nF is enough, see [section 5](#5-bootstrap-supply) |
| **L1: 60 µH toroid** | Salvaged, with a core that looked suitable and thick wire. Its inductance was estimated from the core first and then measured | 0.97 A of ripple, see [section 3](#3-inductor) |
| **C7: 1000 µF low-ESR** | ESR sets the output ripple. Two 1000 µF parts were measured and the one with the lower ESR was fitted | 49 mV instead of 126 mV, see [section 4](#4-output-capacitor) |
| **C9 + C10: 100 µF + 100 nF** | Enough for a 1 A start. The ripple rating of the salvaged part is unknown, so 2 A was left for later | 0.49 A RMS at 1 A, 0.99 A at 2 A |
| **R3, R4: 22 Ω** | The 220 Ω and 330 Ω resistors in stock would switch too slowly. The anti-parallel turn-off diode was left out so the timing would not have to be measured again | 0.55 A peak gate current |
| **R5, R6: 10 kΩ** | Hold the gates low while the driver has no supply | |
| **R1, R2: 10 kΩ** | Hold the driver inputs low while the STM32 pins float during reset and programming | |
| **R9, R10: 330 Ω** | Damp the ringing seen on the PWM pins and protect the driver inputs | HIN still sees 3.19 V |
| **R7: 0.1 Ω** | Large enough to show the inductor current on an oscilloscope. The 5 and 10 mΩ shunts in stock would give only 10 mV at 1 A | 128 mW at 1.11 A |
| **R8: 4.7 kΩ** | Discharges C7 when the input is removed | Time constant 4.8 s |
| **INA226** | High-side sensing keeps the ground intact. A discrete op-amp would need a supply above the measured rail. The INA226 accepts up to 36 V, and its ADC also reads the output voltage | Full scale is 0.84 A with this shunt |
| **STM32F103C6T6** | TIM1 produces complementary outputs with hardware dead time | |

No reason was recorded for the exact values of C1, C5 and R8, or for choosing 50 kHz.

<img src="img/power-stage.jpg" width="560" alt="Inductor, output capacitor and shunt on the board">

## 3. Inductor

<img src="img/inductor-sketch.jpg" width="560" alt="The salvaged inductor beside a sketch of its dimensions: 17 mm outside, 8.8 mm inside, 9.5 mm high, 25 turns of 1.5 mm wire">

**Then.** The core measures 17 × 8.8 × 9.5 mm and carries 25 turns. The estimate from geometry was 56.6 µH and an LCR-T4 tester read 0.06 mH. A ripple of up to 40 % of the maximum current was considered acceptable.

**Check.** With the permeability of yellow-white iron powder (µr = 75, assumed from the colour) the geometry gives 59 µH. The ripple at 12 V in and 5 V out is

```math
\Delta I_L=\frac{(V_{in}-V_{out})\,D}{L\,f_{sw}}=\frac{(12-5)\cdot 0.417}{60\,\mu\text{H}\cdot 50\,\text{kHz}}=0.97\ \text{A}
```

That is 49 % of 2 A, above the 40 % criterion, which would need 73 µH. The peak current at 2 A would be 2.49 A.

**Measured.** The voltage across R7 swings by 61 to 65 mV in two captures taken at different scales, which is about 0.65 A. Cursors placed on the outer peaks read 80 mV, or 0.8 A. Both are below the calculated value. The difference has not been explained; the inductance under load and the exact input voltage were not measured.

![Measured and calculated inductor ripple](img/chart-inductor-ripple.png)

The saturation current is not known. 1.11 A is the highest load tested.

## 4. Output capacitor

| Fitted: 1014 µF, 0.05 Ω | Not used: 880 µF, 0.13 Ω |
|---|---|
| ![Component tester reading of the fitted capacitor](img/capacitor-fitted.jpg) | ![Component tester reading of the capacitor that was not used](img/capacitor-rejected.jpg) |

**Check.** ESR dominates at 50 kHz:

```math
\Delta V_{ESR}=\Delta I_L\cdot ESR=0.97\cdot 0.05=49\ \text{mV}\qquad
\Delta V_C=\frac{\Delta I_L}{8\,f_{sw}\,C}=2.4\ \text{mV}
```

**Measured.** About 40 mV, which is under 1 % of the output. The other capacitor would have given about 126 mV.

L1 and C7 resonate at 645 Hz.

## 5. Bootstrap supply

The source of Q1 follows the switch node, so its gate has to be driven about 10 V above 12 V. C3 and C4 store that supply. They recharge through D1 whenever Q2 pulls the switch node to ground.

**Check.** Charge taken per cycle:

```math
Q=Q_g+\frac{I_{QBS}}{f_{sw}}+Q_{ls}=63+4.6+5=72.6\ \text{nC}
```

About 11 V reaches the capacitor and the IR2110 needs at least 10 V, so 1 V may be lost. That sets a minimum of 73 nF. The method in IR's DT98-2 note, with its ×15 margin, gives 373 nF. The fitted 4.8 µF droops by 15 mV per cycle.

**Measured.** Q1 sees 9.6 V between gate and source. That is enough to turn the MOSFET on, but it is just under the 10 V the datasheet recommends for the driver, so there is no room for a lower input voltage. The driver supply comes straight from the 12 V input.

![Gate-source voltage of Q1, 9.6 V](../measurements/scope/03-q1-vgs-bootstrap.png)

## 6. Dead time

The first firmware used 400 ns. A low-side test on the same MOSFET type then showed that the drain finishes rising 640 ns after the PWM edge at turn-off, and starts to fall 300 ns after it at turn-on.

![Low-side switching test](../measurements/scope/08-mosfet-delay-low-side-test.png)

```math
t_{dead}>t_{off}-t_{on}=640-300=340\ \text{ns}
```

600 ns was chosen, close to twice the minimum. The timer gives 43 steps of 13.9 ns, or 597 ns, which leaves a margin of 257 ns. The cost is duty: two gaps take 6 % of the 20 µs period, and at 1 A the body diode adds about 78 mW.

![Dead time at the driver inputs, 600 ns](../measurements/scope/01-dead-time-600ns.png)

One consequence shows up in the output. With load, the gap subtracts from the high-side pulse, so 5 V needs a commanded duty of about 0.447 instead of 0.417. With the 50 % duty limit in firmware, the output cannot go above 5.64 V from a 12 V input. With 11 Ω connected it stopped at 5.26 V.

## 7. Circuit board

<img src="img/pcb-copper.svg" alt="Copper layer seen from below">

- Single-sided, so it can be etched at home. A printed board was chosen over perfboard because parts are easier to replace on it.
- The path carrying the inductor current is 2 mm wide. The 12 V feed is 1 mm at its widest, and signals are 0.8 mm.
- The rest of the copper is ground.
- The ground of C5, C6 and C10 sits on a separate island. One wire link joins it to the main ground, shown in red in the [layout](img/pcb-layout.svg) and visible beside D1 on the board.
- The IR2110S is a 16-pin SOIC and sits on a [home-made adapter](../hardware/ir2110s-adapter).

## 8. Current and voltage sensing

R7 sits between the inductor and the output capacitor. It was placed there to see the inductor current on the oscilloscope and was later reused for the INA226. In steady state the average inductor current equals the load current, so the averaged reading is the load current.

<img src="img/ina226-filter.jpg" width="420" alt="INA226 module with the film capacitor and the two 10 Ω resistors">

**Filter.** The first version used two 10 Ω resistors and 0.1 µF. Its corner is at 80 kHz, above the switching frequency, so 85 % of the 50 kHz ripple passed. A 1.427 µF film capacitor moved the corner to 5.6 kHz and leaves 11 %. The capacitor is soldered to the module pads and the sense wires are twisted.

![Sense filter response](img/chart-sense-filter.png)

**Calibration.** The larger capacitor did not remove the offset in the readings, so ripple was not its cause. The voltage reading was 5.14 % high and the current reading 13.3 % low, for reasons not yet known. The firmware corrects them with factors of 0.951 and 1.153. An ammeter in series gave 0.098 Ω for R7; the component tester had shown 0.11 Ω.

![INA226 current against the multimeter](img/chart-current-calibration.png)

The multimeter current here is calculated from the voltage across R7, so this chart does not check the 0.098 Ω value itself.

## 9. Control

```mermaid
flowchart LR
    VS["Voltage set point<br>2 V/s ramp"] --> EV(("−")) --> KV["× Kv"] --> MIN{"smaller"}
    CS["Current limit"] --> EI(("−")) --> KI["× Ki"] --> MIN
    MIN --> INT["Integrator<br>0 to 50 % duty"] --> PWM["TIM1<br>50 kHz"] --> STAGE["Power stage"]
    STAGE --> INA["INA226<br>every 2 ms"]
    INA -- Vout --> EV
    INA -- Iout --> EI
```

Every 2 ms the firmware reads the INA226, turns the voltage and current errors into duty steps, and adds the smaller one to a single integrator. When the load draws less than the limit the voltage error wins; otherwise the current error does. One integrator means there is no jump when the two change over.

**Voltage loop.** The gain is set for a 30 Hz crossover, more than a decade below the 645 Hz resonance:

```math
k=2\pi f_c T_s=2\pi\cdot 30\cdot 0.002=0.377
```

**Check.** The loop is sampled at 500 Hz and the filter rings out within a few milliseconds, so the power stage is treated as a plain gain. With one sample of delay the poles sit at a radius of 0.61, and the gain could rise 2.65 times before the loop oscillates. The gain follows the input voltage, so the crossover drops at a lower input. This is a simplified model; the response to a load step has not been measured.

**Current loop.** The shunt also carries the capacitor current, which made this loop oscillate in simulation at full gain. The gain was cut to 0.2, which with the 7.6 Ω design load gives the factor of 1.52 in the firmware.

**Resolution.** One timer step is 8.3 mV at the output.

**Soft start.** The set point rises at 2 V/s, so charging C7 takes only about 2 mA.

## 10. Calculated and measured

| Quantity | Calculated | Measured |
|---|---|---|
| Inductance | 56.6 µH, from the core | 0.06 mH |
| Inductor ripple | 0.97 A | 0.65 to 0.8 A |
| Output ripple | 49 mV | about 40 mV |
| Dead time | 597 ns | 600 ns |
| Q1 gate-source voltage | about 11 V | 9.6 V |
| Shunt | 0.1 Ω, marked | 0.098 Ω |
| Output at the 50 % limit | 5.64 V, ideal | 5.26 V at 11 Ω |
| Efficiency | not claimed | not measured |

Loss estimate at 5 V and 1.11 A, without the inductor:

| Source | mW |
|---|---|
| R7 shunt | 128 |
| Reverse recovery and output capacitance | 105 |
| Body diode during dead time | 86 |
| Gate drive | 76 |
| Switching overlap | 35 to 82 |
| MOSFET conduction | 23 |
| **Sum** | **453 to 499** |

These use datasheet values and are not a measurement. They show where to look first: the shunt loses more than both MOSFET channels together.

## 11. Still open

- Efficiency, and the temperature of the MOSFETs, inductor and shunt
- Load step and soft-start waveforms
- Hardware over-current and over-voltage protection. The firmware limits react in milliseconds
- Inductor saturation, and operation at 2 A
- Input voltage under load
- The six voltage readings that are off by 14 to 96 mV
- The cause of the INA226 gain errors

## Sources

- International Rectifier, *IR2110/IR2113 High and Low Side Driver*, PD60147
- International Rectifier, *IRFZ44N HEXFET Power MOSFET*. Values here are from the AUIRFZ44N sheet, PD-96378
- International Rectifier, *DT98-2: Bootstrap Component Selection for Control ICs*
- Texas Instruments, *INA226 High-Side or Low-Side Measurement, Bi-Directional Current and Power Monitor*
- STMicroelectronics, *RM0008*, TIM1 dead-time generator
