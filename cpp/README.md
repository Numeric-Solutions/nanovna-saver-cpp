# NanoVNA-Saver Qt 6 / C++ port

This directory is the **Qt 6.12 / C++20** port of
[NanoVNA-Saver](https://github.com/NanoVNA-Saver/nanovna-saver).

The repository is a public **GPL-3.0-or-later** fork
(`Numeric-Solutions/nanovna-saver-cpp`). Original copyright:

- Copyright 2019, 2020 Rune B. Broberg
- Copyright 2020ff NanoVNA-Saver Authors

The existing Python application under `src/NanoVNASaver/` is intentionally
left unchanged so it can be run as a live reference while the C++ port is
built. See [`../AGENTS.md`](../AGENTS.md) for the phased roadmap.

## Layout

```
cpp/
  CMakeLists.txt
  src/                 C++ sources (core, ui, main)
  tests/               QtTest binaries
  tests/golden/        Python-generated JSON reference vectors
  third_party/pocketfft/  vendored PocketFFT (BSD-3-Clause)
  tools/               generate_golden.py and helpers
```

Libraries:

- `nanovna_core` — headless math, SI formatting, Touchstone, SOL/SOLT
  calibration, TDR, and analysis (`Qt6::Core` only)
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

Linux development packages typically needed to compile Qt Widgets and
Canvas Painter:

```bash
sudo apt-get install -y ninja-build pkg-config \
  libgl1-mesa-dev libglu1-mesa-dev libegl1-mesa-dev \
  libxkbcommon-dev libxkbcommon-x11-dev libwayland-dev \
  '^libxcb.*-dev' libx11-xcb-dev libfontconfig1-dev
```

## Build and test (Linux)

Point CMake at a Qt 6.12+ prefix if it is not on the default search path:

```bash
cmake -S cpp -B cpp/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build cpp/build
QT_QPA_PLATFORM=offscreen ctest --test-dir cpp/build --output-on-failure
```

Run the placeholder window (needs a display or offscreen platform):

```bash
./cpp/build/nanovna-saver-cpp
```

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

## License

GPL-3.0-or-later. See [`../licenses/LICENSE.txt`](../licenses/LICENSE.txt).
