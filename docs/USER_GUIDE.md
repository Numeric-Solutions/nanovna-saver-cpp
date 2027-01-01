# NanoVNA Saver C++ User Guide

This guide describes the **C++20 / Qt 6.12** desktop application in
[Numeric-Solutions/nanovna-saver-cpp](https://github.com/Numeric-Solutions/nanovna-saver-cpp).
Menu names, shortcuts, and dialog labels below match the current UI source.

- Project overview and build: [`../README.md`](../README.md)
- C++ build details: [`../cpp/README.md`](../cpp/README.md)
- Upstream Python project: [NanoVNA-Saver/nanovna-saver](https://github.com/NanoVNA-Saver/nanovna-saver)

The Python tree under `src/NanoVNASaver/` is the numerical reference and is
not the application documented here.

## Getting started

### Connect a VNA

1. Plug in the instrument and click **Rescan** in **Serial port control**.
2. Choose a discovered port, or choose **ReplayVNA (Demo)** for offline use.
3. Leave **Model** on **Auto-detect**, or pick the matching driver. Choose
   **NanoRFE VNA6000 (6 GHz)** to enable the full 50 kHz–6 GHz range on
   VNA6000 hardware.
4. Click **Connect**. The button shows **Connecting…** and ignores a second
   click until the attempt finishes. When connected it becomes **Disconnect**.
   **Port** and **Model** stay disabled while connecting or connected.

Supported families:

| Family | Protocol |
| --- | --- |
| NanoVNA / NanoVNA-H / NanoVNA-H4 | V1 ASCII |
| NanoVNA-V2 | V2 binary. Auto-detect currently uses S-A-A-2 limits (3–4.4 GHz). |
| NanoRFE VNA6000 | V2 binary, 50 kHz–6 GHz. Select **NanoRFE VNA6000 (6 GHz)** in **Model**. |
| LiteVNA 64 / LiteVNA 67 | LiteVNA binary (50 kHz–6.3 GHz) |

**Auto-detect** is the default and works for most VNAs. Upstream auto-detect
still treats a V2 indicate reply as S-A-A-2, so a VNA6000 needs the explicit
**Model** selection for 6 GHz sweeps. **LibreVNA is not supported.** After
connect, the panel shows the device name, firmware, frequency limits,
point count, and IF bandwidth.

**Points/Seg** defaults to 11–4096 (initial value 101). This is the number
of points requested from the VNA for each hardware sweep segment. One
segment is faster and avoids PLL re-settling when the VNA supports the
desired point count in a single sweep. After connect, the maximum rises
to the device's highest valid point count, up to 25601 on LiteVNA.
**Bandwidth** (Hz) applies while connected. Unsaved typing is kept while the
field has focus. After `Tab`, `Return`, or focus-out, a reply for an earlier
bandwidth request does not rewrite the field. The field follows the device
when the latest request finishes, including a confirmation, a clamp, or a
rejection that leaves a different value. If the field still has focus and
its value changed after that commit, the typed or stepped value stays.

### Open a Touchstone file or ReplayVNA

- **File → Open sweep…** (`Ctrl+O`) loads a `.s1p` or `.s2p` file as the
  live sweep. If a sweep is running, it is stopped first so the loaded
  file is not overwritten by the cancelled measurement.
- **File → Open reference…** loads a Touchstone file as the reference trace.
- **File → Recent Files** lists up to eight recent Touchstone paths.
  **Clear Recent** empties the list.
- **Load Replay Touchstone…** loads a file into ReplayVNA. If ReplayVNA is
  not already connected, this also connects it.
- **File → Quit** closes the application.

ReplayVNA is the offline / demo backend. It can replay a Touchstone file or
run a synthetic sweep without USB hardware.

### Sweeps

**Sweep control** fields:

- **Start** / **Stop** / **Center** / **Span** — SI frequencies such as
  `3.6 MHz`. The only accepted prefixes are `k` (kilo), `M` (mega), `G`
  (giga), and `m` (milli). Unlike the Python NanoVNA-Saver, lowercase `m`
  means milli, not mega. Uppercase `K` is rejected; use `k` for kilo.
  Lowercase `g` is rejected; use `G` for giga. Every other prefix letter,
  including `T`, `P`, `E`, `u`, `n`, and `p`, is rejected. A non-zero
  value below 1 Hz, including `0.7`, is rejected. Editing Start/Stop
  updates Center/Span and vice versa.
- **Segments** — 1–64 stitched segments for more than one device page of
  points.
- **Total** — live `N pts` readout of **Points/Seg × Segments**.
  It updates immediately when **Points/Seg** or **Segments** changes,
  including model/preset changes and `QSettings` restore. After connect,
  **Points/Seg** and **Total** use the device's nearest valid point count.
- **Mode** — **Single**, **Continuous**, or **Averaged**.
- **Averages** — combining-mode dropdown plus sample-count spin box.
  **Mean** (default) is the complex mean of `Re` and `Im` across sweeps
  at each frequency (1–64). **Trimmed Mean** drops the samples furthest
  from the average, then takes the mean; it needs at least 3 sweeps.
  **Median** is the component-wise median of `Re` and `Im` and rejects
  single-sweep spikes without losing frequency resolution. In **Median**
  mode the sample-count spin box allows odd values from 3 to 63. Switching
  to **Median**, stepping, or committing an even count snaps to a valid
  odd count in that range.
- **Truncates** — shown for **Trimmed Mean**. Discard this many values
  furthest from the average at each frequency.

Buttons and shortcuts:

| Control | Action |
| --- | --- |
| **Sweep** | Start a sweep in the selected mode |
| **Stop** / **Sweep → Stop** / `Esc` | Stop the current sweep |
| `F5` or **Sweep → Single Sweep** | Force a single sweep |
| **Freeze / Pause** / `Space` | Pause acquisition and display updates. Shown in **Continuous** and **Averaged** modes, and hidden in **Single** mode. Switching to **Single** stops an active running sweep and clears paused or frozen state. `Space` works unless focus is in a line edit, spin box, combo box, or button. The button reads **Resume** while frozen. |

A progress bar tracks the sweep. Sweep settings persist in `QSettings`.

## Calibration

Open **Calibration → Calibration…** or the toolbar **Calibration** button.

Capture or load each standard:

- **Capture Short** / **Open** / **Load** / **Isolation** / **Through** /
  **Thru reflect** — store a completed sweep. While a sweep is running,
  Capture reports “Stop the sweep first, or wait for a Single or Averaged
  sweep to finish”. Capture during **Continuous** is refused so a mid-pass
  standard swap cannot store the previous pass. If Stop has already been
  pressed and the sweep is still stopping, Capture reports “The sweep is
  still stopping. Try again when it finishes.” Stopping a **Single** or
  **Averaged** sweep before it finishes leaves a partial measurement;
  capture then reports that a completed sweep is required and does not
  store the standard.
  After a stopped or failed sweep, the previous complete sweep is no
  longer available for capture, save, export, or reference. A
  **Continuous** sweep is complete after at least one full pass: save,
  export, and reference then use that last full-pass snapshot, even
  while the next pass is still running. Stopping **Continuous** mid-pass
  keeps the last full pass. A **Continuous** run that ends in a device
  error is not complete.
- **Load file** — load a Touchstone file as that standard

1-port SOL uses Short, Open, and Load. 2-port SOLT also uses Isolation,
Through, and Thru reflect.

**Standard parameters** default to ideal Short / Open / Load. Uncheck
**Ideal short**, **Ideal open**, or **Ideal load** to use the L/C/R
coefficients. Delays are in picoseconds. The default short delay is
-34.2 ps:

- Short delay, Open delay, Load delay, Through delay

Pressing Return in a standard-parameter field finishes editing that field
and does not run **Capture Short** or **Apply**.

Then:

- **Apply** — compute and apply calibration. While a sweep is running,
  Apply reports “Stop the sweep first” and leaves the working calibration
  and the applied calibration unchanged. The typed standard parameters
  stay in the dialog, so **Apply** after **Stop** uses those values.
  After Stop, while the sweep is still stopping, Apply reports “The
  sweep is still stopping. Try again when it finishes.”
- **Reset** — clear captured standards and calibration, and restore all
  standard parameters, including the default short delay of -34.2 ps
  and the default open delay of 0 ps. While a sweep is
  running, Reset reports “Stop the sweep first”. After Stop, while the
  sweep is still stopping, Reset reports “The sweep is still stopping.
  Try again when it finishes.” That keeps the status bar and saved data
  from disagreeing about whether calibration is applied.
- **Save .cal** / **Load .cal** — calibration files; `.cal` is appended
  whenever the filename does not already end in `.cal`. A successful
  **Save .cal** updates the working calibration with the typed standard
  parameters; press **Apply** to correct sweeps. **Cancel** and a
  failed save leave the calibration unchanged. A failed save shows an
  error and leaves the existing file unchanged. Saving needs write access
  to the folder, because the file is written through a temporary file; a
  `.cal` in a read-only folder cannot be overwritten. The `.cal` file
  stores the measured standards. Loading keeps the current L/C/R values,
  delays, and ideal flags.
  While a sweep is running, Load reports “Stop the sweep first”. After
  Stop, while the sweep is still stopping, Load reports “The sweep is
  still stopping. Try again when it finishes.”

The status bar shows **1-port SOL** or **2-port SOLT** after a successful
apply.

## Charts and layouts

The default window is a **2×2** grid: Smith, S11 LogMag, SWR, and TDR, with
the Dark theme.

Change layout from **View**:

- **Layout 1×1**, **Layout 1×2**, **Layout 2×1**, **Layout 2×2**
- **Display settings…** — chart layout, Dark/Light theme, and plot type for
  Chart 1–4
- Toolbar **Display** opens the same dialog

Right-click empty plot space, an axis, or any point farther than about
9 px from a visible trace for **Plot Type**:

- **Smith**
- **S11 LogMag**
- **S21 LogMag**
- **S11 SWR**
- **S11 Phase**
- **S21 Phase**
- **S11 Group Delay**
- **S21 Group Delay**
- **TDR**
- **S11 Real / Imag**
- **S21 Real / Imag**

The same context menu also has **Reset zoom**, **X Units ▸** and
**Y Units ▸** when that chart has alternate units, **Show Hover Readout**,
**Show Crosshairs**, **Trace Style…**, **Marker Style…**, and
**Pop Out Chart** (or **Dock Back to Main Window** when the pane is
already floating). If one trace on that chart is hidden,
the menu adds **Show &lt;Trace&gt;** next to **Trace Style…**. If two or
more traces are hidden, it adds **Show Hidden Traces** with each hidden
trace and **Show All Hidden Traces**. These items restore visibility
immediately and store the change.

Right-click directly on a visible trace to open the Igor-style trace menu
for that curve. The title shows the trace name, for example `S11 LogMag`,
`S11 Real (Left Y)`, `S11 Phase (Right Y)`, `Reference`, or `S21`.
**Modify &lt;Trace&gt;…** opens **Trace Style…** with that trace selected.
**Hide &lt;Trace&gt;** hides it immediately and stores the change.
Right-click empty plot space or an axis to show a hidden trace again
from the same chart menu.
**Move to Opposite Axis** appears for a Cartesian overlay and switches
that overlay between Left Y and Right Y on that chart pane.

The trace menu also has:

- **Mode** — **Lines between points**, **Dots**, **Markers**, or
  **Lines and markers**
- **Line Style** — **Solid**, **Dashed**, **Dotted** (available when the
  mode draws lines)
- **Line Size** — `0.5`–`6.0 px` (available when the mode draws lines)
- **Markers** — **Open Circle**, **Filled Circle**, **Square**,
  **Triangle**, **Cross**, **Diamond** (available for **Markers** and
  **Lines and markers**)
- **Marker Size** — `0.5`–`12.0 px` (available for **Dots**, **Markers**,
  and **Lines and markers**)
- **Color** — nested 9×5 flyouts for **Classic Material**, **GNOME HIG**,
  **Scientific (Colorblind-Safe)**, and **Lab / Oscilloscope**, plus
  **Other…** for the full color picker. Swatch clicks in **Other…**
  preview the trace color live; **Cancel** restores the original color
  without storing the color, and **OK** stores the new color.

A swatch click, hide, or other trace-style quick change applies on every
chart, including pop-outs, and is stored in `QSettings`. **Move to
Opposite Axis** changes only the pane whose overlay was clicked. If
**Trace Style…** is already open, its editors stay in sync and **Cancel**
still reverts only the unconfirmed dialog edits.

Chart-specific items:

| Chart | Extra context-menu items |
| --- | --- |
| Smith | **Grid ▸** **Impedance**, **Admittance**, **Both**; **Overlay S21** |
| S11 / S21 LogMag | **Y Units ▸** **dB**, **Linear (\|S\|)** |
| S11 / S21 Phase | **Unwrap phase**, **Y Units ▸** **Degrees (°)**, **Radians (rad)** |
| S11 / S21 Group Delay | **Y Units ▸** **Seconds (s)**, **Nanoseconds (ns)**, **Picoseconds (ps)** |
| SWR | **SWR refs 1.5 / 2.0 / 3.0** |
| TDR | **X Units ▸** **Meters (m)**, **Feet (ft)**, **Nanoseconds (ns)**; **Y Units ▸** **Impedance (Ω)**, **Reflection (Γ)** |

SWR, Real / Imag, and Smith charts omit **X Units ▸** and **Y Units ▸**.
Choosing a unit updates the axis labels, auto-range, hover readout, and
an open **Axis Settings…** dialog.

Cartesian charts draw a 90° rotated Y-axis unit label, centered in the left
margin. Frequency charts use **Frequency** on the X-axis.

**S11 Real / Imag** and **S21 Real / Imag** draw Re and Im as two traces on
the left Y-axis (legend **Re** and **Im**).

### Pop-out charts

**Pop Out Chart** opens that pane in a floating window titled
`<chart> — NanoVNA Saver`. The grid slot shows that the chart is open in a
floating window and a **Dock Back** button. Closing the floating window
docks the chart back. **Dock Back to Main Window** on the chart menu does
the same.

Main-window shortcuts (`F5`, `Esc`, `Space`, `Ctrl+0`, `Ctrl+O` / `Ctrl+S` /
`Ctrl+E`) apply when the main window is focused. Chart-local shortcuts
(`H`, hold `C` / `X`, chart arrow keys, and `Alt+Arrows`) also work inside
a focused pop-out chart window.

## Signal overlays and Right Y-axis

Frequency charts (LogMag, SWR, Phase, Group Delay, Real / Imag) add:

**Overlay Signal**

- **None**
- **S11 LogMag**
- **S21 LogMag**
- **S11 SWR**
- **S11 Phase**
- **S21 Phase**
- **S11 Group Delay**
- **S21 Group Delay**
- **S11 Real (Γ)**
- **S11 Imag (Γ)**
- **S21 Real (Γ)**
- **S21 Imag (Γ)**

**Overlay Axis**

- **Auto (Match Units)** — left Y-axis when the overlay unit matches the
  primary trace, otherwise the Right Y-axis
- **Left Y-Axis**
- **Right Y-Axis**

The overlay shares the frequency X-axis. When the Right Y-axis is active,
the legend marks traces with **(L)** or **(R)**. Smith and TDR charts do
not offer frequency overlays. Smith uses **Overlay S21** instead.

Overlay choices persist per pane in `QSettings`.

## Interactive navigation, hover, and crosshairs

| Gesture | Result |
| --- | --- |
| Hover a visible frequency marker | Highlight the marker and show an open-hand cursor |
| Drag a visible frequency marker | Move that marker's frequency live on every chart and in the Markers panel |
| Drag a marker toward another visible trace | Attach the marker to the nearest trace (Re/Im, overlay, or Smith S11/S21) |
| Drag with the left button on empty plot area | Rubber-band zoom to the selected box. On a dual-Y chart this also zooms Right Y to the same top and bottom of the box |
| `Ctrl` + drag on the plot | Pan, including below 0 Hz. On a dual-Y chart both Left Y and Right Y pan by the same vertical pixel delta |
| `Esc` during a rubber-band drag | Cancel the zoom box |
| Mouse wheel | Zoom around the cursor. On a dual-Y chart both Left Y and Right Y zoom around the cursor's vertical position |
| Double-click the plot | Reset that chart's zoom |
| **View → Reset All Zooms** / `Ctrl+0` | Reset every chart, including Right Y auto-range |
| Chart **Reset zoom** | Reset that chart, including Right Y auto-range |

A rubber-band zoom box needs at least 6 px in both directions. A plain
click that moves less than 6 px does not zoom. Marker dragging
ignores disabled markers and markers whose attached trace is hidden. If a
marker is attached to a secondary or third trace that is not drawn on a
given pane, that pane draws the marker on the primary trace, or hides it
when the primary trace is also hidden.

On Cartesian charts, hover the X-axis, left Y-axis, or Right Y-axis to get
SAS JMP-style 3-zone cursors. Each zone pulls the **data** with the cursor:

- **Lower third** (left on X, bottom on Y) — stretch that end, keeping the
  opposite end fixed. Dragging right on the left third of X decreases
  `xMin`; dragging up on the bottom third of Y decreases `yMin`.
- **Middle third** — pan the axis so the data follows the cursor
- **Upper third** (right on X, top on Y) — stretch that end, keeping the
  opposite end fixed. Dragging left on the right third of X increases
  `xMax`; dragging down on the top third of Y increases `yMax`.

Chart viewports may pan, stretch, zoom, or accept typed limits below 0 Hz
so a near-DC spike can sit clear of the Y-axis. Hardware sweep Start/Stop
remain clamped to the instrument's valid frequency range. Auto-scale pads
Cartesian X and Y by 5% of the data span; wrapped Phase stays `[-180, 180]`
/ `[-π, π]` and SWR keeps its `1.0` floor and `1..3` reference lines.

Double-click an axis to open **Axis Settings…** on the matching tab
(**X-Axis**, **Y-Axis**, or **Right Y-Axis**).

### Hover readout and crosshairs

By default both **Show Hover Readout** and **Show Crosshairs** are on.
The readout snaps to the nearest trace point within 28 px, draws a
highlight, and pins values at the top-left of the plot. Crosshairs are
1 px hairlines. The bar above the chart grid repeats the live readout.

| Key | Action |
| --- | --- |
| `H` | Cycle persistent mode: Off → Hover → Hover + Crosshairs |
| Hold `C` | Momentary hover readout without crosshairs |
| Hold `X` | Momentary hover readout with crosshairs |

`C` / `X` / `H` are ignored while typing in a text field, while a combo box
or menu has focus, or while Ctrl / Alt / Meta is held. **View** and the
chart context menu keep the same two checkable items.

## Markers and keyboard shortcuts

The **Markers** panel starts with **M1** at 10 MHz and **M2** at 20 MHz.
**Add** inserts a marker at the last marker frequency. **Remove** deletes
the last marker. **Marker Style…** opens the marker appearance dialog.
Each row has an enable checkbox, a frequency field, and a live RF readout.
Marker frequencies use the same case-strict prefixes as **Sweep control**:
`k` kilo, `M` mega, `G` giga, `m` milli. Uppercase `K`, lowercase `g`,
and every other prefix letter are rejected. A rejected marker frequency
shows the reason in red under the marker rows and restores the previous
frequency. Removing that marker clears the reason.
While a marker frequency field has focus and unsaved typing, a marker
refresh or sweep update leaves that half-typed value alone. Unfocused or
unmodified marker frequency fields still follow the marker. After `Tab`,
`Return`, or focus-out, the field shows the committed frequency.
**Min S11**, **Max S21**, and **Min SWR** snap the first marker.
**Δ = M2 − M1** shows the delta when both markers exist and are enabled.
Click a marker row to make it the active marker (highlighted). Drag a
visible marker on a chart to move its frequency; drag it toward another
visible trace to change which trace it follows.

### Shortcut reference

Main-window shortcuts apply when the main window is focused. Chart-local
shortcuts also work inside a focused pop-out chart window.

| Shortcut | Scope | Action |
| --- | --- | --- |
| `F5` | Main window | Single Sweep |
| `Esc` | Main window | Stop |
| `Ctrl+0` | Main window | Reset All Zooms |
| `Ctrl+O` | Main window | Open sweep (Touchstone) |
| `Ctrl+S` | Main window | Save Touchstone |
| `Ctrl+E` | Main window | Export CSV |
| `Space` | Main window | Freeze / Pause in **Continuous** or **Averaged** mode, unless focus is in a line edit, spin box, combo box, or button |
| `H` | Main window or focused pop-out chart | Cycle persistent hover mode |
| Hold `C` | Main window or focused pop-out chart | Momentary hover readout |
| Hold `X` | Main window or focused pop-out chart | Momentary hover + crosshairs |
| `Alt+Left` / `Alt+Right` | Main window or focused pop-out chart | Step the active marker by 1% of the sweep span |
| `Alt+Up` / `Alt+Down` | Main window or focused pop-out chart | Step the active marker by 5% of the sweep span |
| `Alt+Shift+Arrows` | Main window or focused pop-out chart | Step every enabled marker by the same 1% / 5% |
| Chart-focused `Left` / `Right` | Focused chart, including a pop-out | Step the active marker by 1% |
| Chart-focused `Up` / `Down` | Focused chart, including a pop-out | Step the active marker by 5% |
| Chart-focused `Shift+Arrows` | Focused chart, including a pop-out | Step every enabled marker |

Plain `Left` / `Right` still move the cursor in a marker frequency field.
`Alt+Arrows` are ignored while that field has unsaved typing, and those
keys do not scroll the left panel; they still step the marker when the
field is focused but unmodified.
Chart-focused arrows apply only while a chart has keyboard focus.

## Styling and configuration

### Trace Style…

Open **View → Trace Style…** or **Trace Style…** on a chart. The dialog uses
an Igor-style two-pane layout: a **Traces** list on the left and live
**Properties** on the right.

**View → Trace Style…** lists the style slots that are currently in use:

- **Primary Trace**
- **Secondary / Overlay Trace**
- **3rd Trace (Overlay on Re/Im)**
- **Reference Trace** — listed only while a reference sweep is loaded
  (**File → Open reference…** or **Set current sweep as reference**)

A chart context menu lists the traces actually drawn on that pane, for
example `S11 Real (Left Y)`, `S11 Imag (Left Y)`, `S11 Phase (Right Y)`,
and `Reference` on an S11 Real / Imag plot with a Right-Y overlay.
`Reference` appears in **Trace Style…** and in **Show Hidden Traces** /
**Show Reference** only while a reference sweep is loaded. Clearing the
reference hides those entries again. The saved Reference Trace style is
kept in `QSettings` so a later reference load restores the preferred
color and line settings. If **Trace Style…** is already open when a
reference sweep is loaded or cleared, the left trace list updates
immediately and **Cancel** still restores the styles from when the
dialog opened.

Each selected trace edits color, **Hide trace**, **Connected**, line width
(`0.5`–`6.0 px`), line style (**Solid**, **Dashed**, **Dotted**, **None**),
point marker (**None**, **Point**, **Open Circle**, **Filled Circle**,
**Square**, **Triangle**, **Cross**, **Diamond**), marker size
(`0.5`–`12.0 px`), marker color, and **Match line color**. Saved
**Circle** values still load as **Open Circle**.

Clicking a color swatch opens the color picker: a **Palette** dropdown
(**Classic Material**, **GNOME HIG**, **Scientific (Colorblind-Safe)**,
**Lab / Oscilloscope**), a 9×5 grid of 45 swatches, an **Original** | **New**
side-by-side comparison swatch with the original and new hex readouts, and
**Custom…**. Click the left **Original** half to jump back to the color
from when the picker opened. Swatch and **Custom…** picks preview live on
the plot; **Cancel** restores the original color. The selected swatch uses
a two-tone border so it stays visible on both Dark and Light dialog
backgrounds. The last palette you choose is remembered. Defaults use the
Numeric Solutions muted palette and follow the Dark / Light theme.

**Apply**, **OK**, **Cancel**, and **Reset to Defaults** behave as labeled.
Confirmed styles persist in `QSettings`. Hidden traces are omitted from
drawing, hover snapping, and frequency-marker hit testing.

### Marker Style…

Open **View → Marker Style…**, **Marker Style…** on a chart, or
**Marker Style…** in the Markers panel. The dialog uses the same
Igor-style two-pane layout as Trace Style: **M1**, **M2**, … on the left
with color swatches, and **Color**, **Match line color**, **Shape**, and
**Size** on the right.

Shapes are **Triangle** (default), **Inverted Triangle**, **Circle**,
**Square**, **Diamond**, and **Cross**. Size accepts decimals from
`4.0` to `18.0 px` (default `8.0 px`). Color uses the same picker, including
the **Palette** dropdown and **Original** / **New** comparison swatch. Default
colors follow the Dark / Light theme until a marker color is customized.
**Match line color** is off by default so existing per-marker colors stay
unchanged. When it is checked, the Color swatch is disabled and the marker
uses the visible color of the trace it is currently drawn on (`Primary`,
`Secondary` / `Im` / overlay, or the 3rd overlay). Dragging that marker
onto another trace, changing the trace color, or switching Dark / Light
theme updates the marker color immediately. Unchecking **Match line
color** restores the marker's own Color swatch.

Edits preview live. **Apply**, **OK**, **Cancel**, and **Reset to
Defaults** work as labeled. Closing the main window during an unconfirmed
preview reverts the markers. Confirmed styles persist in `QSettings`.

### Axis Settings…

Open **View → Axis Settings…**, **Axis Settings…** on a Cartesian chart, or
double-click an axis.

- **Chart** combo selects which Cartesian pane to edit
- **X-Axis** / **Y-Axis** / **Right Y-Axis** — **Auto Range**, Minimum,
  Maximum. X also has **Show Vertical Gridlines** and **Show X Minor Ticks**.
  Y also has **Show Horizontal Gridlines** and **Show Y Minor Ticks**.
  The Right Y-Axis tab is enabled only when that axis is active
- **Style / Ticks** — **Minor ticks per major** (1–9, default 4) and
  **Axis font size** (7–18 pt, default 10 pt)

Minimum / Maximum accept decimals and SI prefixes. Frequency axes accept
only `k` kilo, `M` mega, `G` giga, and `m` milli, so `5m` and `5 m` are
both 0.005 Hz and `5M` is 5 MHz. Uppercase `K`, lowercase `g`, and every
other prefix letter, including `u`, `n`, `p`, `T`, `P`, and `E`, are
rejected on a frequency axis. `5E` stays unfinished while typing, and
focus-out, **Apply**, or **OK** rejects it on frequency, distance, Y, and
Right Y axes. `1E6` and `1e6` are 1 MHz. `1e3` and `1E-3` stay valid on Y axes.
`5mm` and `5MM` are not millimetres on a frequency axis; the tab shows
that `mm` is not a frequency unit and to use `m` for milli or `M` for
mega. Unlike the Python
NanoVNA-Saver, lowercase `m` means milli. Frequency-axis limits may be 0 Hz,
negative, or below 1 Hz. Distance axes keep metres (`5 m` with a space),
millimetres (`5 mm`), and the other SI prefixes used today, including
uppercase `K` as kilo. `5m` on a distance axis is 0.005. Y axes keep milli, micro, and
the other SI prefixes used today, for example `5 ms` of group delay.
Uppercase `K` is rejected on Y axes; use lowercase `k` for kilo. A
rejected prefix is shown on that axis tab. A valid edit on the other
axis still applies.
**Apply**, **OK**,
**Cancel**, and **Reset to Defaults** work as labeled. If **OK**, Enter, or
**Apply** rejects a Minimum / Maximum value, **Axis Settings…** stays open,
restores that field, and shows the reason; press **OK** again to close. If
that axis has no prefix message, the tab shows "Enter valid numbers with Minimum below Maximum".
If another tab is selected, **OK** or **Apply** switches to the rejected axis tab.
**Cancel** reverts
only the axes and style you changed in the dialog. A drag, zoom, or
auto/manual change on an axis you did not edit stays in place. If you change
an axis in the dialog and then drag, zoom, or reset it on the chart,
**Cancel** keeps the chart's range. Reopening **Axis Settings…** shows the
current chart limits. Changing the layout, from **View** or **Display settings…**,
rebuilds the charts and returns every axis to auto range, including manual
ranges and unapplied range edits. A plot-type change in **Display settings…**
rebuilds every pane and resets every axis to auto range. A chart **Plot Type**
menu rebuilds that pane and resets its axes to auto range. A theme change does
not reset axis ranges. If **Axis Settings…**
is open, **Cancel** returns to those rebuilt ranges, even if you edit an axis
again afterwards. When no Cartesian chart is visible, for example **Layout 1×1**
showing only **Smith**, the **Chart** list is empty and the range tabs and
**Auto Range** controls stay disabled until a Cartesian chart returns. If
the selected **Chart** changes because a layout or plot-type change rebuilds
the panes, Minimum / Maximum and **Auto Range** reload from the newly
selected chart. While **Auto Range** is on, a sweep or other
same-pane refresh, including a gridline or other style change, updates
that axis's greyed Minimum / Maximum to the chart's current limits,
even if the axis was edited earlier in the dialog. Unticking
**Auto Range** starts from those current chart limits. **Cancel**
still restores the range the axis had when the dialog opened. Axes
with **Auto Range** off keep their manual limits, including values
typed in the dialog and not yet applied. Axis
*style* (gridlines, ticks, font) persists; per-chart ranges are live view
state.

### Themes, display, and persistence

- **View → Dark theme** / **Light theme**
- **Display settings…** for layout, theme, and per-pane plot type
- `QSettings` stores window geometry, layout, theme, hover flags, trace
  styles, marker styles, axis style, pane overlays, sweep settings, and
  recent files

## Analysis tools and data export

**Analysis → Sweep analysis…** (toolbar **Analysis**) runs:

- **Peak Search**
- **Band Pass**
- **Band Stop**
- **Low Pass**
- **High Pass**
- **VSWR**
- **Resonance**
- **Cable Loss**

**Run analysis** writes a text report. Band Pass, Low Pass, and High Pass
use the first marker. Band Stop finds the S21 peak automatically.

### Files and export

Save dialogs append the matching suffix when it is missing: `.s1p`, `.s2p`,
`.cal`, `.csv`, `.itx`, `.h5xp`, `.png`. If appending the suffix would
overwrite an existing file, the application asks first.

| Menu | Format |
| --- | --- |
| **File → Save Touchstone…** (`Ctrl+S`) | `.s1p` if the completed sweep has no S21, otherwise `.s2p`. Requires a completed sweep. During **Continuous**, this saves the last full pass. |
| **File → Save .s1p…** / **Save .s2p…** | Touchstone 1-port or 2-port. Saved `.s2p` files write measured S11 and S21 and zeroed S12 / S22. Requires a completed sweep. During **Continuous**, this saves the last full pass. |
| **File → Export → CSV (.csv)…** (`Ctrl+E`) | CSV. Requires a completed sweep. During **Continuous**, this exports the last full pass. |
| **File → Export → Igor Pro Text (.itx)…** | Igor Pro text waves. Requires a completed sweep. During **Continuous**, this exports the last full pass. |
| **File → Export → Igor Pro HDF5 (.h5xp)…** | Igor Pro 9+ packed HDF5; disabled when HDF5 was not compiled in. Requires a completed sweep. During **Continuous**, this exports the last full pass. |
| **File → Export → Chart Grid PNG (.png)…** | PNG of the current chart grid. Popped-out panes appear as their grid placeholders. |
| **File → Save screenshot…** | Same chart-grid PNG export |

CSV columns for a 1-port sweep:

`Frequency_Hz,S11_Re,S11_Im,S11_dB,S11_Phase_deg,S11_VSWR,S11_R_Ohm,S11_X_Ohm`

S21 columns are added when 2-port data is present.

**File → Set current sweep as reference** and **Clear reference** control
the reference traces drawn with the Reference Trace style. Setting the
reference requires a completed sweep. During **Continuous**, the
reference is the last full pass. **Reference**
appears in **Trace Style…** and hidden-trace menus only while a reference
sweep is loaded.

## Help

- **Help → User Guide** opens this document on GitHub.
- **Help → About** shows the application name, version, license, upstream
  attribution, and links to the repository and this guide.
