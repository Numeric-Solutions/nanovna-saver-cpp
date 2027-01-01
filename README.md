# NanoVNA Saver (C++20 / Qt 6.12)

**Numeric Solutions** fork of
[NanoVNA-Saver/nanovna-saver](https://github.com/NanoVNA-Saver/nanovna-saver):
a native **C++20 / Qt 6.12** desktop rewrite with GPU-accelerated
`QCanvasPainterWidget` charts.

- Repository: [Numeric-Solutions/nanovna-saver-cpp](https://github.com/Numeric-Solutions/nanovna-saver-cpp)
- License: **GPL-3.0-or-later** ([`licenses/LICENSE.txt`](licenses/LICENSE.txt))
- User Guide: **[docs/USER_GUIDE.md](docs/USER_GUIDE.md)**
- C++ build notes: [`cpp/README.md`](cpp/README.md)

Copyright remains with Rune B. Broberg (2019, 2020) and the NanoVNA-Saver
Authors (2020ff). New C++ work in this fork is likewise GPL-3.0-or-later.

The original Python application under [`src/NanoVNASaver/`](src/NanoVNASaver/)
is left **untouched**. It remains the live numerical reference used to
generate golden vectors in [`cpp/tests/golden/`](cpp/tests/golden/). See
[`AGENTS.md`](AGENTS.md) for the porting roadmap.

## What's Different from Upstream Python NanoVNA-Saver

| Area | This C++ fork |
| --- | --- |
| Runtime | Native C++20 / Qt 6.12 desktop application. No Python, NumPy, SciPy, or PySide6 runtime is required to run the GUI. |
| Charts | GPU-accelerated Qt Canvas Painter (`QCanvasPainterWidget` / QRhi). |
| Hardware | NanoVNA / NanoVNA-H / NanoVNA-H4 (V1 ASCII), NanoVNA-V2 (V2 binary; auto-detect currently uses S-A-A-2 limits of 3–4.4 GHz), LiteVNA 64 / LiteVNA 67 (binary), plus **ReplayVNA** offline mode. **NanoRFE VNA6000 (6 GHz)** is selectable via the **Model** dropdown in Serial port control (**Auto-detect** is the default). **LibreVNA is out of scope.** |
| Python reference | Upstream Python sources stay under `src/NanoVNASaver/` as the golden numerical reference. |
| Plotting & UI (PRs #10–#14) | See the list below. |

Plotting and UI upgrades in this fork:

- 90° rotated, centered Y-axis unit labels on Cartesian charts
- Thin optional hover readout and crosshairs with 28 px trace snapping.
  Persistent modes cycle with `H`; hold `C` for momentary hover; hold `X`
  for momentary hover + crosshairs
- Marker arrow-key stepping: 1% of the sweep span (`Left` / `Right`) and
  5% (`Up` / `Down`). `Alt+Arrows` work globally, except while a marker
  frequency field has unsaved typing, in which case they also leave the
  left panel scroll position alone; chart-focused arrows work
  while a chart has keyboard focus; `Shift` steps every enabled marker
- Right-click **Plot Type** switcher on every chart
- Smith Chart 3-way grid (**Impedance**, **Admittance**, **Both**) and
  optional **Overlay S21**
- Pop-out chart windows (**Pop Out Chart** / **Dock Back to Main Window**)
- Igor-style two-pane **Trace Style…** dialog with an embedded 45-swatch
  color picker (**Classic Material**, **GNOME HIG**, **Scientific**,
  **Lab / Oscilloscope**), Point markers, Hide trace, and a dedicated
  3rd-trace slot for Real / Imag overlays
- Igor-style **Axis Settings…** dialog (horizontal/vertical gridlines, X/Y
  minor ticks, axis font size, per-chart Auto/Manual range). Double-click
  any Cartesian axis to configure it. SAS JMP-style 3-zone axis hover/drag:
  lower/upper third stretch and middle third pan pull the data with the
  cursor; chart viewports may use negative axis limits
- Signal overlays sharing the frequency X-axis, an independent Right Y-axis
  (JMP 3-zone drag and an Axis Settings tab), and dual-color
  **S11 Real / Imag** and **S21 Real / Imag** plots
- Auto-appended export file extensions, plus Igor Pro `.itx` and Igor Pro 9+
  HDF5 `.h5xp` export alongside Touchstone (`.s1p` / `.s2p`), CSV, and PNG

## Build & Test

Linux is the primary development target. You need CMake 3.21+, a C++20
compiler (GCC 13+, Clang 16+, or MSVC 2022), Ninja, and **Qt 6.12+** with
Widgets, SerialPort, CanvasPainter, Test, and ShaderTools.

Optional: `libhdf5-dev` for Igor Pro `.h5xp` export
(`-DNANOVNA_ENABLE_IGOR_H5XP=OFF` disables it).

### Linux

```bash
sudo apt-get install -y cmake g++ ninja-build pkg-config libhdf5-dev \
  libgl1-mesa-dev libglu1-mesa-dev libegl1-mesa-dev \
  libxkbcommon-dev libxkbcommon-x11-dev libwayland-dev \
  '^libxcb.*-dev' libx11-xcb-dev libfontconfig1-dev
# Clang is also supported: install clang instead of, or in addition to, g++.

./scripts/build.sh
# Debug build: ./scripts/build.sh --debug
# Skip tests:  ./scripts/build.sh --no-test
# Launch app:  ./scripts/build.sh --run
```

`scripts/build.sh` finds the repository root from any working directory,
detects Qt 6.12 (`--qt-prefix`, `$QT_PREFIX` / `$CMAKE_PREFIX_PATH`, then
`$HOME/Qt/6.12.*/gcc_64`), and runs CMake, Ninja, and headless CTest.

Manual configure:

```bash
cmake -S cpp -B cpp/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build cpp/build
QT_QPA_PLATFORM=offscreen ctest --test-dir cpp/build --output-on-failure
./cpp/build/nanovna-saver-cpp
```

### Windows (MSVC)

Use a Visual Studio 2022 x64 developer prompt and Qt 6.12.1 `msvc2022_64`:

```bat
cmake -S cpp -B cpp/build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\msvc2022_64 ^
  -DNANOVNA_ENABLE_IGOR_H5XP=OFF
cmake --build cpp/build --config Release
set PATH=C:\Qt\6.12.1\msvc2022_64\bin;%PATH%
ctest --test-dir cpp/build --output-on-failure -C Release
```

Full compiler, Qt module, golden-vector, and CTest notes live in
[`cpp/README.md`](cpp/README.md). Day-to-day operation is in the
**[User Guide](docs/USER_GUIDE.md)**.

## License

GPL-3.0-or-later. See [`licenses/LICENSE.txt`](licenses/LICENSE.txt).
TDR uses PocketFFT (BSD-3-Clause). Optional `.h5xp` export uses the HDF5 C
library.
