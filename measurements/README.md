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

Use 06 and 07 for the shape only. The scale of the math trace has not been confirmed, so no ripple current is given.
