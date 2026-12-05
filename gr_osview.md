# Context: Modifying `xosview` to Mimic IRIX `gr_osview`

## Goal
Modify `xosview` to mimic SGI IRIX's `gr_osview` for use in the **piRIX** desktop environment (`/home/ray/Developer/pirix`, an emulation of SGI's IRIX Interactive Desktop on Linux using `emwm`).

- **Reference screenshot:** `/home/ray/Developer/xosview/gr_osview_ref.webp` (classic SGI IRIX `gr_osview` on medium gray canvas, italic bold labels directly above full-width 1px black-bordered bars, space-separated colored lowercase legend words, bright primary IRIS GL palette, optional right-hand `lim`/`max`/`sum` numeric readout boxes).

---

## Repositories & Development Environment

- **Upstream `xosview` repo:** `https://github.com/hills/xosview.git` (active classic `xosview`, v1.25+, commit `22506a7`).
- **Local `xosview` clone:** `/home/ray/Developer/xosview` (sibling to `/home/ray/Developer/pirix` and `/home/ray/Developer/emwm`).
  - Already compiled once to `/home/ray/Developer/xosview/xosview`.
- **Local `pirix` repo:** `/home/ray/Developer/pirix` (remote `https://github.com/rhaleblian/pirix.git`, branch `emwm`).
- **Distrobox container:** All build/dev work should run inside `distrobox enter pirix` (Debian GNU/Linux 13 `trixie`; has `g++`, `make`, `xwd`, `import`, `convert`).
- **Testing / viewing:** Runs inside a `Xephyr` X11 session started via `~/.local/bin/launch-pirix`.

---

## Current `piRIX` `xosview` Setup

Currently `pirix` approximates `gr_osview` purely through X resources in `/home/ray/Developer/pirix/etc/Xresources` (lines 89–121), visible in the bottom-right of `/home/ray/Developer/pirix/doc/screenshot/screenshot2.png`:

```xresources
! gr_osview
!
                     xosview*title: gr_osview
                  xosview*geometry: 300x400-10-10
                      xosview*font: -adobe-helvetica-bold-o-normal--10-*
                xosview*background: gray70
                xosview*foreground: gray10
           xosview*meterLabelColor: gray30
                xosview*usedlabels: False
            xosview*usedLabelColor: gray50
! LOAD
                      xosview*load: False
! CPU
                  xosview*cpuDecay: False
                  xosview*cpuGraph: False
               xosview*cpuPriority: 10
              xosview*cpuFreeColor: gray50
! MEM
              xosview*memFreeColor: gray50
! DISK
             xosview*diskIdleColor: gray50
! SWAP
             xosview*swapFreeColor: gray50
! PAGE
             xosview*pageIdleColor: gray50
! NET
             xosview*netBackground: gray50
! WLAN
                  xosview*wireless: false
! BTRY
                   xosview*battery: false
            xosview*btryBackground: gray40
```

In `screenshot2.png`, this renders `CPU0`–`CPU3`, `MEM`, `DISK`, `SWAP`, `PAGE`, `NET` as flat 1px-bordered horizontal bars on a `gray70` background with `USR/SYS/WIO/IDLE`-style slash captions above each bar.

---

## `xosview` Codebase Notes (Already Inspected)

- **`Makefile`**: Builds `xosview` with `-lX11 -lXpm -lm` (`PLATFORM ?= linux`). Generates `defaultstring.cc` from `Xdefaults` using `defresources.awk`.
- **`xosview.cc`**:
  - Manages X11 event loop (`ConfigureNotify`, `Expose`, `KeyPress`, `VisibilityNotify`, `UnmapNotify`), meter list (`MeterMaker`), margins/spacing (`horizontalMargin`, `verticalMargin`, `verticalSpacing`), and layout (`figureSize()`, `findx()`, `findy()`, `resize()`).
  - `resize()` lays out meters in a single vertical stack with equal height `newheight` and uniform `xoff_` / `yoff_`.
- **`xwin.h` / `xwin.cc`**:
  - Thin Xlib wrapper: `drawLine`, `drawRectangle`, `drawFilledRectangle` (note: adds `+1` to `width` and `height`), `drawString`, `copyArea`, `allocColor`, `setForeground`, `setBackground`, `setFont`, `stipples_`.
  - Uses a single `XFontStruct *font_` loaded via `XLoadQueryFont`.
- **`meter.cc`**:
  - Base `Meter` class holding `x_`, `y_`, `width_`, `height_`, `title_`, `legend_`, `textcolor_`, and `scaleValue()`. Note `resize()` masks `width_ &= ~1`.
- **`fieldmeter.cc`**:
  - `draw()` draws a flat 1px box (`drawRectangle(x_ - 1, y_ - 1, width_ + 2, height_ + 2)`), left-aligned `title_`, slash-delimited colored `legend_` above the bar (`drawlegend()`), optional numeric `used_` label (`drawused()`), and proportional filled rectangles (`drawfields()`).
- **`Xdefaults`**: Default X resources for all meters, colors, decay/graph modes, and spacing.

### Files Still to Inspect in Next Session
- `xosview.h`, `meter.h`, `fieldmeter.h`
- `fieldmeterdecay.{h,cc}`, `fieldmetergraph.{h,cc}`
- `Xrm.{h,cc}`, `Xrmcommandline.h`
- `linux/MeterMaker.cc` and `linux/{cpu,mem,disk,swap,page,net}meter.{h,cc}`

---

## Open Design Questions (To Align on Before Editing)

Before implementing changes, confirm which IRIX `gr_osview` characteristics to prioritize (and whether there is a specific reference screenshot/version of IRIX `gr_osview` to match):

1. **Meter chrome & layout:** Replace `xosview`'s flat 1px box + `USR/SYS/WIO/IDLE` slash text with `gr_osview`-style recessed/beveled SGI/Motif panels, title placement, colored swatch legends, and optional scale tick marks / axis labels (`0..100%` or dynamic max).
2. **Peak / limit indicators & graph modes:** Add `gr_osview`'s sliding peak/high-water marker (`maxcolor`) and threshold/limit ticks (`limcolor`), and decide on bar vs. scrolling stripchart modes.
3. **Color palette & theming:** Whether to ship an authentic SGI `gr_osview` palette and chrome behind a toggleable resource/flag (e.g., `xosview*grosview: True` / `-grosview`) or make it the default in this fork alongside updates to `pirix/etc/Xresources`.
4. **Configuration & interaction:** Keep X resources + CLI flags only, or also support `~/.grosview` config files and/or a right-click popup menu.
