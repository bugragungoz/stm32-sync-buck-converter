# Measurements

Taken on 10-27 October 2026 with a Hantek DSO2D15 oscilloscope and a UNI-T UT89X multimeter. 12 V input, 50 kHz.

`cv-closed-loop.csv` holds every constant-voltage point. Empty cells were not measured. `ina226_*` is the calibrated reading on the OLED, `dmm_*` is the multimeter.

| File in `scope/` | What it shows |
|---|---|
| `01-dead-time-600ns.png` | HIN (CH1) and LIN (CH2) at the driver inputs, 600 ns between the edges |
| `02-pb13-and-q2-gate.png` | PB13 (CH1) and the low-side gate (CH2) |
| `03-q1-vgs-bootstrap.png` | Q1 gate (CH1), Q1 source (CH2) and their difference: Vgs is about 9.6 V |
| `04-q1-gate-and-switch-node.png` | Q1 gate (CH1) and the switch node (CH2) |
| `05-vout-dc-and-ripple.png` | Output, DC coupled (CH1) and AC coupled at 20 mV/div (CH2), 22 Ω load |
| `06-inductor-current-22ohm.png` | Voltage across R7 (math trace), 22 Ω load |
| `07-inductor-current-5r6.png` | Voltage across R7 (math trace), 5.6 Ω load |
| `08-mosfet-delay-low-side-test.png` | Earlier low-side test: the MOSFET takes 640 ns to turn off and 300 ns to turn on |
| `09-inductor-current-200mV-scale.png` | The same signal as 06 with the math trace at 200 mV/div |
| `10-low-side-gate.png` | Low-side test: PWM from the STM32 (CH1) and the MOSFET gate (CH2) |
| `11-low-side-drain.png` | Low-side test: PWM from the STM32 (CH1) and the MOSFET drain (CH2) |
| `12-sense-before-filter-11ohm.png` | Both ends of R7 and their difference, 11 Ω load |
| `13-sense-after-1427nF-11ohm.png` | The same at the INA226 inputs, after 2 × 10 Ω and 1.427 µF |
| `14-sense-before-filter-22ohm.png` | As 12, with 22 Ω |
| `15-sense-after-1427nF-22ohm.png` | As 13, with 22 Ω |
| `16-sense-before-filter-100nF-22ohm.png` | Across R7 while the filter capacitor was 0.1 µF, 22 Ω load |
| `17-sense-after-100nF-22ohm.png` | At the INA226 inputs with 0.1 µF, 22 Ω load |
| `18-encoder-a-b.png` | Encoder outputs A (CH1) and B (CH2) after the RC filter on the module |

`inductor-current-22ohm.csv` is the math trace of 06, read back from the picture at 100 mV/div. The trace swings by about 65 mV in 06 and 61 mV in 09, so the two scales agree. Divided by 0.098 Ω that is about 0.65 A. The scale of the math trace in 07 is not visible, so use that one for its shape only.

`ina226-calibration.csv` holds the readings before calibration, when the firmware still assumed 0.1 Ω and no correction. `ina226-voltage-calibration.csv` compares the output voltage in the same state.

`sense-filter-ripple.csv` is the 50 kHz part of the math trace in 12 to 17, read back from the pictures at 100 mV/div. The difference between CH1 and CH2 at their own 100 mV/div gives the same amplitude, which confirms that scale. 16 and 17 look the same, and the original folder names have them the other way round. The labels here follow the notes written on the pictures. The folders for 12 to 15 say 1 µF, which is rounded: the capacitor was marked 155 and measured 1.427 µF before it was fitted that day.

The 8-bit steps are 4 mV at 100 mV/div and 0.8 V at 20 V/div, so differences of a few mV in 12 to 17, or of a few tenths of a volt in 03, mean little.

In 05, 12, 13 and 14 large bursts repeat every 42 to 46 µs. The converter switches every 20 µs, so they come from somewhere else.

The charts in `docs/img` are drawn from these files by `analysis/figures.py`.
