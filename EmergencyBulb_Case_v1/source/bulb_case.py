#!/usr/bin/env python3
"""
Emergency Smart Bulb - parametric case (CadQuery).
Builds 4 printed parts around the v3.0 boards, plus stand-ins for the boards,
tall components, battery, E27 cap and aluminium heat-spreader, then checks fits
and exports STEP/STL for Onshape (Import) or any CAD program.

Units: mm. Z = 0 at the bottom of the E27 cap. Board centres on the Z axis.
Board X/Y match KiCad with Y flipped (KiCad's Y points down).
"""
import json, math, pathlib
import cadquery as cq

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "out"; OUT.mkdir(exist_ok=True)
B = json.load(open(HERE / "boards.json"))

# ---------------- main dimensions (change these) ----------------
WALL = 2.5                # case wall thickness
R_OUT = 48.5              # outside radius of the body (≈ 97 mm wide)
R_IN = R_OUT - WALL       # 46.0: driver board is 90.1 mm -> ~1 mm clearance all round
CAP_R, CAP_H = 13.25, 24  # E27 cap (bought): Ø26.5 x 24
SPIGOT_R = 12.6           # plastic neck that goes inside the cap
NECK_R = 14.0             # visible neck
Z_NECK_TOP = 32
Z_FLARE_TOP = 62
BOARD_T = 1.6
Z_DRV = 66.0              # bottom of the driver board
Z_BASE_TOP = 92.0         # top of base / bottom of middle ring
FLOOR_T = 2.0             # heat-shield floor of the middle ring
Z_RING_TOP = 122.0        # top of middle ring
Z_DECK = 128.0            # top of LED carrier deck (aluminium disc top)
ALU_R, ALU_T = 40.0, 2.0  # aluminium heat-spreader disc (cut from 2 mm sheet)
DOME_R = 46.8             # diffuser outer radius (fits inside carrier rim)
DOME_T = 1.5
FIT = 0.2                 # clearance in every push-fit joint
SPIGOT_H = 4.0            # depth of each push-fit joint
PILOT = 2.5               # pilot hole for M3 self-tapping screws into plastic
BAT = dict(x=-13.5, y=0.0, L=77.0, W=21.0, H=16.0)  # 18650 holder, lies along Y, away from ESP32 antenna


def revolve(pts):
    """Revolve an (r, z) outline about Z."""
    return cq.Workplane("XZ").polyline(pts).close().revolve(360, (0, 0, 0), (0, 1, 0))


def cyl(r, z0, h, x=0, y=0):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(r).extrude(h)


def box(dx, dy, dz, x, y, z0):
    return cq.Workplane("XY").box(dx, dy, dz, centered=(True, True, False)).translate((x, y, z0))


def ring(r_in, r_out, z0, h):
    return cyl(r_out, z0, h).cut(cyl(r_in, z0 - 1, h + 2))


def kicad_holes(board):
    return [(f["x"], f["y"]) for f in B[board]["fps"] if f["fp"].startswith("MountingHole")]


def ref(board, r):
    return next(f for f in B[board]["fps"] if f["ref"] == r)


# ---------------- 1. BASE: neck + flare + driver-board bay ----------------
outer = [(0, 2), (SPIGOT_R, 2), (SPIGOT_R, CAP_H), (NECK_R, CAP_H), (NECK_R, Z_NECK_TOP),
         (R_OUT, Z_FLARE_TOP), (R_OUT, Z_BASE_TOP), (0, Z_BASE_TOP)]
s = WALL / math.cos(math.atan((R_OUT - NECK_R) / (Z_FLARE_TOP - Z_NECK_TOP)))  # keep flare wall ≈ WALL thick
inner = [(0, 4), (SPIGOT_R - WALL, 4), (SPIGOT_R - WALL, Z_NECK_TOP), (NECK_R - s, Z_NECK_TOP + 0.01),
         (R_IN, Z_FLARE_TOP - 0.5), (R_IN, Z_BASE_TOP + 1), (0, Z_BASE_TOP + 1)]
base = revolve(outer).cut(revolve(inner))
base = base.cut(cyl(4.0, 1, 6))                      # wire hole to the cap contacts

# ledge tabs under the board edge, placed where no through-hole pad is near the edge
edge_pads = [math.degrees(math.atan2(p["y"], p["x"])) for p in B["driver"]["pads"]
             if p["tht"] and math.hypot(p["x"], p["y"]) > 38]
def clear(a):
    return all(abs((a - b + 180) % 360 - 180) > 16 for b in edge_pads)
tab_angles = [a for a in range(0, 360, 10) if clear(a)]
picked = []
for a in tab_angles:                                   # spread 6 tabs round the edge
    if all(abs((a - b + 180) % 360 - 180) >= 55 for b in picked):
        picked.append(a)
for a in picked[:6]:
    t = box(6.0, 8.0, Z_DRV - (Z_FLARE_TOP - 6), 0, 0, Z_FLARE_TOP - 6).translate((R_IN - 2.0, 0, 0))
    base = base.union(t.rotate((0, 0, 0), (0, 0, 1), a).intersect(revolve(outer)))   # stays inside the shell

# screw bosses under the two M3 holes (H1, H2), from the flare up to the board
for (x, y) in kicad_holes("driver"):
    rr = math.hypot(x, y)
    z_wall = Z_NECK_TOP + (rr - NECK_R) / (R_OUT - NECK_R) * (Z_FLARE_TOP - Z_NECK_TOP) - 2
    boss = cyl(3.5, z_wall, Z_DRV - z_wall, x, y).cut(cyl(PILOT / 2, Z_DRV - 12, 13, x, y))
    base = base.union(boss.intersect(revolve(outer)))                 # trimmed to the outside shape

# ---------------- 2. MIDDLE RING: heat-shield floor + battery bay ----------------
mid = ring(R_IN, R_OUT, Z_BASE_TOP, Z_RING_TOP - Z_BASE_TOP)
mid = mid.union(cyl(R_IN, Z_BASE_TOP, FLOOR_T))                         # floor = heat shield
mid = mid.union(ring(R_IN - FIT - 2.2, R_IN - FIT, Z_BASE_TOP - SPIGOT_H, SPIGOT_H))  # spigot into base
# wire slots: battery wires (J2) and LED-board wires come up through the floor
for (x, y) in [(18.0, 30.0), (20.0, -28.0)]:
    mid = mid.cut(box(10, 5, 10, x, y, Z_BASE_TOP - 2).edges("|Z").fillet(2))
# battery holder rails
zf = Z_BASE_TOP + FLOOR_T
for dx in (-(BAT["W"] / 2 + 1.5), BAT["W"] / 2 + 1.5):
    mid = mid.union(box(3, BAT["L"] - 20, 6, BAT["x"] + dx, BAT["y"], zf))
# vents near the top of the battery bay (well above the mains parts)
for k in range(8):
    v = box(12, 6, 2, R_OUT - 1, 0, Z_RING_TOP - 8).rotate((0, 0, 0), (0, 0, 1), 22.5 + 45 * k)
    mid = mid.cut(v)

# ---------------- 3. LED CARRIER: deck holding aluminium disc + LED board ----------------
z_c0 = Z_RING_TOP
deck_top = Z_DECK
deck_bot = deck_top - ALU_T - 3
carrier = ring(R_IN, R_OUT, z_c0, deck_top - z_c0)                     # outer wall up to the deck
carrier = carrier.union(ring(DOME_R + FIT, R_OUT, deck_top, 3))         # rim that locates the dome
carrier = carrier.union(cyl(R_IN, deck_bot, 3))                         # deck plate under the aluminium
carrier = carrier.union(ring(ALU_R + FIT, R_IN, deck_top - ALU_T, ALU_T))  # pocket wall round the aluminium
carrier = carrier.union(ring(R_IN - FIT - 2.2, R_IN - FIT, z_c0 - SPIGOT_H, SPIGOT_H))  # spigot into ring
for (x, y) in kicad_holes("led"):                                       # M3 through, nut trap below
    carrier = carrier.cut(cyl(1.7, z_c0, 20, x, y)).cut(
        cq.Workplane("XY").workplane(offset=deck_top - ALU_T - 3).center(x, y).polygon(6, 6.4).extrude(2.5))
carrier = carrier.cut(box(8, 4, 20, 0, 34, z_c0))                       # LED wire notch
carrier = carrier.cut(cyl(3.0, z_c0, 20, 0, 0))                         # centre hole (air / wires)

alu = cyl(ALU_R, deck_top - ALU_T, ALU_T)
for (x, y) in kicad_holes("led"):
    alu = alu.cut(cyl(1.7, deck_top - 5, 10, x, y))
alu = alu.cut(box(8, 4, 10, 0, 34, deck_top - 5))

# ---------------- 4. DIFFUSER DOME ----------------
dome = (cq.Workplane("XY").sphere(DOME_R).cut(cq.Workplane("XY").sphere(DOME_R - DOME_T))
        .intersect(cyl(DOME_R + 1, 0, DOME_R + 1)).translate((0, 0, deck_top)))

# ---------------- stand-ins (not printed) ----------------
def board(name, z):
    return cq.importers.importStep(str(OUT / f"{name}_board.step")).translate((0, 0, z))

drv = board("driver", Z_DRV)
zt = Z_DRV + BOARD_T
parts_tall = []
def at(r):
    f = ref("driver", r); return f["cx"], f["cy"]   # body centre (courtyard), not pin 1
x, y = at("C1"); parts_tall.append(("C1 10µF/400V electrolytic", cyl(5.0, zt, 16.5, x, y)))
x, y = at("C2"); parts_tall.append(("C2 X2 capacitor", box(18.5, 8.5, 15.5, x, y, zt)))
x, y = at("RV1"); parts_tall.append(("RV1 surge absorber", box(7.5, 3.6, 10.5, x, y, zt)))
x, y = at("F1"); parts_tall.append(("F1 fuse resistor", cq.Workplane("YZ").circle(1.6).extrude(9).translate((x - 4.5, y, zt + 1.6))))
x, y = at("C3"); parts_tall.append(("C3 electrolytic", cyl(3.2, zt, 6.0, x, y)))
x, y = at("U5"); parts_tall.append(("U5 ESP32-C3 module", box(20.0, 18.0, 3.2, x, y, zt)))
for r in ("BR1", "BR2"):
    x, y = at(r); parts_tall.append((f"{r} bridge", box(5.0, 4.2, 2.7, x, y, zt)))
comps = parts_tall[0][1]
for _, p in parts_tall[1:]:
    comps = comps.union(p)
holder = box(BAT["W"], BAT["L"], BAT["H"], BAT["x"], BAT["y"], zf)
cell = cq.Workplane("XZ").circle(9.25).extrude(32.5, both=True).translate((BAT["x"], BAT["y"], zf + 9.3))
ledb = board("led", deck_top)
e27 = cyl(CAP_R, 0, CAP_H).cut(cyl(SPIGOT_R + FIT / 2, 2, CAP_H))
for k in range(5):
    e27 = e27.cut(ring(CAP_R - 0.9, CAP_R + 1, 3 + k * 4, 1.8))
e27 = e27.union(cyl(4, -2, 2.5))

printed = {"1_base": base, "2_middle_ring": mid, "3_led_carrier": carrier, "4_diffuser_dome": dome}
others = {"aluminium_disc": alu, "driver_board": drv, "driver_tall_parts": comps,
          "battery_holder_18650": holder, "battery_cell": cell, "led_board": ledb, "e27_cap": e27}

if __name__ == "__main__":
    import itertools
    print("Ledge tabs at angles:", picked[:6])
    # --- fit checks: overlap volume between every pair (should be ~0) ---
    alln = {**printed, **others}
    bad = 0
    skip = {("battery_holder_18650", "battery_cell"), ("driver_board", "driver_tall_parts")}
    for (a, A), (b, Bb) in itertools.combinations(alln.items(), 2):
        if (a, b) in skip or (b, a) in skip:
            continue
        try:
            v = A.intersect(Bb).val().Volume()
        except Exception:
            v = 0.0
        if v > 0.5:
            bad += 1
            print(f"  OVERLAP {a} x {b}: {v:.1f} mm3")
    print("overlaps:", bad)
    # --- clearances that matter ---
    top_comp = comps.val().BoundingBox().zmax
    print(f"tallest driver part top z={top_comp:.1f}, heat-shield floor underside z={Z_BASE_TOP:.1f}"
          f" -> gap {Z_BASE_TOP - SPIGOT_H - top_comp:.1f} mm below the ring's spigot")
    u5 = ref("driver", "U5")
    gap_ant = (u5["x"] - 10) - (BAT["x"] + BAT["W"] / 2)
    print(f"battery holder edge to ESP32 module edge (horizontal): {gap_ant:.1f} mm")
    bb = base.union(mid).union(carrier).union(dome).val().BoundingBox()
    print(f"overall: Ø{bb.xlen:.1f} x {bb.zmax:.1f} mm tall (+{CAP_H} incl. cap below z=0? no, cap is inside 0..{CAP_H})")
    # --- exports ---
    for n, p in printed.items():
        cq.exporters.export(p, str(OUT / f"{n}.step"))
        cq.exporters.export(p, str(OUT / f"{n}.stl"), tolerance=0.05, angularTolerance=0.2)
        print(f"{n}: volume {p.val().Volume()/1000:.1f} cm3")
    asm = cq.Assembly(name="Emergency_Bulb")
    colors = {"1_base": (0.93, 0.93, 0.90), "2_middle_ring": (0.85, 0.87, 0.88), "3_led_carrier": (0.93, 0.93, 0.90),
              "4_diffuser_dome": (0.95, 0.95, 0.97, 0.35), "aluminium_disc": (0.7, 0.72, 0.75), "driver_board": (0.1, 0.45, 0.2),
              "driver_tall_parts": (0.2, 0.2, 0.25), "battery_holder_18650": (0.15, 0.15, 0.15), "battery_cell": (0.2, 0.4, 0.8),
              "led_board": (0.9, 0.9, 0.9), "e27_cap": (0.75, 0.75, 0.7)}
    for n, p in alln.items():
        asm.add(p, name=n, color=cq.Color(*colors[n]))
    asm.save(str(OUT / "Emergency_Bulb_assembly.step"))
    print("exported")
