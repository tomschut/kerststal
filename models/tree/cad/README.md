# Tree drive: parametric CAD

- `tree_drive.FCStd`: FreeCAD 1.1. Four PartDesign bodies (Bracket, GearShaft, Pinion, Plateau), all 28 sketches fully constrained. Every dimension comes from the `Params` spreadsheet: edit a cell, then Recompute. The bodies sit in their assembled positions, and the servo, slip ring, rod and board are reference dummies.
- `step/*.step`: one solid per printed part at its own origin, plus `tree_drive_assembly.step`. Use these for SolidWorks; they import as plain solids with no feature history.
- `build_tree_drive.py`: regenerates everything and checks it (fully constrained, valid solids, no part overlap):
  `FreeCAD_1.1.1-…AppImage --appimage-extract-and-run freecadcmd build_tree_drive.py`

Measure and set before printing: `sr_body_h`, `sr_rotor_d`, `sr_rotor_h`, `floor_hole_d`, `rod_above`.
