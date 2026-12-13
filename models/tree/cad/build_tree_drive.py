"""Build the tree drive as a parametric FreeCAD model (+ STEP for SolidWorks).

Same design as ../tree_drive.scad, but every part is a PartDesign Body made of
fully constrained sketches whose dimensions are expressions on one spreadsheet
("Params"). Change a value there and the whole model follows.

Run headless:
  FreeCAD.AppImage --appimage-extract-and-run freecadcmd build_tree_drive.py
Writes next to this file:
  tree_drive.FCStd         all bodies + params + assembled placements + dummies
  step/<part>.step         one solid per printed part (SolidWorks / any CAD)
  step/tree_drive_assembly.step
"""
import math
import os
import sys

import FreeCAD as App
import Part
import Sketcher
import InvoluteGearFeature

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.getcwd()
OUT_FCSTD = os.path.join(HERE, "tree_drive.FCStd")
STEP_DIR = os.path.join(HERE, "step")

# ---------------------------------------------------------------- parameters
# (alias, value or '=formula', comment). Formulas use the other aliases.
PARAMS = [
    ("# Space", None, ""),
    ("cavity_h", 40, "height under the scene board"),
    ("floor_t", 10, "scene board thickness"),
    ("floor_hole_d", 22.5, "existing hole in the board: MEASURE"),
    ("plateau_gap", 1.5, "plateau underside above the board"),
    ("# Gears (module 1, 2:1)", None, ""),
    ("gear_m", 1, "module"),
    ("pinion_z", 14, "pinion teeth"),
    ("gear_z", 28, "gear teeth"),
    ("gear_w", 6, "face width"),
    ("centre_clr", 0.15, "extra centre distance = backlash"),
    ("centre_d", "=gear_m * (pinion_z + gear_z) / 2 + centre_clr", "servo spline to tree axis"),
    ("# MG90S", None, ""),
    ("servo_l", 22.8, "body length"),
    ("servo_w", 12.2, "body width"),
    ("servo_body_h", 29, "case height"),
    ("servo_horn_top", 33.6, "measured: bottom to top of horn"),
    ("servo_shaft_off", 5.9, "spline centre from near end of body"),
    ("ear_z", 15.9, "underside of the mounting ears"),
    ("ear_span", 32.2, "ears tip to tip"),
    ("ear_hole_pitch", 27.8, "ear screw pitch"),
    ("ear_t", 2.5, "ear thickness"),
    ("# Cross horn", None, ""),
    ("horn_arm_l", 19, "tip to tip"),
    ("horn_arm_w", 5.5, "arm width (pocket uses 0.85x)"),
    ("horn_hub_d", 7.5, "hub diameter"),
    ("horn_t", 2.2, "pocket depth in the pinion"),
    ("horn_screw_d", 2.4, "horn screw clearance"),
    ("horn_head_d", 5, "screw head counterbore"),
    ("# Slip ring 5x22 through-bore", None, ""),
    ("sr_body_d", 22, "housing OD"),
    ("sr_body_h", 20, "housing length: MEASURE"),
    ("sr_rotor_d", 8, "rotor sleeve OD: MEASURE"),
    ("sr_rotor_h", 2, "rotor sleeve stick-out: MEASURE"),
    ("sr_wire_d", 4, "stator wire bundle"),
    ("rotor_wire_hole", 2.6, "2 holes, 3 rotor wires each"),
    ("# Shaft", None, ""),
    ("shaft_od", 12, "lower shaft"),
    ("shaft_id", 9, "wire bore around the rod"),
    ("plug_t", 3, "solid part above the rotor socket"),
    ("neck_clr", 0.3, "radial play in the board hole"),
    ("neck_od", "=floor_hole_d - 2 * neck_clr", "runs in the board hole"),
    ("neck_id", 14, "neck bore"),
    ("bush_clr", 0.3, "radial play around the shaft in the tower"),
    ("collar_h", 2, "thrust collar on the tower"),
    ("collar_d", "=shaft_od + 5", "thrust collar diameter"),
    ("slot_w", 4, "2 drive slots in the neck top for the plateau tabs"),
    ("web_t", 3, "rod-centring web in the neck"),
    ("web_hole_d", 3.6, "3 wire holes in the web"),
    ("# Rod (fixed axle)", None, ""),
    ("rod_d", 5, "= slip ring bore, smooth steel"),
    ("rod_fix_d", 4.9, "press fit + glue in the base"),
    ("rod_run_d", 5.3, "shaft and tree turn on the rod"),
    ("rod_above", 40, "rod length above the plateau (into the tree)"),
    ("rod_below", 10, "rod length below the foot (glued into the board)"),
    ("# Bracket", None, ""),
    ("base_t", 3, "foot thickness"),
    ("wall", 2, "general wall"),
    ("screw_d", 3.4, "foot screws (3 mm wood screws)"),
    ("screw_csk_d", 6.5, "countersink diameter"),
    ("lug_d", "=screw_csk_d + 3", "lug width"),
    ("ear_screw_d", 1.6, "M2 self-tap in the ear posts"),
    ("# Plateau", None, ""),
    ("plateau_d", 150, ""),
    ("plateau_t", 3, ""),
    ("plateau_hole_r", 22.5, "4 tree holes on this radius"),
    ("plateau_hole_d", 3, ""),
    ("key_clr", 0.2, "clearance plateau hole/tabs to neck/slots"),
    ("rib_n", 8, "stiffening ribs on top of the plateau"),
    ("rib_w", 2, "rib width"),
    ("rib_r_in", 30, "ribs start here: centre stays flat for the tree"),
    ("rib_r_out", "=plateau_d / 2 - 3", "ribs end here"),
    ("rib_h_in", 6, "rib height at the ring"),
    ("rib_h_out", 2, "rib height at the outer end"),
    ("# Derived heights (global z, 0 = underside of the foot)", None, ""),
    ("pinion_bot", "=servo_horn_top - horn_t", ""),
    ("gear_bot", "=pinion_bot", ""),
    ("gear_top", "=gear_bot + gear_w", ""),
    ("sr_top", "=base_t + sr_body_h", ""),
    ("shaft_bot", "=sr_top + 0.3", "bottom of the gear/shaft part"),
    ("tower_top", "=shaft_bot + 1", "collar rests here"),
    ("tower_od", "=sr_body_d + 2 * wall + 1", ""),
    ("sock_top", "=shaft_bot + sr_rotor_h + 0.3", ""),
    ("plateau_bot", "=cavity_h + floor_t + plateau_gap", ""),
    ("web_z", "=plateau_bot - 3.5", ""),
    ("rod_top", "=plateau_bot + plateau_t + rod_above", ""),
    ("rod_len", "=rod_top + rod_below", "cut the rod to this"),
    ("servo_x", "=centre_d", ""),
    ("foot_r", "=(tower_od + 6) / 2", ""),
    ("ear_y1", "=-servo_shaft_off + servo_l / 2 - ear_hole_pitch / 2", ""),
    ("ear_y2", "=-servo_shaft_off + servo_l / 2 + ear_hole_pitch / 2", ""),
    ("foot_xl", "=servo_x - servo_w / 2 - wall", ""),
    ("foot_xr", "=servo_x + servo_w / 2 + wall", ""),
    ("foot_yb", "=-servo_shaft_off - (ear_span - servo_l) / 2", ""),
    ("foot_yt", "=foot_yb + ear_span", ""),
    ("hole_r1", "=tower_od / 2 + 5", "tower-side foot holes radius"),
    ("hole_x2", "=servo_x + servo_w / 2 + wall + 4", "servo-side foot holes x"),
]


def P(name):
    return "Params." + name


# ---------------------------------------------------------------- document
doc = App.newDocument("tree_drive")
ss = doc.addObject("Spreadsheet::Sheet", "Params")
row = 1
for alias, val, comment in PARAMS:
    if val is None:
        ss.set(f"A{row}", alias.lstrip("# "))
        ss.setStyle(f"A{row}", "bold")
    else:
        ss.set(f"A{row}", alias)
        ss.set(f"B{row}", str(val))
        ss.setAlias(f"B{row}", alias)
        ss.set(f"C{row}", "'" + comment if comment else "")
    row += 1
doc.recompute()


def ev(expr):
    """Numeric value of an expression on the spreadsheet."""
    v = ss.evalExpression(expr)
    return float(getattr(v, "Value", v))


# ---------------------------------------------------------------- sketch helper
class Sk:
    """Fully constrained sketch built from expressions.

    Coordinates and sizes are expression strings; the geometry is created at
    their current values and every dimension is bound to its expression.
    """

    def __init__(self, body, name, z=None, plane="XY_Plane"):
        self.body = body
        self.sk = body.newObject("Sketcher::SketchObject", name)
        feat = [f for f in body.Origin.OriginFeatures if f.Role == plane][0]
        self.sk.AttachmentSupport = [(feat, "")]
        self.sk.MapMode = "FlatFace"
        if z is not None:
            self.sk.setExpression(".AttachmentOffset.Base.z", z)
        self.n = 0

    # -- low level
    def g(self, geo):
        return self.sk.addGeometry(geo, False)

    def c(self, *args):
        return self.sk.addConstraint(Sketcher.Constraint(*args))

    def dim(self, kind, args, expr):
        val = ev(expr)
        i = self.sk.addConstraint(Sketcher.Constraint(kind, *args, val))
        name = f"d{self.n}"
        self.n += 1
        self.sk.renameConstraint(i, name)
        self.sk.setExpression(f"Constraints.{name}", expr)
        return i

    def fix_point(self, gi, pos, xe, ye):
        """Pin point (gi,pos) to (xe, ye) relative to the sketch origin."""
        if xe == "0" and ye == "0":
            self.c("Coincident", gi, pos, -1, 1)
            return
        if xe == "0":
            self.c("PointOnObject", gi, pos, -2)
        else:
            self.dim("DistanceX", (-1, 1, gi, pos), xe)
        if ye == "0":
            self.c("PointOnObject", gi, pos, -1)
        else:
            self.dim("DistanceY", (-1, 1, gi, pos), ye)

    # -- shapes
    def circle(self, xe, ye, de):
        gi = self.g(Part.Circle(App.Vector(ev(xe), ev(ye), 0), App.Vector(0, 0, 1), ev(de) / 2))
        self.fix_point(gi, 3, xe, ye)
        self.dim("Diameter", (gi,), de)
        return gi

    def rect(self, x0, y0, w, h):
        X0, Y0, W, H = ev(x0), ev(y0), ev(w), ev(h)
        pts = [(X0, Y0), (X0 + W, Y0), (X0 + W, Y0 + H), (X0, Y0 + H)]
        ls = [self.g(Part.LineSegment(App.Vector(*pts[i], 0), App.Vector(*pts[(i + 1) % 4], 0))) for i in range(4)]
        for i in range(4):
            self.c("Coincident", ls[i], 2, ls[(i + 1) % 4], 1)
        self.c("Horizontal", ls[0]); self.c("Horizontal", ls[2])
        self.c("Vertical", ls[1]); self.c("Vertical", ls[3])
        self.fix_point(ls[0], 1, x0, y0)
        self.dim("DistanceX", (ls[0], 1, ls[0], 2), w)
        self.dim("DistanceY", (ls[1], 1, ls[1], 2), h)

    def poly(self, pts):
        """Closed polygon; every vertex pinned by its own expressions."""
        n = len(pts)
        P_ = [(ev(x), ev(y)) for x, y in pts]
        ls = [self.g(Part.LineSegment(App.Vector(*P_[i], 0), App.Vector(*P_[(i + 1) % n], 0))) for i in range(n)]
        for i in range(n):
            self.c("Coincident", ls[i], 2, ls[(i + 1) % n], 1)
        for i in range(n):
            self.fix_point(ls[i], 1, *pts[i])

    def slot(self, c1, c2, de):
        """Stadium between centres c1, c2 (expression pairs), width de."""
        x1, y1, x2, y2, r = ev(c1[0]), ev(c1[1]), ev(c2[0]), ev(c2[1]), ev(de) / 2
        ux, uy = x2 - x1, y2 - y1
        L = math.hypot(ux, uy); ux, uy = ux / L, uy / L
        nx, ny = -uy, ux
        phi = math.atan2(ny, nx)
        a1 = self.g(Part.ArcOfCircle(Part.Circle(App.Vector(x1, y1, 0), App.Vector(0, 0, 1), r), phi, phi + math.pi))
        a2 = self.g(Part.ArcOfCircle(Part.Circle(App.Vector(x2, y2, 0), App.Vector(0, 0, 1), r), phi + math.pi, phi + 2 * math.pi))
        l1 = self.g(Part.LineSegment(App.Vector(x1 - r * nx, y1 - r * ny, 0), App.Vector(x2 - r * nx, y2 - r * ny, 0)))
        l2 = self.g(Part.LineSegment(App.Vector(x2 + r * nx, y2 + r * ny, 0), App.Vector(x1 + r * nx, y1 + r * ny, 0)))
        self.c("Tangent", a1, 2, l1, 1)
        self.c("Tangent", l1, 2, a2, 1)
        self.c("Tangent", a2, 2, l2, 1)
        self.c("Tangent", l2, 2, a1, 1)
        self.c("Equal", a1, a2)
        self.dim("Radius", (a1,), f"({de}) / 2")
        self.fix_point(a1, 3, *c1)
        self.fix_point(a2, 3, *c2)

    def foot_outline(self):
        """Hull of the tower disc and the servo rectangle: arc + tangent lines."""
        R = ev(P("foot_r"))
        xl, xr, yb, yt = (ev(P(k)) for k in ("foot_xl", "foot_xr", "foot_yb", "foot_yt"))

        def tangent_angle(px, py, side):
            d = math.hypot(px, py)
            return math.atan2(py, px) + side * math.acos(R / d)

        t1 = tangent_angle(xl, yt, +1)
        t4 = tangent_angle(xl, yb, -1)
        arc = self.g(Part.ArcOfCircle(Part.Circle(App.Vector(0, 0, 0), App.Vector(0, 0, 1), R), t1, t4 + 2 * math.pi))
        T1 = (R * math.cos(t1), R * math.sin(t1))
        T4 = (R * math.cos(t4), R * math.sin(t4))
        top = self.g(Part.LineSegment(App.Vector(xl, yt, 0), App.Vector(xr, yt, 0)))
        right = self.g(Part.LineSegment(App.Vector(xr, yt, 0), App.Vector(xr, yb, 0)))
        bot = self.g(Part.LineSegment(App.Vector(xr, yb, 0), App.Vector(xl, yb, 0)))
        l4 = self.g(Part.LineSegment(App.Vector(xl, yb, 0), App.Vector(*T4, 0)))
        l5 = self.g(Part.LineSegment(App.Vector(*T1, 0), App.Vector(xl, yt, 0)))
        self.c("Coincident", top, 2, right, 1)
        self.c("Coincident", right, 2, bot, 1)
        self.c("Coincident", bot, 2, l4, 1)
        self.c("Coincident", l5, 2, top, 1)
        self.c("Tangent", l4, 2, arc, 2)
        self.c("Tangent", arc, 1, l5, 1)
        self.c("Horizontal", top); self.c("Horizontal", bot); self.c("Vertical", right)
        self.c("Coincident", arc, 3, -1, 1)
        self.dim("Radius", (arc,), P("foot_r"))
        self.fix_point(top, 1, P("foot_xl"), P("foot_yt"))
        self.fix_point(right, 2, P("foot_xr"), P("foot_yb"))
        self.dim("DistanceX", (-1, 1, bot, 2), P("foot_xl"))


# ---------------------------------------------------------------- feature helpers
def pad(body, sk, length, name, reversed_=False):
    f = body.newObject("PartDesign::Pad", name)
    f.Profile = sk.sk
    f.setExpression("Length", length)
    f.Reversed = reversed_
    sk.sk.Visibility = False
    return f


def pocket(body, sk, depth, name, reversed_=False, through=False, midplane=False):
    f = body.newObject("PartDesign::Pocket", name)
    f.Profile = sk.sk
    if through:
        f.Type = "ThroughAll"
    else:
        f.setExpression("Length", depth)
    f.Reversed = reversed_
    if midplane:
        f.SideType = "Symmetric"
    sk.sk.Visibility = False
    return f


def gear_profile(body, name, teeth, z=None):
    g = body.newObject("Part::Part2DObjectPython", name)
    InvoluteGearFeature._InvoluteGear(g)
    g.setExpression("NumberOfTeeth", P(teeth))
    g.setExpression("Modules", P("gear_m") + " * 1 mm")
    g.PressureAngle = 20
    g.HighPrecision = True
    g.ExternalGear = True
    feat = [f for f in body.Origin.OriginFeatures if f.Role == "XY_Plane"][0]
    g.AttachmentSupport = [(feat, "")]
    g.MapMode = "FlatFace"
    if z is not None:
        g.setExpression(".AttachmentOffset.Base.z", z)
    return g


# ================================================================ BRACKET
br = doc.addObject("PartDesign::Body", "Bracket")

s = Sk(br, "FootSketch"); s.foot_outline()
pad(br, s, P("base_t"), "Foot")

s = Sk(br, "LugSketch")
lug_holes = [
    (f"-{P('hole_r1')} * cos(45 deg)", f"{P('hole_r1')} * sin(45 deg)"),
    (f"-{P('hole_r1')} * cos(45 deg)", f"-{P('hole_r1')} * sin(45 deg)"),
    (P("hole_x2"), f"-{P('servo_shaft_off')}"),
    (P("hole_x2"), f"-{P('servo_shaft_off')} + {P('servo_l')}"),
]
for hx, hy in lug_holes:
    s.slot((hx, hy), (f"0.8 * ({hx})", f"0.8 * ({hy})"), P("lug_d"))
pad(br, s, P("base_t"), "Lugs")

s = Sk(br, "TowerSketch"); s.circle("0", "0", P("tower_od"))
pad(br, s, P("tower_top"), "Tower")

s = Sk(br, "EarPostSketch")
for ye in ("ear_y1", "ear_y2"):
    s.rect(f"{P('servo_x')} - {P('servo_w')} / 2", f"{P(ye)} - 3", P("servo_w"), "6")
pad(br, s, P("ear_z"), "EarPosts")

s = Sk(br, "ServoCutSketch")
s.rect(f"{P('servo_x')} - {P('servo_w')} / 2 - 0.3", f"-{P('servo_shaft_off')} - 0.3",
       f"{P('servo_w')} + 0.6", f"{P('servo_l')} + 0.6")
pocket(br, s, None, "ServoCut", through=True, midplane=True)

s = Sk(br, "SlipRingPocketSketch", z=P("sr_top"))
s.circle("0", "0", f"{P('sr_body_d')} + 0.3")
pocket(br, s, P("sr_body_h"), "SlipRingPocket")

s = Sk(br, "ShaftClearSketch", z=P("tower_top"))
s.circle("0", "0", f"{P('shaft_od')} + 2 * {P('bush_clr')}")
pocket(br, s, f"{P('tower_top')} - {P('sr_top')} + 0.01", "ShaftClear")

s = Sk(br, "RodHoleSketch"); s.circle("0", "0", P("rod_fix_d"))
pocket(br, s, None, "RodHole", through=True, midplane=True)

s = Sk(br, "WireSlotSketch", z=f"{P('base_t')} + {P('sr_wire_d')} + 2")
s.rect(f"-{P('tower_od')} / 2 - 1", f"-({P('sr_wire_d')} + 1) / 2",
       f"{P('tower_od')} / 2 + 1 - {P('sr_body_d')} / 2 + 1", f"{P('sr_wire_d')} + 1")
pocket(br, s, f"{P('sr_wire_d')} + 2", "WireSlot")

s = Sk(br, "EarScrewSketch", z=P("ear_z"))
for ye in ("ear_y1", "ear_y2"):
    s.circle(P("servo_x"), P(ye), P("ear_screw_d"))
pocket(br, s, "8", "EarScrewHoles")

s = Sk(br, "FootScrewSketch", z=P("base_t"))
for hx, hy in lug_holes:
    s.circle(hx, hy, P("screw_d"))
doc.recompute()  # the Hole feature needs a computed base shape
h = br.newObject("PartDesign::Hole", "FootScrews")
h.Profile = s.sk
h.setExpression("Diameter", P("screw_d"))
h.DepthType = "ThroughAll"
h.Threaded = False
h.HoleCutType = "Countersink"
h.setExpression("HoleCutDiameter", P("screw_csk_d"))
h.HoleCutCountersinkAngle = 90
s.sk.Visibility = False

# ================================================================ GEAR + SHAFT
# local z = global z - shaft_bot
gs = doc.addObject("PartDesign::Body", "GearShaft")


def L(expr):  # global height -> local
    return f"({expr}) - {P('shaft_bot')}"


s = Sk(gs, "LowerShaftSketch"); s.circle("0", "0", P("shaft_od"))
pad(gs, s, f"{L(P('gear_bot'))} + 0.01", "LowerShaft")

s = Sk(gs, "CollarSketch", z=L(P("tower_top"))); s.circle("0", "0", P("collar_d"))
pad(gs, s, P("collar_h"), "Collar")

g = gear_profile(gs, "GearProfile", "gear_z", z=L(P("gear_bot")))
f = gs.newObject("PartDesign::Pad", "Gear"); f.Profile = g; f.setExpression("Length", P("gear_w")); g.Visibility = False

s = Sk(gs, "NeckSketch", z=f"{L(P('gear_top'))} - 0.01"); s.circle("0", "0", P("neck_od"))
pad(gs, s, f"{P('plateau_bot')} + {P('plateau_t')} - {P('gear_top')} + 0.01", "Neck")

# two drive slots through the neck wall at the top; the plateau tabs sit in them
s = Sk(gs, "DriveSlotSketch", z=L(f"{P('plateau_bot')} + {P('plateau_t')}"))
slot_len = f"{P('neck_od')} / 2 - {P('neck_id')} / 2 + 1.5"
s.rect(f"{P('neck_id')} / 2 - 0.5", f"-{P('slot_w')} / 2", slot_len, P("slot_w"))
s.rect(f"-({P('neck_od')} / 2 + 1)", f"-{P('slot_w')} / 2", slot_len, P("slot_w"))
pocket(gs, s, P("plateau_t"), "DriveSlots")

s = Sk(gs, "SocketSketch"); s.circle("0", "0", f"{P('sr_rotor_d')} + 0.2")
pocket(gs, s, f"{P('sock_top')} - {P('shaft_bot')}", "RotorSocket", reversed_=True)

s = Sk(gs, "RodBoreSketch"); s.circle("0", "0", P("rod_run_d"))
pocket(gs, s, None, "RodBore", through=True, midplane=True)

s = Sk(gs, "RotorWireSketch", z=f"{L(P('sock_top'))} - 1")
wx = f"{P('rod_run_d')} / 2 + {P('rotor_wire_hole')} / 2 - 0.3"
s.circle(wx, "0", P("rotor_wire_hole"))
s.circle(f"-({wx})", "0", P("rotor_wire_hole"))
pocket(gs, s, f"{P('plug_t')} + 2", "RotorWireHoles", reversed_=True)

# inner bore (revolved): lower bore + cone + neck bore, interrupted by the web
s = Sk(gs, "BoreSketch", plane="XZ_Plane")
za = L(f"{P('sock_top')} + {P('plug_t')}")
zb = L(f"{P('gear_top')} + 1")
zc = L(f"{P('gear_top')} + 1 + ({P('neck_id')} - {P('shaft_id')}) / 2")
zw = L(P("web_z"))
zw2 = L(f"{P('web_z')} + {P('web_t')}")
zt = L(f"{P('plateau_bot')} + {P('plateau_t')} + 1")
rs, rn = f"{P('shaft_id')} / 2", f"{P('neck_id')} / 2"
s.poly([("0", za), (rs, za), (rs, zb), (rn, zc), (rn, zw), ("0", zw)])
s.poly([("0", zw2), (rn, zw2), (rn, zt), ("0", zt)])
gr = gs.newObject("PartDesign::Groove", "Bore")
gr.Profile = s.sk
gr.ReferenceAxis = (s.sk, ["V_Axis"])
gr.Angle = 360
s.sk.Visibility = False

s = Sk(gs, "WebHoleSketch", z=L(f"{P('web_z')} + {P('web_t')}"))
wr = f"({P('rod_run_d')} / 2 + {P('neck_id')} / 2) / 2 + 0.4"
for a in (0, 120, 240):
    s.circle(f"({wr}) * cos({a} deg)" if a else wr, f"({wr}) * sin({a} deg)" if a else "0", P("web_hole_d"))
pocket(gs, s, f"{P('web_t')} + 0.02", "WebHoles")

# ================================================================ PINION
pn = doc.addObject("PartDesign::Body", "Pinion")
g = gear_profile(pn, "PinionProfile", "pinion_z")
f = pn.newObject("PartDesign::Pad", "PinionGear"); f.Profile = g
f.setExpression("Length", f"{P('gear_w')} + {P('horn_t')}"); g.Visibility = False

s = Sk(pn, "HornHubSketch"); s.circle("0", "0", f"{P('horn_hub_d')} + 0.3")
pocket(pn, s, P("horn_t"), "HornHub", reversed_=True)
aw = f"{P('horn_arm_w')} * 0.85"
s = Sk(pn, "HornArmXSketch")
s.rect(f"-({P('horn_arm_l')} + 0.3) / 2", f"-({aw}) / 2", f"{P('horn_arm_l')} + 0.3", aw)
pocket(pn, s, P("horn_t"), "HornArmX", reversed_=True)
s = Sk(pn, "HornArmYSketch")
s.rect(f"-({aw}) / 2", f"-({P('horn_arm_l')} + 0.3) / 2", aw, f"{P('horn_arm_l')} + 0.3")
pocket(pn, s, P("horn_t"), "HornArmY", reversed_=True)

s = Sk(pn, "HornScrewSketch"); s.circle("0", "0", P("horn_screw_d"))
pocket(pn, s, None, "HornScrew", through=True, midplane=True)
s = Sk(pn, "HeadSketch", z=f"{P('gear_w')} + {P('horn_t')}"); s.circle("0", "0", P("horn_head_d"))
pocket(pn, s, f"{P('gear_w')} - 1.5", "ScrewHead")

# ================================================================ PLATEAU
pl = doc.addObject("PartDesign::Body", "Plateau")
s = Sk(pl, "DiscSketch"); s.circle("0", "0", P("plateau_d"))
pad(pl, s, P("plateau_t"), "Disc")
s = Sk(pl, "NeckHoleSketch"); s.circle("0", "0", f"{P('neck_od')} + 2 * {P('key_clr')}")
pocket(pl, s, None, "NeckHole", through=True, midplane=True)
# tabs reaching into the neck's drive slots
s = Sk(pl, "TabSketch")
tab_w = f"{P('slot_w')} - 2 * {P('key_clr')}"
tab_len = f"{P('neck_od')} / 2 + {P('key_clr')} + 1 - {P('neck_id')} / 2 - 0.5"
s.rect(f"{P('neck_id')} / 2 + 0.5", f"-({tab_w}) / 2", tab_len, tab_w)
s.rect(f"-({P('neck_od')} / 2 + {P('key_clr')} + 1)", f"-({tab_w}) / 2", tab_len, tab_w)
pad(pl, s, P("plateau_t"), "Tabs")
s = Sk(pl, "TreeHoleSketch")
s.circle(P("plateau_hole_r"), "0", P("plateau_hole_d"))
s.circle("0", P("plateau_hole_r"), P("plateau_hole_d"))
s.circle(f"-{P('plateau_hole_r')}", "0", P("plateau_hole_d"))
s.circle("0", f"-{P('plateau_hole_r')}", P("plateau_hole_d"))
pocket(pl, s, None, "TreeHoles", through=True, midplane=True)

# stiffening on top: ring at rib_r_in + rib_n tapered radial ribs
s = Sk(pl, "RibRingSketch", z=f"{P('plateau_t')} - 0.01")
s.circle("0", "0", f"2 * {P('rib_r_in')} + {P('rib_w')}")
s.circle("0", "0", f"2 * {P('rib_r_in')} - {P('rib_w')}")
pad(pl, s, f"{P('rib_h_in')} + 0.01", "RibRing")
s = Sk(pl, "RibSketch", plane="XZ_Plane")
zb = f"{P('plateau_t')} - 0.01"
s.poly([(P("rib_r_in"), zb), (P("rib_r_out"), zb),
        (P("rib_r_out"), f"{P('plateau_t')} + {P('rib_h_out')}"),
        (P("rib_r_in"), f"{P('plateau_t')} + {P('rib_h_in')}")])
rib = pl.newObject("PartDesign::Pad", "Rib")
rib.Profile = s.sk
rib.setExpression("Length", P("rib_w"))
rib.SideType = "Symmetric"
s.sk.Visibility = False
doc.recompute()
pp = pl.newObject("PartDesign::PolarPattern", "Ribs")
if hasattr(pp, "Originals"):
    pp.Originals = [rib]
else:
    pp.Features = [rib]
zax = [f for f in pl.Origin.OriginFeatures if f.Role == "Z_Axis"][0]
pp.Axis = (zax, [""])
pp.Angle = 360
pp.setExpression("Occurrences", P("rib_n"))
pl.Tip = pp  # newObject does not move the tip past a pattern

# ================================================================ assembly placements + dummies
gs.setExpression(".Placement.Base.z", P("shaft_bot"))
pn.setExpression(".Placement.Base.x", P("servo_x"))
pn.setExpression(".Placement.Base.z", P("pinion_bot"))
pn.setExpression(".Placement.Rotation.Angle", f"180 deg / {P('pinion_z')}")
pl.setExpression(".Placement.Base.z", P("plateau_bot"))

ref = doc.addObject("App::DocumentObjectGroup", "Reference_not_printed")


def dummy(kind, name, **exprs):
    o = doc.addObject(kind, name)
    for k, v in exprs.items():
        o.setExpression(k, v)
    ref.addObject(o)
    return o


dummy("Part::Cylinder", "Rod", Radius=f"{P('rod_d')} / 2", Height=P("rod_len"),
      **{".Placement.Base.z": f"-{P('rod_below')}"})
dummy("Part::Cylinder", "SlipRing", Radius=f"{P('sr_body_d')} / 2", Height=P("sr_body_h"),
      **{".Placement.Base.z": P("base_t")})
dummy("Part::Cylinder", "SlipRingRotor", Radius=f"{P('sr_rotor_d')} / 2", Height=P("sr_rotor_h"),
      **{".Placement.Base.z": P("sr_top")})
dummy("Part::Box", "Servo", Length=P("servo_w"), Width=P("servo_l"), Height=P("servo_body_h"),
      **{".Placement.Base.x": f"{P('servo_x')} - {P('servo_w')} / 2", ".Placement.Base.y": f"-{P('servo_shaft_off')}"})
dummy("Part::Box", "ServoEars", Length=P("servo_w"), Width=P("ear_span"), Height=P("ear_t"),
      **{".Placement.Base.x": f"{P('servo_x')} - {P('servo_w')} / 2",
         ".Placement.Base.y": f"-{P('servo_shaft_off')} - ({P('ear_span')} - {P('servo_l')}) / 2",
         ".Placement.Base.z": P("ear_z")})
# wire bundles (reference only, rebuilt from the params on every run)
def wire_path(name, pts, d):
    pts = [App.Vector(*q) for q in pts]
    path = Part.Wire(Part.makePolygon(pts))
    prof = Part.Wire(Part.makeCircle(d / 2, pts[0], pts[1] - pts[0]))
    o = doc.addObject("Part::Feature", name)
    o.Shape = path.makePipeShell([prof], True, True)
    ref.addObject(o)
    return o


doc.recompute()
_v = {k: ev(P(k)) for k in ("base_t", "sr_body_d", "sr_wire_d", "tower_od", "sock_top", "plug_t",
                            "rod_run_d", "rotor_wire_hole", "shaft_id", "gear_top", "neck_id",
                            "web_z", "web_t", "plateau_bot", "plateau_t", "foot_r")}
# stator: leaves the housing at the bottom, out through the side slot, away from the servo
zs = _v["base_t"] + _v["sr_wire_d"] / 2 + 0.5
wire_path("StatorWires", [(-_v["sr_body_d"] / 2 + 2, 0, zs), (-_v["tower_od"] / 2 - 15, 0, zs),
                          (-_v["tower_od"] / 2 - 25, 0, zs - 0.01)], 3)
# rotor: up through the plug holes, the shaft bore, a web hole, out of the neck into the tree
rw = (_v["rod_run_d"] / 2 + _v["neck_id"] / 2) / 2 + 0.4  # web hole radius (holes at 0/120/240 deg)
z_top = _v["plateau_bot"] + _v["plateau_t"] + 25
for i, (sgn, a) in enumerate(((1, 0), (-1, 120))):
    rx = sgn * (_v["rod_run_d"] / 2 + _v["rotor_wire_hole"] / 2 - 0.3)
    wx_, wy_ = rw * math.cos(math.radians(a)), rw * math.sin(math.radians(a))
    wire_path(f"RotorWires{i + 1}", [(rx, 0, _v["sock_top"] - 0.5), (rx, 0, _v["gear_top"] + 1),
                                     (wx_, wy_, _v["web_z"] - 2), (wx_, wy_, z_top)], 1.8)

board = doc.addObject("Part::Cut", "Board")
bb = doc.addObject("Part::Box", "BoardBlock")
bb.Length = bb.Width = 90
bb.Placement.Base = App.Vector(-45, -45, 0)
bb.setExpression(".Placement.Base.z", P("cavity_h"))
bb.setExpression("Height", P("floor_t"))
bh = doc.addObject("Part::Cylinder", "BoardHole")
bh.setExpression("Radius", f"{P('floor_hole_d')} / 2")
bh.setExpression("Height", f"{P('floor_t')} + 2")
bh.setExpression(".Placement.Base.z", f"{P('cavity_h')} - 1")
board.Base, board.Tool = bb, bh
ref.addObject(board)

doc.recompute()

# ---------------------------------------------------------------- checks
ok = True
for o in doc.Objects:
    if o.TypeId == "Sketcher::SketchObject":
        bad = [n for n in ("ConflictingConstraints", "RedundantConstraints", "MalformedConstraints") if getattr(o, n)]
        status = "OK" if (o.FullyConstrained and not bad) else "NOT FULLY CONSTRAINED"
        if status != "OK" or bad:
            ok = False
            print(f"  {o.getParentGeoFeatureGroup().Name}/{o.Name}: {status} {bad}")
    if "Invalid" in o.State or "Error" in o.State:
        ok = False
        print(f"  ERROR {o.Name}: {o.State}")
bodies = [br, gs, pn, pl]
for b in bodies:
    sh = b.Shape
    print(f"{b.Name}: valid={sh.isValid()} solids={len(sh.Solids)} volume={sh.Volume:.0f} mm3")
    if not sh.isValid() or len(sh.Solids) != 1:
        ok = False

# interference between printed parts in the assembled position
for i, a in enumerate(bodies):
    for b in bodies[i + 1:]:
        v = a.Shape.common(b.Shape).Volume
        if v > 0.5:
            print(f"  INTERFERENCE {a.Name} x {b.Name}: {v:.1f} mm3")
for w in ("StatorWires", "RotorWires1", "RotorWires2"):
    for b in bodies:
        v = doc.getObject(w).Shape.common(b.Shape).Volume
        if v > 0.5:
            print(f"  WIRE CLASH {w} x {b.Name}: {v:.1f} mm3")
            ok = False
print("rod length:", ev(P("rod_len")), "mm")
sketches = [o for o in doc.Objects if o.TypeId == "Sketcher::SketchObject"]
print(f"{len(sketches)} sketches, all fully constrained: {all(o.FullyConstrained for o in sketches)}")

# ---------------------------------------------------------------- save + STEP
doc.saveAs(OUT_FCSTD)
os.makedirs(STEP_DIR, exist_ok=True)
import Import  # noqa: E402

names = {"Bracket": "bracket", "GearShaft": "gear_shaft", "Pinion": "pinion", "Plateau": "plateau"}
for b in bodies:
    # single parts at their own origin (print/CAD friendly)
    tmp = doc.addObject("Part::Feature", names[b.Name])
    tmp.Shape = b.Shape.transformGeometry(b.Placement.inverse().toMatrix())
    Import.export([tmp], os.path.join(STEP_DIR, names[b.Name] + ".step"))
    doc.removeObject(tmp.Name)
Import.export(bodies + list(ref.Group), os.path.join(STEP_DIR, "tree_drive_assembly.step"))
# ---------------------------------------------------------------- display settings
# Saved headless there is no GuiDocument.xml, so FreeCAD would show every object
# (all intermediate features, the board block...). Write one: only each body's
# final feature and the dummies are visible; the board stand-in starts hidden.
import zipfile  # noqa: E402

show = set()
for b in bodies:
    show.add(b.Name)
    show.add(b.Tip.Name)
show |= {o.Name for o in ref.Group if o.Name != "Board"} | {"Params", ref.Name}


def vp(name, visible, extra=""):
    v = "true" if visible else "false"
    return (f'<ViewProvider name="{name}" expanded="0"><Properties Count="{2 if extra else 1}">'
            f'<Property name="Visibility" type="App::PropertyBool"><Bool value="{v}"/></Property>{extra}'
            f'</Properties></ViewProvider>')


board_tr = '<Property name="Transparency" type="App::PropertyPercent"><Integer value="80"/></Property>'
vps = [vp(o.Name, o.Name in show, board_tr if o.Name == "Board" else "") for o in doc.Objects]
xml = ('<?xml version="1.0" encoding="utf-8"?>\n<Document SchemaVersion="1">'
       f'<ViewProviderData Count="{len(vps)}">' + "".join(vps) + '</ViewProviderData></Document>\n')
with zipfile.ZipFile(OUT_FCSTD, "a") as z:
    if "GuiDocument.xml" not in z.namelist():
        z.writestr("GuiDocument.xml", xml)

print("saved", OUT_FCSTD)
print("CHECKS", "PASSED" if ok else "FAILED")
sys.exit(0 if ok else 1)
