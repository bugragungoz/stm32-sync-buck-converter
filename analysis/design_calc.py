"""Design numbers for the synchronous buck test board.

The calculated values in the README come from this script.
Inputs are either measured on the board, read from a datasheet, or taken
from firmware/closed-loop/main.c; the comment says which.

    python3 analysis/design_calc.py
"""
from math import log, pi, sqrt

# Operating point
VIN, VOUT, IOUT_MAX = 12.0, 5.0, 2.0      # V, V, A   design target
FSW = 50e3                                 # Hz        firmware
DT = 43 / 72e6                             # s         firmware, 43 ticks at 72 MHz
T = 1 / FSW

# Parts
L = 60e-6                                  # H    LCR-T4 (0.06 mH)
C_OUT, ESR = 1014e-6, 0.05                 # F, ohm    LCR-T4
R_SH = 0.098                               # ohm  calibrated against an ammeter
C_BOOT = 4.7e-6 + 100e-9                   # F
RDS, QG, QRR, COSS = 17.5e-3, 63e-9, 170e-9, 360e-12   # IRFZ44N datasheet
VSD = 0.75                                 # V    typical at 1 A, datasheet figure 7 (1.3 V is the 25 A maximum)
RTH_JA = 62                                # K/W  IRFZ44N, no heatsink
IQBS, VF_BOOT, VBS_MIN = 230e-6, 1.0, 10.0  # IR2110 datasheet; UF4007 drop assumed 1 V
QLS = 5e-9                                 # C    level shift charge, IR DT98-2
T_OFF, T_ON = 640e-9, 300e-9               # s    measured on the low-side test

# Control
TS, FC, CC_FACTOR, ARR = 2e-3, 30.0, 1.52, 1440   # firmware


def line(name, value, unit=""):
    print(f"  {name:<46}{value:>10} {unit}")


def ripple(vin, vout, l=L):
    return (vin - vout) * (vout / vin) / (l * FSW)


print("Duty")
D = VOUT / VIN
line("ideal D = Vout / Vin", f"{D:.3f}")
line("dead time", f"{DT*1e9:.0f}", "ns")
line("commanded D with load (D + DT/T)", f"{D + DT/T:.3f}")

print("Inductor")
dI = ripple(VIN, VOUT)
line("ripple, 60 uH", f"{dI:.2f}", "A pp")
line("ripple / 2 A", f"{dI/IOUT_MAX*100:.0f}", "%")
od, id_, h, n_turns = 17e-3, 8.8e-3, 9.5e-3, 25           # caliper, see docs/img/inductor-sketch.jpg
le, ae = pi*(od-id_)/log(od/id_), h*(od-id_)/2
line("L from geometry, mu_r = 75 assumed", f"{4e-7*pi*75*n_turns**2*ae/le*1e6:.0f}", "uH")
line("L for 40 % of 2 A", f"{(VIN-VOUT)*D/(0.4*IOUT_MAX*FSW)*1e6:.0f}", "uH")
line("peak current at 1.11 A / 2 A", f"{1.11+dI/2:.2f} / {2+dI/2:.2f}", "A")

print("Output capacitor")
line("ESR ripple", f"{dI*ESR*1e3:.0f}", "mV pp")
line("capacitive ripple", f"{dI/(8*FSW*C_OUT)*1e3:.1f}", "mV pp")
line("rejected part, ESR 0.13 ohm", f"{dI*0.13*1e3:.0f}", "mV pp")
line("charging current during the 2 V/s soft start", f"{C_OUT*2*1e3:.0f}", "mA")
line("bleeder time constant, 4.7 k", f"{4700*C_OUT:.1f}", "s")
line("LC corner", f"{1/(2*pi*sqrt(L*C_OUT)):.0f}", "Hz")

print("Input capacitor")
for i in (1.0, 2.0):
    line(f"RMS ripple current at {i:.0f} A", f"{i*sqrt(D*(1-D)):.2f}", "A")

print("Dead time")
line("minimum (turn-off - turn-on)", f"{(T_OFF-T_ON)*1e9:.0f}", "ns")
line("margin", f"{(DT-(T_OFF-T_ON))*1e9:.0f}", "ns")
line("diode conduction loss at 1 A", f"{2*DT*FSW*VSD*1.0*1e3:.0f}", "mW")

print("Bootstrap")
Q = QG + IQBS * T + QLS
dV_ok = VIN - VF_BOOT - VBS_MIN
line("charge per cycle", f"{Q*1e9:.1f}", "nC")
line("minimum C for a 1 V drop, down to the 10 V limit", f"{Q/dV_ok*1e9:.0f}", "nF")
line("the same with a x15 margin", f"{15*Q/dV_ok*1e6:.2f}", "uF")
qir = 2 * QG + IQBS * T + QLS
cir = 2 * qir / (VIN - VF_BOOT - 0.1)      # DT98-2 equation 2, V_LS = 0.1 V; the whole supply counts as drop
line("DT98-2 equation 2", f"{cir*1e9:.0f}", "nF")
line("DT98-2 equation 2 with its x15 factor", f"{15*cir*1e9:.0f}", "nF")
line("droop per cycle with 4.8 uF", f"{Q/C_BOOT*1e3:.0f}", "mV")

print("Gate drive")
line("driver peak current (12 V / 22 ohm)", f"{12/22:.2f}", "A")
line("gate power, both FETs", f"{2*QG*12*FSW*1e3:.0f}", "mW")
line("HIN level at 3.3 V (330 / 10k)", f"{3.3*10/10.33:.2f}", "V")

print("Shunt")
for i in (0.63, 1.11, 2.0):
    line(f"dissipation at {i} A", f"{(i**2 + dI**2/12)*R_SH*1e3:.0f}", "mW")
line("INA226 full scale (81.92 mV)", f"{81.92e-3/R_SH:.2f}", "A")

print("Sense filter, 2 x 10 ohm")
for c in (0.1e-6, 1.427e-6):
    f = 1 / (2*pi*20*c)
    line(f"{c*1e6:.3f} uF: corner", f"{f/1e3:.1f}", "kHz")
    line("   50 kHz attenuated to", f"{100/sqrt(1+(FSW/f)**2):.0f}", "%")

print("Voltage loop")
k = 2*pi*FC*TS
line("KI_V_Q16", f"{int(2*pi*FC*TS*ARR*65536/12000)}")
line("integrator gain per sample", f"{k:.3f}")
line("pole with no delay, z =", f"{1-k:.3f}")
line("pole radius with one sample delay", f"{sqrt(k):.3f}")
line("gain margin with one sample delay", f"{1/k:.2f}", "x")
line("KI_I / KI_V equals Rload x 0.2", f"{7.6*0.2:.2f}")
line("duty step at the output", f"{VIN/ARR*1e3:.1f}", "mV")

print("Estimated losses at 5 V, 1.11 A (not measured)")
i = 1.11
rms2 = i*i + dI*dI/12
cond = rms2 * RDS
sh = rms2 * R_SH
# Overlap time from the gate charge between threshold and the end of the Miller
# plateau, through 22 ohm and about 6 ohm of driver. Low: typical charge at 11 V
# (figure 6). High: maximum Qgd at 44 V.
overlap = [q / ((10.5 - 4) / 28) + q / (4 / 28) for q in (16e-9, 26e-9)]
sw, sw_high = (0.5 * VIN * i * t * FSW for t in overlap)
dt = 2 * DT * FSW * VSD * i
oth = QRR * VIN * FSW + COSS * VIN**2 * FSW
gate = 2 * QG * 12 * FSW
tot = cond + sh + sw + dt + oth + gate
for n, v in (("MOSFET conduction", cond), ("shunt", sh), ("switching overlap, typical charge", sw),
             ("switching overlap, maximum charge", sw_high), ("dead time diode", dt),
             ("reverse recovery and Coss, at most", oth), ("gate", gate)):
    line(n, f"{v*1e3:.0f}", "mW")
line("sum without inductor loss", f"{tot*1e3:.0f} to {(tot-sw+sw_high)*1e3:.0f}", "mW")
q1 = cond * D + sw_high + oth
line("Q1 alone, at most", f"{q1*1e3:.0f}", "mW")
line("Q1 temperature rise without a heatsink", f"{q1*RTH_JA:.0f}", "K")

print("Inductor again, with the AC flux in the core")
b_pk = (VIN - VOUT) * D * T / (n_turns * ae) / 2 * 1e4                       # gauss
def pct(g):                                                                  # Micrometals -26 curve fit
    return sqrt((10600 + 37.8*g - 3.56e-3*g*g) / (1 + 7.21e-5*g - 7.74e-9*g*g))
l_ac = 4e-7*pi*75*n_turns**2*ae/le * pct(b_pk) / pct(10)                     # A_L is given at 10 gauss
line("peak AC flux density", f"{b_pk:.0f}", "G")
line("permeability, compared with 10 G", f"{pct(b_pk)/pct(10):.2f}", "x")
line("inductance in use", f"{l_ac*1e6:.0f}", "uH")
line("ripple with that inductance", f"{ripple(VIN, VOUT, l_ac):.2f}", "A pp")

print("INA226 input range")
fs = 81.92e-3 / R_SH
line("load current whose peak reaches it, no filter", f"{fs - 0.65/2:.2f}", "A")
line("the same behind the filter (11 mV pp)", f"{fs - 0.0055/R_SH:.2f}", "A")
