<h1 align="center">stm32-sync-buck-converter</h1>
<p align="center"><b>Synchronous buck converter with constant-voltage and constant-current control on an STM32F103.</b></p>
<p align="center">
  <b>English</b> |
  <a href="README.tr.md">Türkçe</a>
</p>

![The assembled board](docs/photo-board.jpg)

> [!WARNING]
> The board has no hardware over-current or over-voltage protection. The limits are in firmware and react in milliseconds, so a hard short can destroy the MOSFETs. Efficiency and temperature have not been measured.

A 12 V input test board built around two IRFZ44N MOSFETs and an IR2110S driver. The STM32 reads output voltage and current from an INA226 and adjusts the duty cycle every 2 ms. A rotary encoder sets the voltage and the current limit, and a small OLED shows the readings.

## Specifications

| | |
|---|---|
| Input | 12 V |
| Output | Set from 0 to 6 V. Reaches about 5.3 V with an 11 Ω load, because duty is capped at 50 % |
| Tested current | 0.63 A closed loop, about 1.1 A open loop |
| Current limit | 0 to 600 mA, 300 mA at power-up |
| Switching | 50 kHz, 597 ns dead time |
| Control | One integrator; the smaller of the voltage and current errors drives it. About 30 Hz crossover |
| Soft start | 2 V/s |
| Firmware trips | 700 mA, 7 V, or loss of the INA226; reset to restart |
| Board | 100 × 50 mm, single sided, home etched |

## Schematic

![Schematic of the power stage](docs/schematic.png)

The driver supply comes straight from the 12 V input. R7 sits between the inductor and the output capacitor.

## Wiring

The microcontroller, INA226, OLED and encoder are on a breadboard and are not in the KiCad schematic.

| STM32 pin | Goes to |
|---|---|
| PA8 | J3, high-side input |
| PB13 | J2, low-side input |
| 3.3 V, GND | J1, J8 |
| PA0, PA1 | Encoder A, B |
| PB0 | Encoder button, to GND |
| PB6, PB7 | SCL, SDA of the INA226 (address 0x44) and the SSD1306 128×32 OLED |

INA226 inputs connect across R7 through two 10 Ω resistors, with a 1.4 µF film capacitor between IN+ and IN− ([photo](docs/photo-ina226-filter.jpg)). VBUS goes to VOUT. IN+ is on the inductor side.

![Closed-loop setup on the bench](docs/photo-closed-loop-setup.jpg)

## Results

Constant voltage, multimeter reading at the output:

| Load | Set | Measured | Current |
|---|---|---|---|
| none | 5.000 V | 5.001 V | |
| 11 Ω | 5.000 V | 4.994 V | 448 mA |
| 11 Ω | 3.200 V | 3.196 V | 287 mA |
| 11 Ω | 1.000 V | 0.999 V | 90 mA |
| 7.6 Ω | 5.000 V | 4.992 V | 631 mA |
| 7.6 Ω | 2.100 V | 2.096 V | 257 mA |

Of 23 loaded points up to 5 V, 17 are within 8 mV. The other six are off by 14 to 96 mV and have not been repeated. All of them are in [the CSV](measurements/cv-closed-loop.csv).

Constant current with an 11 Ω load: set to 300 mA the output settled at 3.36 V, set to 390 mA at 4.36 V. These were read on the INA226.

Open loop, the output fell from 5.149 V with no load to 4.988 V at 22 Ω.

| Dead time, 600 ns | High-side gate drive, 9.6 V |
|---|---|
| ![Dead time between the two driver inputs](measurements/scope/01-dead-time-600ns.png) | ![Gate-source voltage of the high-side MOSFET](measurements/scope/03-q1-vgs-bootstrap.png) |

More captures are in [measurements](measurements/README.md).

## Building it

1. Open `hardware/buck-test.kicad_pro` in KiCad 10. Parts are in [bom.csv](hardware/bom.csv).
2. Print `hardware/print/toner-transfer-4up-a4.pdf` at 100 %. It is already mirrored and holds four copies. Add one wire jumper: the ground side of C5, C6 and C10 sits on a separate copper island and has to be joined to the main ground.
3. Etch the driver adapter from `hardware/ir2110s-adapter` too. The IR2110S is a 16-pin SOIC and does not match the pinout of the 14-pin DIP version.
4. Build the firmware with `arm-none-eabi-gcc` and ST's [cmsis-device-f1](https://github.com/STMicroelectronics/cmsis-device-f1) and [cmsis-core](https://github.com/STMicroelectronics/cmsis-core):

   ```
   cd firmware
   make FW=closed-loop CMSIS_DEVICE=path/to/cmsis-device-f1 CMSIS_CORE=path/to/cmsis-core
   ```

   The Makefile has been checked for compiling only; the firmware on the board was built in STM32CubeIDE.
5. Start with `FW=open-loop`, no load and a current-limited supply. Check the dead time at J2 and J3 before going further.
6. For closed loop, set `SHUNT_MOHM`, `V_GAIN_PERMILLE` and `I_GAIN_PERMILLE` at the top of `main.c` for your own parts.

| Etched copper | Solder side |
|---|---|
| ![Copper side after etching](docs/photo-etched-copper.jpg) | ![Solder side of the finished board](docs/photo-solder-side.jpg) |

## How it was made

Drawn in KiCad, etched at home by toner transfer. The inductor is a salvaged toroid measured at 60 µH. The firmware was written with Claude and tuned on the board. This is the first stage of a four-switch buck-boost supply.
