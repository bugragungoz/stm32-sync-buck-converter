<h1 align="center">stm32-sync-buck-converter</h1>
<p align="center"><b>Synchronous buck converter with constant-voltage and constant-current control on an STM32F103.</b></p>
<p align="center">
  <b>English</b> |
  <a href="README.tr.md">Türkçe</a>
</p>

> [!IMPORTANT]
> **In development.** Testing and tuning are not finished. Efficiency, temperature and load-step response have not been measured yet, and values in this repository may change.

![The assembled board](docs/img/board-top.jpg)

A 12 V input test board with two IRFZ44N MOSFETs and an IR2110S driver. An STM32F103 reads the output voltage and current from an INA226 every 2 ms and adjusts the duty cycle. It is the first stage of a four-switch buck-boost supply. The schematic, single-sided board and measurements are all here, and the [design notes](docs/design.md) explain how each part was chosen.

> [!WARNING]
> There is no hardware over-current or over-voltage protection. The firmware limits react in milliseconds, so a hard short can destroy the MOSFETs.

## From layout to board

![The same board as a KiCad layout, toner, etched copper, solder side and finished assembly](docs/img/design-to-board.gif)

## Specifications

| | |
|---|---|
| Input | 12 V |
| Output | Set from 0 to 6 V. Reaches 5.26 V with an 11 Ω load, because duty is capped at 50 % |
| Tested current | 0.63 A closed loop, about 1.1 A open loop |
| Current limit | 0 to 600 mA, 300 mA at power-up |
| Switching | 50 kHz, 597 ns dead time |
| Control | Voltage and current errors share one integrator, about 30 Hz crossover |
| Firmware trips | 700 mA, 7 V, or loss of the INA226. Reset to restart |
| Board | 100 × 50 mm, single-sided, etched at home |

## How it works

![One switching cycle: current path, gate signals, switch node and inductor current](docs/img/switching-cycle.gif)

Q1 connects the inductor to the input and Q2 gives its current a path when Q1 is off. Neither may conduct while the other does, so both stay off for 597 ns at every transition. The waveforms in the animation are calculated.

## Schematic

![Schematic of the power stage](docs/img/schematic.svg)

R7 sits between the inductor and the output capacitor, where it shows the inductor current. The driver supply comes straight from the 12 V input.

## Circuit board

![Board layout, top view](docs/img/pcb-layout.svg)

All tracks are on the bottom layer. The short red line is a wire link that joins the ground of C5, C6 and C10 to the rest.

| Solder side | Lit from behind |
|---|---|
| ![Tinned solder side](docs/img/solder-side.jpg) | ![Solder side with light behind the board](docs/img/solder-side-backlit.jpg) |

## Design choices

| Part | Main reason | Number behind it |
|---|---|---|
| IRFZ44N | In stock, 55 V, low on-resistance | 23 mW conduction loss at 1.11 A |
| IR2110S | Separate high and low inputs, so firmware sets the dead time | 10 ns channel mismatch |
| 60 µH toroid | Salvaged, estimated from the core and then measured | 0.97 A calculated ripple |
| 1000 µF low-ESR | Lowest ESR of the two parts measured | 49 mV of ripple instead of 126 mV |
| 4.7 µF + 100 nF bootstrap | In stock, far above the minimum | 73 nF needed |
| 0.1 Ω shunt | Makes the inductor current visible on a scope | 128 mW at 1.11 A |
| INA226 | High-side sensing with the ADC built in | 36 V common mode |
| 597 ns dead time | Based on measured MOSFET delays | 340 ns minimum |

[Design notes](docs/design.md) has the calculations, the reasons recorded at the time and the points where the board differs from the numbers.

![Inductor, output capacitor and shunt](docs/img/power-stage.jpg)

## Results

### Constant voltage

![Output voltage error against the set point](docs/img/chart-cv-error.png)

| Load | Set | Measured | Current |
|---|---|---|---|
| none | 5.000 V | 5.001 V | |
| 11 Ω | 5.000 V | 4.994 V | 448 mA |
| 11 Ω | 1.000 V | 0.999 V | 90 mA |
| 7.6 Ω | 5.000 V | 4.992 V | 631 mA |

Of 23 loaded points up to 5 V, 17 are within 8 mV. The other six are off by 14 to 96 mV and have not been repeated. All of them are in [the CSV](measurements/cv-closed-loop.csv).

### Constant current

| Load | Limit | R7 voltage | Current from R7 | Output |
|---|---|---|---|---|
| 11 Ω | 300 mA | 29.5 mV | 301 mA | 3.36 V |
| 11 Ω | 390 mA | 38.3 mV | 391 mA | 4.36 V |
| 7.6 Ω | 500 mA | 49.1 mV | 501 mA | 3.96 V |

### Inductor current

![Measured and calculated inductor ripple](docs/img/chart-inductor-ripple.png)

The measured ripple is about 0.65 A and the calculation gives 0.97 A. The [design notes](docs/design.md#3-inductor) discuss the gap.

### Gate signals

| Dead time, 600 ns | High-side gate drive, 9.6 V |
|---|---|
| ![Dead time between the two driver inputs](measurements/scope/01-dead-time-600ns.png) | ![Gate-source voltage of the high-side MOSFET](measurements/scope/03-q1-vgs-bootstrap.png) |

More captures are in [measurements](measurements/README.md).

## On the bench

| Closed loop | Open loop, 5.000 V |
|---|---|
| ![Closed-loop setup with the STM32, INA226, OLED and encoder](docs/img/closed-loop-bench.jpg) | ![Open-loop test with the multimeter and oscilloscope](docs/img/open-loop-bench.jpg) |

The microcontroller, INA226, OLED and encoder are on a breadboard and are not in the KiCad schematic.

| STM32 pin | Goes to |
|---|---|
| PA8 | J3, high-side input |
| PB13 | J2, low-side input |
| 3.3 V, GND | J1, J8 |
| PA0, PA1 | Encoder A, B |
| PB0 | Encoder button, to GND |
| PB6, PB7 | SCL, SDA of the INA226 (address 0x44) and the SSD1306 128×32 OLED |

The INA226 inputs connect across R7 through two 10 Ω resistors, with a 1.4 µF film capacitor between them ([photo](docs/img/ina226-filter.jpg)). IN+ is on the inductor side and VBUS goes to VOUT.

## Next steps

- Measure efficiency and temperature
- Record the load step and soft start on the oscilloscope
- Repeat the six voltage readings that are off
- Add hardware over-current and over-voltage protection
- Find the saturation current of the inductor, then test at 2 A

## How it was made

Drawn in KiCad, etched at home by toner transfer. The firmware was written with Claude and tuned on the board. Notes on the [hardware files](hardware/README.md) and the [firmware](firmware/README.md) are in their own folders.
