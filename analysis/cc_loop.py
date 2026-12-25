"""Simulates the current loop of firmware/closed-loop/main.c for low load resistances.

Averaged power stage (no switching ripple), the sense filter, the alternating
332 us shunt and bus conversions of the INA226, the 2 ms loop and the timer
step are modelled. The firmware trips are not. The series resistance is an estimate, so read the result as
"about where", not as an exact limit. Nothing here was measured on the board.

    pip install numpy
    python3 analysis/cc_loop.py
"""
from math import pi

import numpy as np

VIN, C, ESR = 12.0, 1014e-6, 0.05
R_SERIES = 0.15            # ohm: shunt 0.098, MOSFET 0.0175, inductor and copper estimated
STEPS, LOOP, CONV = 1440, 2e-3, 332e-6
KI_V = int(2 * pi * 30 * LOOP * STEPS * 65536 / 12000)
FILTER = 2 * pi * 5.6e3    # rad/s
DT = 4e-6


def swing(load, factor, inductance, limit=0.3, seconds=2.5):
    """Peak-to-peak inductor current (A) once the current limit is active."""
    ki_i = int(KI_V * factor)
    k = load / (load + ESR)
    a = np.array([[-(R_SERIES + k * ESR) / inductance, -k / inductance, 0],
                  [k / C, -1 / ((load + ESR) * C), 0],
                  [FILTER, 0, -FILTER]])
    step = np.linalg.inv(np.eye(3) - a * DT / 2)          # trapezoidal rule
    ad, bd = step @ (np.eye(3) + a * DT / 2), step @ np.array([VIN / inductance, 0, 0]) * DT
    x, duty, q, vref = np.zeros(3), 0.0, 0, 0
    conv, loop = round(CONV / DT), round(LOOP / DT)
    total, shunt, bus, tail = 0.0, 0.0, 0.0, []
    n = int(seconds / DT)
    for i in range(n):
        x = ad @ x + bd * duty
        phase = i % (2 * conv)
        total += x[2] if phase < conv else k * (x[1] + ESR * x[0])
        if phase == conv - 1:
            shunt, total = total / conv, 0.0
        elif phase == 2 * conv - 1:
            bus, total = total / conv, 0.0
        if i % loop == loop - 1:
            vref = min(vref + 4, 6000)
            q += min(KI_V * (vref - int(bus * 1e3)), ki_i * (int(limit * 1e3) - int(shunt * 1e3)))
            q = min(max(q, 0), STEPS // 2 * 65536)
            duty = (q >> 16) / STEPS
        if i > 0.8 * n:
            tail.append(x[0])
    return max(tail) - min(tail)


if __name__ == "__main__":
    print("Swing of the inductor current at a 300 mA limit, in mA")
    print(f"{'load':>8} {'fitted, 60 uH':>15} {'fitted, 93 uH':>15} {'full gain, 93 uH':>18}")
    for load in (7.6, 3, 1, 0.5, 0.3, 0.2, 0.1, 0.05):
        v = [swing(load, f, l) * 1e3 for f, l in ((1.52, 60e-6), (1.52, 93e-6), (7.6, 93e-6))]
        print(f"{load:>6} R {v[0]:>15.0f} {v[1]:>15.0f} {v[2]:>18.0f}")
    print("A few tens of mA is the timer step. Hundreds of mA is oscillation.")
