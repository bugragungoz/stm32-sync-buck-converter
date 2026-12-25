# Measurements

Taken on 14-27 October 2026 with a Hantek DSO2D15 oscilloscope and a UNI-T UT89X multimeter. 12 V input, 50 kHz.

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

`inductor-current-22ohm.csv` is the math trace of 06, read back from the picture at 100 mV/div. The trace swings by about 65 mV in 06 and 61 mV in 09, so the two scales agree. Divided by 0.098 Ω that is about 0.65 A. The scale of the math trace in 07 is not visible, so use that one for its shape only.

The charts in `docs/img` are drawn from these files by `analysis/figures.py`.
