"""Redraws the charts in docs/img from the measurement files.

    pip install matplotlib numpy
    python3 analysis/figures.py
"""
import csv
from math import pi
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "img"
BG, INK, MUTED, GRID = "#202020", "#dcdcdc", "#a3a3a3", "#3a3a3a"
ORANGE, BLUE = "#dc6e00", "#4d7fc4"
R_SHUNT, L, VIN, FSW, DT = 0.098, 60e-6, 12.0, 50e3, 597e-9

plt.rcParams.update({
    "font.family": ["Inter", "DejaVu Sans"], "font.size": 12,
    "figure.facecolor": BG, "axes.facecolor": BG, "savefig.facecolor": BG,
    "text.color": INK, "axes.labelcolor": MUTED, "axes.edgecolor": GRID,
    "xtick.color": MUTED, "ytick.color": MUTED, "axes.grid": True,
    "grid.color": GRID, "grid.linewidth": 0.8, "axes.axisbelow": True,
    "axes.spines.top": False, "axes.spines.right": False,
    "legend.frameon": False, "axes.unicode_minus": True,
})

TEXT = {
    "cv_title": "Output voltage error against the set point",
    "cv_y": "Multimeter minus set point (mV)", "cv_x": "Set voltage (V)",
    "band": "±8 mV", "load": "{} Ω load",
    "cal_title": "INA226 shunt voltage against the multimeter",
    "cal_x": "Voltage across R7, multimeter (mV)", "cal_y": "INA226 reading (mV)",
    "equal": "equal readings", "before": "before calibration", "after": "after calibration",
    "il_title": "Inductor current ripple, 22 Ω load, open loop",
    "il_x": "Time (µs)", "il_y": "Ripple current (A)",
    "il_m": "measured, from the scope capture", "il_c": "calculated, 60 µH and 12 V",
    "f_title": "Sense filter, 2 × 10 Ω", "f_x": "Frequency (kHz)", "f_y": "Gain (%)",
    "f_sw": "50 kHz switching", "f_m": "measured at 50 kHz", "f_n": "above 100 %: reading error", "f_a": "0.1 µF, first try", "f_b": "1.427 µF, fitted",
}


def rows(name):
    with open(ROOT / "measurements" / name, newline="") as f:
        return list(csv.DictReader(f))


def new(title, size=(8.6, 4.2)):
    fig, ax = plt.subplots(figsize=size)
    ax.set_title(title, loc="left", fontsize=13, fontweight="semibold", color=INK, pad=14)
    ax.tick_params(length=0)
    return fig, ax


def save(fig, name):
    fig.tight_layout()
    fig.savefig(OUT / f"{name}.png", dpi=150)
    plt.close(fig)


def dots(ax, x, y, color, label):
    ax.plot(x, y, "o", ms=8, color=color, mec=BG, mew=1.5, label=label, zorder=3)


def cv(t):
    fig, ax = new(t["cv_title"])
    ax.axhspan(-8, 8, color=INK, alpha=0.09, lw=0)
    ax.text(5.35, 11, t["band"], va="bottom", color=MUTED, fontsize=11)
    ax.axhline(0, color=MUTED, lw=1)
    for load, color in (("11", ORANGE), ("7.6", BLUE)):
        p = [(float(r["set_V"]), 1000 * (float(r["dmm_vout_V"]) - float(r["set_V"])))
             for r in rows("cv-closed-loop.csv")
             if r["load_ohm"] == load and r["dmm_vout_V"] and float(r["set_V"]) <= 5]
        dots(ax, *zip(*p), color, t["load"].format(load))
    ax.set(xlabel=t["cv_x"], ylabel=t["cv_y"], xlim=(0.8, 5.8), ylim=(-70, 110))
    ax.legend(loc="upper right", ncols=2, handletextpad=0.2)
    save(fig, "chart-cv-error")


def calibration(t):
    fig, ax = new(t["cal_title"])
    before = [(float(r["dmm_r7_mV"]), float(r["ina226_mA_assuming_0R1"]) * 0.1)
              for r in rows("ina226-calibration.csv") if r["ina226_mA_assuming_0R1"]]
    after = [(float(r["dmm_r7_mV"]), float(r["ina226_mA"]) * R_SHUNT)
             for r in rows("cv-closed-loop.csv") if r["load_ohm"] == "7.6"]
    ax.plot([0, 65], [0, 65], color=MUTED, lw=1.5, ls=(0, (4, 3)), zorder=1)
    ax.text(65.8, 65, t["equal"], color=MUTED, fontsize=11, va="center")
    dots(ax, *zip(*before), ORANGE, t["before"])
    dots(ax, *zip(*after), BLUE, t["after"])
    ax.set(xlabel=t["cal_x"], ylabel=t["cal_y"], xlim=(0, 76), ylim=(0, 70))
    ax.legend(loc="upper left", handletextpad=0.2)
    save(fig, "chart-current-calibration")


def inductor(t):
    d = rows("inductor-current-22ohm.csv")
    x = np.array([float(r["t_us"]) for r in d])
    y = np.array([float(r["r7_mV"]) for r in d]) / 1000 / R_SHUNT
    y -= y.mean()
    period = 1e6 / FSW
    duty = 5 / VIN
    amp = (VIN - 5) * duty / (L * FSW)

    def tri(phase):
        p = np.mod((x - phase) / period, 1)
        return np.where(p < duty, p / duty - 0.5, 0.5 - (p - duty) / (1 - duty)) * amp

    phase = min(np.arange(0, period, 0.1), key=lambda s: np.sum((tri(s) - y) ** 2))

    # Inductance that each slope implies on its own: V = L di/dt.
    # Only the middle of each slope is used, away from the switching edges.
    p = np.mod((x - phase) / period, 1)
    for name, volts, a, b in (("rising", VIN - 5, 0, duty), ("falling", 5, duty, 1)):
        m = (p > a + 0.15 * (b - a)) & (p < b - 0.15 * (b - a))
        slope = abs(np.polyfit(p[m] * period, y[m], 1)[0])
        print(f"{name} slope {slope * 1000:.0f} mA/us, implies {volts / slope:.0f} uH")
    fig, ax = new(t["il_title"])
    ax.plot(x, y, color=ORANGE, lw=1.6, label=t["il_m"])
    ax.plot(x, tri(phase), color=BLUE, lw=2, label=t["il_c"])
    ax.set(xlabel=t["il_x"], ylabel=t["il_y"], xlim=(-50, 50), ylim=(-0.75, 1.0))
    ax.legend(loc="upper left", ncols=2)
    save(fig, "chart-inductor-ripple")


def sense_filter(t):
    f = np.logspace(2, 6, 400)
    fig, ax = new(t["f_title"])
    ax.axvline(50, color=MUTED, lw=1, ls=(0, (4, 3)))
    ax.text(56, 113, t["f_sw"], color=MUTED, fontsize=11)
    for c, color, name in ((0.1e-6, BLUE, t["f_a"]), (1.427e-6, ORANGE, t["f_b"])):
        gain = 100 / np.sqrt(1 + (2 * pi * f * 20 * c) ** 2)
        at50 = 100 / np.sqrt(1 + (2 * pi * 50e3 * 20 * c) ** 2)
        ax.semilogx(f / 1e3, gain, color=color, lw=2, label=name)
        ax.plot(50, at50, "o", ms=9, color=color, mec=BG, mew=1.5)
        ax.text(60, at50 + 1, f"{at50:.0f} %", color=INK, va="bottom")
    m = [(100 * float(r["after_mVpp"]) / float(r["before_mVpp"]), BLUE if r["cap_uF"] == "0.1" else ORANGE)
         for r in rows("sense-filter-ripple.csv")]
    for value, color in m:
        ax.plot(50, value, "D", ms=8, mfc=BG, mec=color, mew=2, zorder=3)
    ax.text(41, 108, t["f_n"], color=MUTED, fontsize=11, ha="right", va="center")
    ax.plot([], [], "D", ms=8, mfc=BG, mec=MUTED, mew=2, ls="none", label=t["f_m"])
    ax.set(xlabel=t["f_x"], ylabel=t["f_y"], xlim=(0.1, 1000), ylim=(0, 121))
    ax.set_yticks(range(0, 101, 20))
    ax.set_xticks([0.1, 1, 10, 100, 1000], ["0.1", "1", "10", "100", "1000"])
    ax.grid(False, which="minor")
    ax.legend(loc="lower left")
    save(fig, "chart-sense-filter")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for chart in (cv, calibration, inductor, sense_filter):
        chart(TEXT)
