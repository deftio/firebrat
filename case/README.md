# Firebrat case

A small printable box for a LilyGO T-Display-S3, an Adafruit MLX90640 breakout and a flat LiPo of about 800 mAh.
With the default numbers the box measures about **69 × 35 × 24 mm**; OpenSCAD prints the exact size when you render.

**Status: draft, not yet printed.** The T-Display-S3 dimensions come from LilyGO's own 3D model
([dimensions/](https://github.com/Xinyuan-LilyGO/T-Display-S3/tree/main/dimensions)). The MLX90640 hole spacing
and the battery size are typical values, not measured. Measure your parts and set the numbers at the top of
`firebrat_case.scad` before you print.

## Layout

```
 front   ┌──────────── lid: frame over the board's edges (display and buttons open) ──┐
         │  T-Display-S3, display up, on two side rails                               │ USB-C
         │  ─────────────────────────────────────────────────────────────────────────  │ (end)
         │  battery (USB end)        │  MLX90640, sensor facing out the back          │
 back    └──────────────────────────────────────────── sensor window ────────────────┘
```

- The sensor looks out of the back, so the display faces you, like a phone camera.
- The battery and the MLX90640 sit side by side in one layer under the display board. The breakout is turned so
  its short side runs along the case. That keeps the box about 24 mm thick, instead of stacking three layers.
- The lid is a press-fit frame. Its underside holds the board's edges down, and the whole front of the board is
  open, so the BOOT and KEY buttons can be pressed directly.
- The USB-C opening has a recess for the cable's moulded plug. Charging works with the lid on.
- The MLX90640 mounts on four standoffs with M2.5 self-tapping screws (or glue). Its STEMMA QT cable runs to the
  T-Display-S3's I2C connector; both connectors are on the underside, in the gap above the divider.

## Print

```sh
openscad -D 'part="body"' -o firebrat-body.stl firebrat_case.scad
openscad -D 'part="lid"'  -o firebrat-lid.stl  firebrat_case.scad
```

- Print the body open side up and the lid plate down, with no supports: the rails have 45° undersides.
- PLA or PETG, 0.2 mm layers.
- If the lid is loose, lower `fit`. If it is tight, raise it. Tape or a drop of glue also works.
- Print the lid first: it is quick, and it checks the board's fit and the window.

## Things to check on a first print

1. **Battery:** set `batt = [length, width, thickness]`. If it is longer than about 45 mm, the case grows to fit.
2. **MLX90640 holes:** set `mlx_holes`, and `sensor_off` if the sensor isn't in the middle of the board. Set
   `fov_half` to 62 for the 110° version (Adafruit 4469), so the window doesn't crop the image.
3. **The board's thickness below the PCB** (`board_below`), which sets where the USB-C opening sits.
4. **No power switch:** the T-Display-S3 has none, so the battery stays connected. A slide switch in the battery
   lead is the usual fix; a slot for one is a possible next step.
