# Printing and assembly

The cabinet is 116 x 92 x 48 mm; with legs and antennas the TV is about 175 mm
tall. The model is [simpsons-tv.scad](simpsons-tv.scad).

![Perspective](preview/perspective.png)
![Rear](preview/rear.png)

## Parts

All files in [stl](stl) are already oriented for printing.

| File | Qty | Colour | Notes |
| --- | --- | --- | --- |
| `coupon.stl` | 1 | any | Fit test: the left edge of the cabinet |
| `body.stl` | 1 | purple | Front face on the bed |
| `back.stl` | 1 | purple | Outer face on the bed |
| `screen_frame.stl` | 1 | dark blue | Rear face on the bed |
| `antenna_box.stl` | 1 | dark blue | Box with the dome |
| `antenna_left.stl`, `antenna_right.stl` | 1 each | dark blue | Flat on the bed; 100% infill |
| `antenna_balls.stl` | 1 | dark blue | Both balls |
| `legs.stl` | 1 | dark blue | All four legs |
| `knob.stl` | **2** | light blue | Face on the bed |
| `grille.stl` | 1 | light blue | |
| `box_window.stl` | 1 | light blue | Display of the antenna box |
| `box_buttons.stl` | 1 | light blue | Both buttons |

Suggested settings: 0.4 mm nozzle, 0.16 to 0.2 mm layers, 3 perimeters, 15%
infill, no supports.

## Fit test

Keep the board in its stock shell (86 x 86 mm), with the back cover. Print
`coupon.stl` and hold the board's port side inside it, glass towards the printed
front and **ports on the left** as seen from the front: microSD low, USB-C high.
Check that:

- a USB-C cable seats fully;
- the microSD card goes in and out (the scoop is there for your fingernail);
- the small hole lines up with the battery button.

If not, change `board`, `board_t`, `usb_up`, `button_up`, `tf_up` or
`port_depth` at the top of the `.scad` file and export again.

## Assembly

1. Glue the knobs and grille into the front, and the window and buttons into the
   antenna box.
2. Glue the four legs under the cabinet, and the box into its seat on top.
3. Plug the antennas into the dome and push a ball onto each tip; add a drop of
   glue.
4. Lay the TV face down. From behind, lower `screen_frame` about 7 mm towards
   the knob side of the front opening, so it passes the two screw bosses, then
   slide it under them and push it into the opening.
5. Put the board in the same way, **ports towards the port holes**: lower it
   about 7 mm towards the knob side, then slide it against the wall with the
   holes.
6. Put the speaker in the ring on the back cover (a little glue or foam tape
   holds it) and plug it into the board's **speaker** socket (P7), not the
   battery socket (P6), which looks the same.
7. Stick a bit of 0.2 mm foam tape on the four pegs, close the back cover (its
   two fingers go beside the board, on the knob side) and drive in the four
   screws.

The screws cut their own thread: tighten only until snug. If one will not start,
run a 2.6 mm drill about 10 mm into the boss hole.

## Customising

- `window` and `screen_offset`: size and position of the visible picture. If the
  picture is off-centre behind the frame, adjust `screen_offset`.
- `speaker_d`: diameter of your speaker.
- `fit`, `play`: clearances, if parts are tight or loose on your printer.

## Exporting

With [OpenSCAD](https://openscad.org/downloads.html) (a recent development
snapshot), from this folder:

```powershell
python export.py "C:\path\to\openscad.com"
```

This rebuilds every STL and the preview images.
