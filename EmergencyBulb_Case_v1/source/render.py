#!/usr/bin/env python3
"""Preview renders of the case: assembled, exploded and half-section."""
import numpy as np, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import cadquery as cq
import bulb_case as bc

COL = {"1_base": "#e9e7e1", "2_middle_ring": "#d9dde0", "3_led_carrier": "#e9e7e1", "4_diffuser_dome": "#f4f6fb",
       "aluminium_disc": "#a9b0b8", "driver_board": "#2f7a43", "driver_tall_parts": "#3a3d44",
       "battery_holder_18650": "#2a2a2a", "battery_cell": "#3b6fd1", "led_board": "#f2f2f2", "e27_cap": "#c6c3b5"}
LIGHT = np.array([-0.4, -0.7, 0.6]); LIGHT /= np.linalg.norm(LIGHT)


def tris(shape, tol=0.35):
    vs, fs = shape.val().tessellate(tol, 0.3)
    v = np.array([(p.x, p.y, p.z) for p in vs]); return v[np.array(fs)]


def draw(ax, items, alpha=None):
    for name, shape, dz in items:
        t = tris(shape); t[:, :, 2] += dz
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
        shade = 0.45 + 0.55 * np.clip(np.abs(n @ LIGHT), 0, 1)
        base = np.array(matplotlib.colors.to_rgb(COL[name]))
        cols = np.clip(base[None, :] * shade[:, None], 0, 1)
        a = (alpha or {}).get(name, 1.0)
        pc = Poly3DCollection(t, facecolors=np.c_[cols, np.full(len(cols), a)], edgecolors="none", linewidths=0)
        ax.add_collection3d(pc)


def setup(ax, zmin, zmax, elev=18, azim=-60, title=""):
    ax.set_xlim(-60, 60); ax.set_ylim(-60, 60); ax.set_zlim(zmin, zmax)
    ax.set_box_aspect((120, 120, zmax - zmin)); ax.view_init(elev, azim); ax.set_axis_off()
    ax.set_title(title, fontsize=12, fontweight="bold", y=0.98)


half = cq.Workplane("XY").box(200, 100, 400, centered=(True, False, True))  # keeps y >= 0 -> cut removes front
P, O = bc.printed, bc.others

fig = plt.figure(figsize=(16, 9), dpi=110)
# 1 assembled
ax = fig.add_subplot(1, 3, 1, projection="3d")
draw(ax, [("e27_cap", O["e27_cap"], 0), ("1_base", P["1_base"], 0), ("2_middle_ring", P["2_middle_ring"], 0),
          ("3_led_carrier", P["3_led_carrier"], 0), ("4_diffuser_dome", P["4_diffuser_dome"], 0)])
setup(ax, -5, 185, title="Assembled  (Ø97 × 175 mm)")
# 2 exploded
ax = fig.add_subplot(1, 3, 2, projection="3d")
E = [("e27_cap", O["e27_cap"], -45), ("1_base", P["1_base"], 0), ("driver_board", O["driver_board"], 45),
     ("driver_tall_parts", O["driver_tall_parts"], 45), ("2_middle_ring", P["2_middle_ring"], 95),
     ("battery_holder_18650", O["battery_holder_18650"], 95), ("battery_cell", O["battery_cell"], 95),
     ("3_led_carrier", P["3_led_carrier"], 150), ("aluminium_disc", O["aluminium_disc"], 175),
     ("led_board", O["led_board"], 195), ("4_diffuser_dome", P["4_diffuser_dome"], 225)]
draw(ax, E)
setup(ax, -50, 410, elev=12, title="")
ax.text2D(0.3, 0.97, "Exploded", transform=ax.transAxes, fontsize=12, fontweight="bold")
labels = [(-35, "E27 cap (bought)"), (45, "1  Base"), (115, "Driver board"), (205, "2  Middle ring + 18650"),
          (275, "3  LED carrier"), (305, "Aluminium disc"), (328, "LED board"), (385, "4  Diffuser dome")]
for z, t in labels:
    ax.text(110, -110, z, t, fontsize=10)
# 3 section
ax = fig.add_subplot(1, 3, 3, projection="3d")
S = [(n, s.intersect(half), 0) for n, s in [("e27_cap", O["e27_cap"]), ("1_base", P["1_base"]),
     ("2_middle_ring", P["2_middle_ring"]), ("3_led_carrier", P["3_led_carrier"]), ("4_diffuser_dome", P["4_diffuser_dome"])]]
S += [("driver_board", O["driver_board"], 0), ("driver_tall_parts", O["driver_tall_parts"], 0),
      ("battery_holder_18650", O["battery_holder_18650"], 0), ("battery_cell", O["battery_cell"], 0),
      ("aluminium_disc", O["aluminium_disc"], 0), ("led_board", O["led_board"], 0)]
draw(ax, S)
setup(ax, -5, 185, elev=8, azim=-90, title="Cut-away: what sits where")
plt.tight_layout()
plt.savefig(bc.OUT / "preview.png", dpi=110, facecolor="white", bbox_inches="tight", pad_inches=0.2)
print("saved")
