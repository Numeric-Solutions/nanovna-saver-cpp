# NanoVNA-Saver Qt 6 / C++ port

This directory is the **Qt 6.12 / C++20** port of
[NanoVNA-Saver](https://github.com/NanoVNA-Saver/nanovna-saver).

The repository is a public **GPL-3.0-or-later** fork
([Numeric-Solutions/nanovna-saver-cpp](https://github.com/Numeric-Solutions/nanovna-saver-cpp)).
See the root [`../README.md`](../README.md) for the fork overview and
[`../docs/USER_GUIDE.md`](../docs/USER_GUIDE.md) for day-to-day operation.
Original copyright:

- Copyright 2019, 2020 Rune B. Broberg
- Copyright 2020ff NanoVNA-Saver Authors

The existing Python application under `src/NanoVNASaver/` is intentionally
left unchanged so it can be run as a live reference while the C++ port is
built. See [`../AGENTS.md`](../AGENTS.md) for the phased roadmap.

## Layout

```
cpp/
  CMakeLists.txt
  src/                 C++ sources (core, hardware, session, ui, main)
  tests/               QtTest binaries
  tests/golden/        Python-generated JSON reference vectors
  third_party/pocketfft/  vendored PocketFFT (BSD-3-Clause)
  tools/               generate_golden.py and helpers
```

Libraries:

- `nanovna_core` — headless math, SI formatting, Touchstone, SOL/SOLT
  calibration, TDR, analysis, and CSV / Igor exporters (`Qt6::Core`, plus
  optional `HDF5::HDF5` for `.h5xp`)
- `nanovna_hardware` — headless transport, VNA drivers, `ReplayVNA`, and
  async `SweepWorker` (`nanovna_core`, `Qt6::Core`, `Qt6::SerialPort` only)
- `nanovna_chart_math` — headless chart viewport, ticks, markers, hover
  lookup, Smith geometry, series transforms, Igor-style `TraceStyle`,
  frequency-marker style/hit testing, and the embedded 9×5 color-picker
  palettes (`nanovna_core`, `Qt6::Core`, `Qt6::Gui`; no GPU surface)
- `nanovna_session` — headless `VnaController`, sweep/marker/display
  models, and analysis reports (`Qt6::Core`, `nanovna_core`,
  `nanovna_hardware`, `nanovna_chart_math`; no Widgets, no GPU)
- `nanovna_ui` — Qt Widgets + Canvas Painter UI
- `nanovna-saver-cpp` — application executable

### Phase 1 core modules

| Module | Files | Python reference |
| --- | --- | --- |
| RF math | `src/core/RFTools.*` | `RFTools.py` |
| SI parse/format | `src/core/SITools.*`, `Formatting.*` | `SITools.py`, `Formatting.py` |
| Touchstone | `src/core/Touchstone.*` | `Touchstone.py` |
| Calibration | `src/core/Calibration.*` | `Calibration.py` |
| TDR | `src/core/TDR.*` | `Windows/TDR.py` math |
| Analysis | `src/core/Analysis.*` | `AnalyticTools.py` |

TDR uses the vendored header-only PocketFFT library from
[mreineck/pocketfft](https://github.com/mreineck/pocketfft) (`cpp` branch),
licensed BSD-3-Clause. See `third_party/pocketfft/LICENSE.md`. PocketFFT is
GPL-3.0-compatible. Cable-length peak picking follows the Python reference:
`np.argmax` on the complex IFFT (real part, then imaginary part), not
`argmax(|td|)`.

## Requirements

- CMake 3.21 or newer
- A C++20 compiler (GCC 13+, Clang 16+, or MSVC 2022)
- Qt **6.12 or newer** with modules:
  - Widgets
  - SerialPort
  - CanvasPainter
  - Test
  - ShaderTools (Canvas Painter runtime dependency)
- Ninja (recommended)
- Optional: HDF5 C library (`libhdf5-dev` on Debian/Ubuntu) for Igor Pro
  `.h5xp` export. Disable with `-DNANOVNA_ENABLE_IGOR_H5XP=OFF`.

Linux development packages typically needed to compile Qt Widgets and
Canvas Painter:

```bash
sudo apt-get install -y ninja-build pkg-config \
  libgl1-mesa-dev libglu1-mesa-dev libegl1-mesa-dev \
  libxkbcommon-dev libxkbcommon-x11-dev libwayland-dev \
  '^libxcb.*-dev' libx11-xcb-dev libfontconfig1-dev
```

## Build and test (Linux)

Install the optional HDF5 development package if you want `.h5xp` export:

```bash
sudo apt-get install -y libhdf5-dev
```

From the repository root, `scripts/build.sh` configures a Ninja Release
build in `cpp/build`, compiles it, and runs headless CTest. Use `--debug`
for `cpp/build-debug`, `--sanitize` for a Debug AddressSanitizer +
UndefinedBehaviorSanitizer build in `cpp/build-sanitize`, `--clean` to
wipe the selected build directory, `--no-test` to skip CTest, `--run` to
launch the app, and `--qt-prefix` when Qt is not under
`$HOME/Qt/6.12.*/gcc_64`.

```bash
./scripts/build.sh
```

Point CMake at a Qt 6.12+ prefix if it is not on the default search path:

```bash
cmake -S cpp -B cpp/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build cpp/build
QT_QPA_PLATFORM=offscreen ctest --test-dir cpp/build --output-on-failure
```

Sanitizer build (GCC or Clang; leak detection on, UBSan does not recover):

```bash
./scripts/build.sh --sanitize --qt-prefix /path/to/Qt/6.12.1/gcc_64
```

Or with CMake directly / the `sanitize` preset:

```bash
cmake -S cpp -B cpp/build-sanitize -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DNANOVNA_ENABLE_SANITIZERS=ON
cmake --build cpp/build-sanitize
QT_QPA_PLATFORM=offscreen ctest --test-dir cpp/build-sanitize --output-on-failure
```

CMake pins `ASAN_OPTIONS`, `UBSAN_OPTIONS`, and `LSAN_OPTIONS` on every
CTest case when `NANOVNA_ENABLE_SANITIZERS=ON`. Those per-test values are
the source of truth and override inherited environment variables.

```bash
cd cpp
cmake --preset sanitize -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build --preset sanitize
ctest --preset sanitize
```

GitHub Actions runs this sanitizer suite on pushes to `main` and on every
pull request as **Linux Qt 6.12 ASan+UBSan**, alongside the existing
Release job. The same workflow also runs `python3 scripts/check_doc_names.py`
so Markdown bold UI names and quoted messages in `docs/USER_GUIDE.md` and this
README match strings in `cpp/src`. Run that check, and
`python3 scripts/test_check_doc_names.py`, from the repository root.

**Linux Qt 6.12 clang-tidy** reuses the Release Qt 6.12.1 configure, builds
once so moc/autogen headers exist, and runs `clang-tidy-18` with the curated
checks in `.clang-tidy`. `cpp/tests/.clang-tidy` inherits that baseline and
turns off `clang-analyzer-core.CallAndMessage` and
`bugprone-unchecked-optional-access`, which Qt Test `QVERIFY` macros make
noisy. The job fails only on findings in lines added or changed versus the
pull-request base or the previous push. A full-repo report is written to the
job summary and uploaded as `clang-tidy-full-report`; that backlog does not
fail the job. Qt, PocketFFT, and `src/NanoVNASaver/` are outside the header
filter. A changed header is analyzed only when a `compile_commands.json`
translation unit includes it. A changed `.cpp` missing from that database is
reported as a warning.

Local runs need `clang-tidy-18` and a compile database:

```bash
cmake -S cpp -B cpp/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build cpp/build
./scripts/clang_tidy.sh changed
./scripts/clang_tidy.sh full
```

`changed` is the default and diffs the working tree against the merge base
with `origin/main`, including uncommitted and untracked `cpp/src` and
`cpp/tests` sources. `full` prints every finding under `cpp/src` and
`cpp/tests` and exits 0 unless `--fail-on-findings` is set. A nonzero
`clang-tidy` exit fails the run and marks the report `INCOMPLETE`.

CodeQL also runs on pushes to `main`, on pull requests, and on the weekly
schedule. Python keeps the default query suite. C/C++ uses
`security-extended` and a manual Qt 6.12.1 Release build that matches the
Linux CI job, because autobuild cannot find that Qt install. CMake is
configured before CodeQL starts tracing, because `FindHDF5` can stall
under the tracer. The traced compile rebuilds from a clean tree with
ccache disabled and two parallel jobs, so CodeQL sees every translation
unit. Vendored PocketFFT (`cpp/third_party/`) and generated CMake/Qt
files under the build tree are excluded from reported results.

Build without HDF5:

```bash
cmake -S cpp -B cpp/build-noh5 -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DNANOVNA_ENABLE_IGOR_H5XP=OFF
```

Run the desktop application (needs a display; GPU / QRhi charts):

```bash
./cpp/build/nanovna-saver-cpp
```

## Build and test (Windows)

Use a Visual Studio 2022 x64 developer prompt, Qt 6.12.1 `msvc2022_64`,
and Ninja:

```bat
cmake -S cpp -B cpp/build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\msvc2022_64 ^
  -DNANOVNA_ENABLE_IGOR_H5XP=OFF
cmake --build cpp/build --config Release
$env:PATH = "C:\Qt\6.12.1\msvc2022_64\bin;$env:PATH"
ctest --test-dir cpp/build --output-on-failure -C Release
```

GitHub Actions keeps the Qt 6.12.1 Windows job configured, but automatic runs are paused while iterating on Linux. Trigger **C++ CI** with `workflow_dispatch` to run it manually.

## Golden reference vectors

`cpp/tools/generate_golden.py` imports the Python reference from
`src/NanoVNASaver/` and writes JSON into `cpp/tests/golden/`. Importing
that package also loads `serial`, so **pyserial** is required along with
NumPy, SciPy, and PySide6. `pip install -e .` from the repository root
installs the same runtime set declared in `pyproject.toml`. On Linux,
PySide6 needs the system library `libEGL.so.1`.

```bash
python3 -m venv /tmp/nanovna-golden-venv
/tmp/nanovna-golden-venv/bin/pip install -e .
/tmp/nanovna-golden-venv/bin/python cpp/tools/generate_golden.py
```

Do not commit virtualenvs. The QtTest target `test_golden_loader` parses
the committed JSON and checks the schema so `ctest` exercises the files
on every CI run.

Phase 1 adds module tests that compare C++ results with those golden
vectors:

- `test_rftools` ↔ `rftools_golden.json`
- `test_sitools` ↔ `sitools_golden.json`
- `test_touchstone` ↔ `touchstone_golden.json`
- `test_calibration` ↔ `calibration_golden.json`
- `test_tdr` ↔ `tdr_golden.json`
- `test_analysis` ↔ `analysis_golden.json`

Typical numeric tolerances are `1e-12` absolute / relative for RF,
Touchstone, and calibration, and about `1e-8` to `1e-10` for TDR FFT
and window coefficients. Formatting comparisons are exact strings.

## Phase 2 hardware layer

`nanovna_hardware` is a headless library. It does not link Widgets, Gui,
or Canvas Painter.

| Module | Files | Role |
| --- | --- | --- |
| Transport | `src/hardware/Transport.h`, `SerialTransport.*`, `MockTransport.*` | `ITransport` plus `QSerialPort` 8N1 backend and a deterministic mock |
| Discovery | `src/hardware/DeviceDiscovery.*` | USB VID/PID enumeration matching `Hardware.py` |
| Drivers | `NanoVNA.*`, `NanoVNA_V2.*`, `LiteVNA64.*`, `VnaFactory.*` | V1 ASCII, V2 binary, LiteVNA 64/67, VNA6000 |
| Replay | `src/hardware/ReplayVNA.*` | Touchstone or synthetic sweeps for offline UI and CI |
| Sweep | `SweepSettings.*`, `SweepWorker.*` | Segmented async sweeps with Freeze / Pause |

Supported bench instruments:

1. NanoVNA / NanoVNA-H / NanoVNA-H4 — V1 ASCII (`ch>` prompt, `scan` / scan-mask)
2. NanoVNA V2 — V2 register protocol, 64-bit Hz. Auto-detect currently uses
   S-A-A-2 limits (3–4.4 GHz). **NanoRFE VNA6000 (6 GHz)** is selectable via
   the **Model** dropdown in Serial port control (**Auto-detect** is the
   default) and uses the `NanoVNA_VNA6000` 50 kHz–6 GHz profile.
3. LiteVNA 64 / 67 — V2 protocol, 50 kHz–6.3 GHz, average register `0x40`

Frequencies are `int64_t` hertz. Protocol number parsing uses
`std::from_chars` and never depends on `QLocale`.

`SweepWorker` is a `QObject` intended to live on a dedicated `QThread`.
Open `SerialTransport` on that same worker thread so `QSerialPort` affinity
matches the sweep loop. `requestStop()`, `setPaused()`, and `setFrozen()`
are thread-safe direct methods and must not be queued behind `startSweep()`.
`setPaused(true)` holds the sweep loop without closing the VNA.
`setFrozen(true)` keeps acquiring but suppresses `sweepUpdated`.
`requestStop()` cancels cleanly, including a stop issued before start.

Phase 2 CTest suites (MockTransport / ReplayVNA, no USB hardware):

- `test_vna_v1` — ASCII framing, H4 features, detection, errors
- `test_vna_v2` — register bytes, FIFO decode, LiteVNA/VNA6000 detect and driver overrides
- `test_sweep_worker` — QThread sweeps, stitching, Mean / Trimmed Mean /
  Median combining, calibration, Freeze / Pause / Resume, cancellation

## Phase 3 GPU charts

Chart math lives under `src/ui/charts/` in `nanovna_chart_math` so CTest can
exercise transforms without creating a `QCanvasPainterWidget`. GPU widgets
subclass Qt 6.12 `QCanvasPainterWidget` and paint with `QCanvasPainter`.

| Module | Files | Role |
| --- | --- | --- |
| Theme / viewport | `ChartTheme.*`, `ChartViewport.*` | Dark/light palettes, data↔pixel maps, pan/zoom |
| Ticks / markers | `AxisTicks.*`, `MarkerModel.*`, `HoverReadout.*` | 1-2-5 ticks, marker lookup/delta, nearest-point hover |
| Smith math | `SmithGridMath.*` | `r`/`x`/`g`/`b` circles, unit-circle clipping, Γ↔pixel |
| Series | `ChartData.*` | LogMag, SWR, phase, group delay, TDR unit transforms |
| Widgets | `ChartWidget.*`, `FrequencyChart.*`, `SmithChart.*`, … | GPU charts with crosshair, markers, reference traces |

The main toolbar buttons are **Open**, **Save**, **Calibration**,
**Analysis**, and **Display**. Freeze / Pause, chart-type switching,
**X Units** / **Y Units**, and Reset zoom live on the sweep panel, chart
context menus, and **View** menu.

Phase 3 CTest suites (headless, no GPU widget):

- `test_chart_math` — viewport, ticks, hover, markers, series transforms,
  unwrapped group delay, TDR open impedance, unit-toggle reset, and wheel zoom
- `test_smith_geometry` — Smith circles, clipping, negative `x`/`b` arcs,
  Γ↔pixel, hit testing

## Phase 4 desktop application

Phase 4 turns the port into a usable desktop VNA. `VnaController` lives in
the headless `nanovna_session` library so CTest can exercise connect,
sweep, Freeze/Pause, calibration, Touchstone, and shutdown without a GPU.

The main window provides:

- Serial panel: Rescan, `ReplayVNA (Demo)` plus discovered ports, Connect /
  Disconnect, optional Replay Touchstone load, device model / firmware /
  frequency limits, **Points/Seg** and bandwidth
- Sweep panel: Start / Stop / Center / Span with 64-bit SI sync and
  case-strict prefixes (only `k`, `M`, `G`, `m`; every other prefix letter
  rejected), segments,
  live **Total** `N pts`, Single / Continuous / Averaged modes, across-sweep
  **Mean** / **Trimmed Mean** / **Median** combining, Sweep / Stop,
  oscilloscope-style Freeze / Pause (hidden in **Single** mode), and a
  progress bar
- Marker panel: M1–M4+ enable, add/remove, frequency entry, Min S11 /
  Max S21 / Min SWR snap, live RF readout, and `Δ = M2 − M1`
- Calibration, analysis, and display dialogs plus File / View menus for
  Touchstone open/save, reference traces, screenshots, chart layout, and
  Dark / Light theme (`QSettings`)

`SerialTransport` and `VNA` are opened, used, and closed only on the
dedicated worker `QThread`. `requestStop()`, `setPaused()`, and
`setFrozen()` are called directly. Disconnect and application shutdown
stop the sweep, join the worker thread, and destroy the hardware objects
on that thread.

Phase 4 CTest suites (headless, `ReplayVNA`, no GPU widget):

- `test_vna_controller` — Replay connect, single and continuous sweep,
  Freeze / Pause / Resume, calibration capture / apply / clear, reference
  set / clear, Touchstone round-trip, disconnect, Connecting… duplicate
  suppression, and destruction while sweeping
- `test_ui_models` — Start/Stop ↔ Center/Span 64-bit sync, marker peak
  search, delta-marker formatting, layout/settings serialization, sweep
  settings persistence, and recent-files round-trip

## Phase 5 Windows, exports, and UX polish

Phase 5 adds a Windows Qt 6.12 CI job, first-class exporters, and
oscilloscope-style desktop polish.

Headless exporters live in `src/core/Export.*` and write through
`QSaveFile` or a temporary file plus atomic replace. Numbers use
`std::to_chars` and never depend on `QLocale`.

| Format | Notes |
| --- | --- |
| CSV `.csv` | `Frequency_Hz,S11_Re,S11_Im,S11_dB,S11_Phase_deg,S11_VSWR,S11_R_Ohm,S11_X_Ohm`, plus S21 columns when 2-port data is present |
| Igor Pro text `.itx` | `IGOR` header, `WAVES/D` and complex `WAVES/C/D`, `X SetScale` units, `X Note` sweep metadata |
| Igor Pro HDF5 `.h5xp` | Optional; `/Packed Data` waves with `IGORWaveType`, `IGORComplexWave`, interleaved complex `float64` layout |
| Chart grid PNG `.png` | Snapshot of the current chart grid |

`isIgorH5xpSupported()` reports whether HDF5 support was compiled in.

Keyboard shortcuts:

- `F5` — Single Sweep
- `Esc` — Stop
- `Ctrl+0` — Reset All Zooms
- `Ctrl+O` — Open Touchstone
- `Ctrl+S` — Save Touchstone
- `Ctrl+E` — Export CSV
- `Space` — Freeze / Pause in **Continuous** or **Averaged** mode, unless
  focus is in a `QLineEdit`, `QSpinBox`, `QComboBox`, or button. Hidden
  and inactive in **Single** mode.
- `H` — Cycle persistent hover mode (`Off` → `Hover` → `Hover + Crosshairs`)
- Hold `C` — Momentary hover readout without crosshairs
- Hold `X` — Momentary hover readout with crosshairs
- `Alt+Left` / `Alt+Right` — Step the active marker by 1% of the sweep span
- `Alt+Up` / `Alt+Down` — Step the active marker by 5% of the sweep span
- `Alt+Shift+Arrows` — Step every enabled marker
- Chart-focused `Arrows` / `Shift+Arrows` — Same marker steps while a chart
  has keyboard focus. Plain `Left` / `Right` still move the cursor in a
  marker frequency field.

Sweep settings (`start`, `stop`, `segments`, `points`, `mode`, `avgCount`,
`truncCount`, `combineMode`) and up to eight recent `.s1p` / `.s2p` files
persist in `QSettings`. Missing or invalid `combineMode` falls back to
**Mean**. Legacy files that stored a usable **Truncates** count without
`combineMode` load as **Trimmed Mean**; if Truncates cannot drop outliers
(`averages < 3` or `truncates >= averages`), the load stays on **Mean**.
File → Recent Files includes Clear Recent. Serial connect
shows **Connecting…** and ignores duplicate Connect clicks. Help → About
shows the C++20 / Qt 6.12 Numeric Solutions fork identity, key UI
highlights, GPL-3.0-or-later license, upstream NanoVNA-Saver attribution,
Qt runtime version, PocketFFT BSD-3-Clause attribution, HDF5 export
status, and clickable links to the GitHub repository and the
[User Guide](../docs/USER_GUIDE.md). Help → User Guide opens
`https://github.com/Numeric-Solutions/nanovna-saver-cpp/blob/main/docs/USER_GUIDE.md`.

Phase 5 CTest suite:

- `test_export` — CSV / ITX / optional H5XP content, locale independence,
  NaN/Inf, empty-sweep errors, and non-truncating saves

## UI polish

Cartesian charts draw a rotated Y-axis unit label in the left margin.
Save dialogs append `.s1p`, `.s2p`, `.cal`, `.csv`, `.itx`, `.h5xp`, or
`.png` when the chosen path has no matching suffix. Chart panes expose
**Plot Type ▸** and Smith charts expose **Grid ▸** **Impedance**,
**Admittance**, and **Both**. Interactive controls carry one-line tooltips.

- `test_ui_polish` — file-extension helper, Smith grid modes, plot-type
  switching with `QSettings` sync, and tooltip presence
- `test_smith_geometry` also covers Smith grid-mode layer flags
- `test_hover_markers` — hover/crosshair menus, momentary `C`/`X`/`H`,
  `QSettings` persistence, and marker arrow shortcuts
- `test_axis_settings` — minor ticks, JMP 3-zone hit-testing, and axis drag math
- `test_axis_dialog` — Axis Settings dialog lifecycle, double-click axis tabs,
  persistence, and popped-out chart access
- `test_dialog_trace_style` — Trace Style Cancel, reopen, Reset, Hide
  quick-edit, sweep during a live preview, OK, and Apply scenario helpers
- `test_dialog_axis_settings` — Axis Settings Cancel, reopen, Reset, range
  interactions, mixed range-edit and drag/zoom Cancel, focused-field wheel
  then another-axis edit, bit-exact unedited X and Right Y drag restore, two-pane mixed
  edits, theme/plot/units/overlay/sweep interrupts, reopen after a later
  sweep or after OK, layout rebuild while the dialog is open, re-edit after
  that rebuild, selected-chart changes that reload range fields, same-pane
  Auto Range greyed-field refresh, edited Auto Range axes that follow
  the live chart after a sweep or style change, window close, OK, and
  Apply scenario helpers
- `test_dialog_marker_style` — Marker Style Cancel, reopen, Reset, trace
  quick-edits, theme/plot/sweep interrupts, color-picker Cancel/Esc/X,
  Color ▸ Other…, window close, OK, and Apply scenario helpers
- `test_typing_scenarios` — key-at-a-time typing helper coverage for sweep,
  marker, serial, Trace Style, Marker Style, Axis Settings, and Calibration
  fields, with SweepUpdate / MarkerModelRefresh / ConnectRefresh interrupts.
  Marker frequency fields keep unsaved typing across a marker refresh, and
  `Alt+Arrows` leave that unsaved text alone and do not scroll the left
  panel. Frequency fields and frequency axes accept only `k`, `M`, `G`,
  and `m`. Y axes still accept milli and micro, and reject uppercase `K`.
  Distance axes keep metres (`5 m`) and millimetres (`5 mm`), and still
  accept `K` as kilo. A trailing `5E` is rejected on commit on frequency,
  distance, Y, and Right Y axes; `1e3` and `1E-3` stay valid on Y.
  Frequency-axis `5mm` and `5MM` show that `mm` is not a frequency unit.
  A rejected **OK** or **Apply** keeps **Axis Settings…** open with the
  field restored and shows the reason, switching to that axis tab when needed.
  Frequency-axis limits may be 0 Hz, negative, or sub-hertz.
  **Bandwidth** keeps a later committed or focused value when a
  reply for an earlier request arrives, and follows the device when the
  latest request finishes, including a confirmation, clamp, or rejection
- `test_dialog_calibration` — Calibration Save .cal Cancel, successful
  save of the typed parameters, failed write, declined overwrite,
  incomplete standards, refused Apply during a Continuous sweep, refused
  Apply while the sweep is still stopping, Apply that stops the sweep
  inside applyCalibration and installs the typed parameters, Reset of the -34.2 ps short delay
  and the 0 ps open delay, `.cal` load of files that do not store
  those delays, empty-directory checks that include hidden files
  and directories, Close without Apply, reopen of unapplied typed text,
  Reset as a committed clear, sweepFinished while a parameter field is
  focused, window close without Apply, theme and plot changes while
  unapplied typed text is showing, and Return or keypad Enter in every
  parameter field without capturing a standard or running Apply
- `test_dialog_display_settings` — Display settings Cancel from View and
  the toolbar, Esc, title-bar close, OK of grid/theme/chart combos,
  and a sweep while the modal is open
- `test_dialog_analysis_about` — Sweep analysis Close, reopen, sweep
  without Run, Run analysis, theme and plot changes, and window close;
  About Close, reopen, and window close
- `test_help_about` — Help → About rich text and links, Help → User Guide
  action wiring, and URL open without spawning a browser
- `test_menu_tooltips` — menu action tooltips on the menu bar and chart
  context menus, including a real right-click, plus calibration save
  failure and retry reporting
- `test_marker_style` — marker color/shape/size sanitizing, visible hit
  testing, SessionSettings round-trip, Match line color persistence, and
  Dark↔Light theme sync
- `test_marker_drag` — marker hover/drag, trace transfer, rubber-band zoom,
  Ctrl-pan, Marker Style dialog preview/cancel, and decimal Size entry
- `test_match_line_color` — Match line color dialog preview/cancel, marker
  color following Primary / Im / overlay / Smith S21, and hiding unused
  Reference traces until a reference sweep is loaded
- `test_dual_y_units` — dual-Y wheel/box zoom and Ctrl-pan, Right Y Axis
  Settings sync, and **X Units** / **Y Units** context-menu actions
- `test_sweep_panel` — **Points/Seg** and **Total** `N pts` updates,
  combining-mode odd-count snapping, settings restore, Freeze / Pause
  visibility, and stopping a running Continuous sweep when switching to
  **Single**
- `test_build_script_syntax` / `test_build_script_help` — `scripts/build.sh`
  parses and prints usage

Hover readout snaps to the nearest trace point when the cursor is within
28 px of the trace, draws a highlight dot, and pins the values in the
top-left of the plot. Crosshairs are 1 px hairlines. View and chart
context menus expose **Show Hover Readout** and **Show Crosshairs**.

## User Guide

Operator documentation, including menus, shortcuts, calibration, charts,
overlays, and export, lives in [`../docs/USER_GUIDE.md`](../docs/USER_GUIDE.md).

## License

GPL-3.0-or-later. See [`../licenses/LICENSE.txt`](../licenses/LICENSE.txt).
