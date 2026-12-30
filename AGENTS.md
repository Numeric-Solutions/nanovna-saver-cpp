# NanoVNA-Saver C++ / Qt 6 port

This repository is a **GPL-3.0-or-later** fork of
[NanoVNA-Saver/nanovna-saver](https://github.com/NanoVNA-Saver/nanovna-saver).
The Python application under `src/NanoVNASaver/` remains the live reference
implementation. The Qt 6 / C++20 port lives under `cpp/`.

Copyright remains with Rune B. Broberg (2019, 2020) and the NanoVNA-Saver
Authors (2020ff). New C++ work in this fork is likewise GPL-3.0-or-later.

## Ground rules

- Keep `src/NanoVNASaver/` **untouched** so the Python GUI can be run as a
  live reference and so golden vectors can be regenerated.
- Put all new C++ code under `cpp/` (`cpp/CMakeLists.txt`, `cpp/src/`,
  `cpp/tests/`, `cpp/tests/golden/`, `cpp/tools/`).
- Preserve `GPL-3.0-or-later` licensing and attribution to upstream
  NanoVNA-Saver on every new source file.
- Verify C++ math against Python golden vectors in `cpp/tests/golden/`
  before treating a Phase 1+ algorithm as complete.
- Linux is the primary development target. Phase 5 adds a first-class
  Windows Qt 6.12 / MSVC CI build.

## Tech stack and conventions

| Item | Choice |
| --- | --- |
| Language | C++20 |
| Build | CMake 3.21+, Ninja preferred |
| UI / platform | Qt 6.12+ (`Widgets`, `SerialPort`, `CanvasPainter`, `Test`) |
| Chart engine | `QCanvasPainterWidget` (GPU / QRhi), not QPainter charts |
| FFT | PocketFFT (header-only, vendored under `cpp/third_party/pocketfft/`, BSD-3-Clause) for TDR, matching NumPy IFFT behaviour |
| License | GPL-3.0-or-later |
| Layout | `nanovna_core` + `nanovna_hardware` (headless) + `nanovna_chart_math` + `nanovna_session` (headless) + `nanovna_ui` + `nanovna-saver-cpp` |
| HDF5 | Optional C library for Igor Pro 9+ `.h5xp` export (`NANOVNA_ENABLE_IGOR_H5XP`) |

### Priority bench VNAs

Phase 2 hardware support targets these instruments first:

1. **NanoVNA-H4** — V1 ASCII protocol
2. **NanoRFE VNA6000 / NanoVNA V3** — V2 binary protocol
3. **SEESII LiteVNA 67** — LiteVNA 6.3 GHz binary protocol

**LibreVNA 2.0 is excluded** from this port.

### Coding conventions

- C++20, RAII, no owning raw pointers.
- Headless math, Touchstone, and calibration belong in `nanovna_core`.
  Serial framing, device drivers, and sweep orchestration belong in
  `nanovna_hardware`. Both libraries stay free of Widgets/Gui so unit
  tests can run without a GPU.
- UI code belongs in `nanovna_ui` and may link `Qt6::Widgets` and
  `Qt6::CanvasPainter`.
- Prefer explicit SI units in names (`freq_hz`, `delay_s`).
- JSON golden files encode non-finite floats as `"Infinity"`,
  `"-Infinity"`, and `"NaN"`.
- Do not modify Python sources to make golden generation easier; import
  `src/NanoVNASaver` from `cpp/tools/generate_golden.py`.

## Phased roadmap

Straight port first: match the Python reference, then polish.

### Phase 0 — Skeleton and golden tests (this change)

- Repo docs (`AGENTS.md`, `cpp/README.md`)
- CMake + Qt 6.12 C++20 skeleton with library / executable / QtTest split
- Minimal compiling `QCanvasPainterWidget` smoke subclass
- Python golden-vector generator and committed JSON under `cpp/tests/golden/`
- Linux GitHub Actions CI (Qt 6.12.1, CMake, `ctest`)

### Phase 1 — Core RF math, Touchstone, SOLT, TDR

- Port `RFTools`, `SITools` / `Formatting`, Touchstone 1.1 RI/MA/DB
- 1-port SOL and 2-port SOLT calibration (`Calibration.py`)
- TDR windowing + PocketFFT IFFT, distance axis, step response
- Headless analysis helpers from `AnalyticTools.py`
- All of the above checked against `cpp/tests/golden/`
- `nanovna_core` stays headless and links only `Qt6::Core`

### Phase 2 — Hardware layer and async sweep

- `QtSerialPort` device layer for the priority VNAs
- Async `SweepWorker` with Freeze / Pause
- Replay and mock VNA backends for tests without hardware

### Phase 3 — GPU chart engine and core charts

- Headless chart math in `nanovna_chart_math` (`Qt6::Core` + `Qt6::Gui`)
- `QCanvasPainterWidget` chart engine
- Core charts: Smith, log-mag, phase, VSWR, S11/S21, TDR

### Phase 4 — Main window, dialogs, remaining analysis

- Main window, markers, calibration / TDR / files / display dialogs
- Remaining charts and `Analysis/` tools

### Phase 5 — Windows build and export polish

- First-class Windows Qt 6.12 / MSVC CI and portability
- Headless CSV, Igor Pro `.itx`, and optional HDF5 `.h5xp` exporters
- Chart-grid PNG export, recent files, sweep-settings persistence
- Oscilloscope-style UX polish: shortcuts, Connecting… state, About dialog

## Golden vectors

Regenerate from the repository root. The generator imports
`src/NanoVNASaver`, whose package `__init__` pulls in the GUI stack, so the
environment needs Python 3.10+, NumPy, SciPy, PySide6, and **pyserial**.
The simplest match is `pip install -e .` from this repo's `pyproject.toml`
(plus a venv). On Linux, PySide6 also needs the system library
`libEGL.so.1`.

```bash
python3 -m venv /tmp/nanovna-golden-venv
/tmp/nanovna-golden-venv/bin/pip install -e .
/tmp/nanovna-golden-venv/bin/python cpp/tools/generate_golden.py
```

The generator imports the untouched Python modules and writes deterministic
JSON into `cpp/tests/golden/`. Phase 1 C++ tests must load those files and
compare numerical results within documented tolerances.

## Build (C++ port)

See [`cpp/README.md`](cpp/README.md). Linux CI builds Release and, in a
separate job, Debug with ASan + UBSan (`-DNANOVNA_ENABLE_SANITIZERS=ON`).
CodeQL scans Python and, with a manual Qt 6.12 Release build, C/C++.
Reproduce the sanitizer suite locally with `./scripts/build.sh --sanitize`
or, from `cpp/`:

```bash
cmake --preset sanitize -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build --preset sanitize
ctest --preset sanitize
```
