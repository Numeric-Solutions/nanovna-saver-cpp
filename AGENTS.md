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

## Lessons from review

These rules come from recurring review findings. Apply them on every UI, docs, and persistence change.

- **Dialogs / preview / Cancel:** snapshot committed state when a dialog opens. Preview on the live copy only.
  - Cancel, reopen, Reset, close, and window teardown must restore that snapshot exactly, including after a quick menu edit, a theme/unit/overlay/plot change, or a sweep arriving.
  - A quick edit changes only its named field on the committed copy. Never write a dialog snapshot from a preview.
- **Display:** after every change, re-read labels, swatches, counts, hover text, and lists from the same source the drawing or the device uses.
- **Events:** handle real press/release/double-click, modifiers, lost button-up, and focus. `QTest::mouseDClick` alone is not a click sequence.
  - Rebuild data first, then refresh hover and notify open dialogs. Disconnect signals on teardown.
- **Docs / UI text:** when behavior changes, update `docs/USER_GUIDE.md`, `cpp/README.md`, and tooltips in the same PR.
  - Mark UI names in **bold** and quote status/error messages. Those names must exist in `cpp/src`.
  - Docs must pass `python3 scripts/check_doc_names.py`. CI runs that check and `python3 scripts/test_check_doc_names.py`; run both from the repo root.
  - Put legitimate non-UI terms in `scripts/doc_names_allowlist.txt` with a `#` reason. The name check cannot catch a wrong description of behavior.
  - `Menu → Item` nesting is checked only when that parent is a menu whose children are all string literals in `addMenu` / `addAction`. Separate bold names (`**Grid ▸** **Quit**`) are not nesting-checked. Paths whose parent is not a menu, or whose menu also gets a non-literal or `%1` child, are not verified.
- **Typing:** never reload a field that has focus or is being edited. Validate on commit. Keep arrow and Page keys working while connected.
- **Scenario helpers:** drive every new dialog with `dialog_scenario.hpp` (Cancel, reopen, Reset, quick edit, theme/plot/units/overlay, sweep, window close, OK). Drive every new editable numeric or text field with `typing_scenario.hpp` (one key at a time, interrupt between keys, partial text, Enter/focus-out commit, arrow/Page keys on spin boxes). Snapshot compare must name the differing field. A sequence that does not apply needs a one-line reason in the test.
- **Reference / file spec:** match the Python reference and the format spec. Check golden vectors as described below. Do not edit `cpp/tests/golden/*.json` by hand.
- **Memory / lifetime / threads:** disconnect before destroy. Do not keep raw pointers past the owner's lifetime (see coding conventions).
  - Open and use the serial port on the thread it lives on. `SerialTransport::movePortToThread()` can move it. Hand results to the GUI with queued signals.
  - The sanitizer job, CodeQL C/C++ scan, and clang-tidy baseline catch many lifetime bugs. Still destroy the owner while a control has focus, a menu is open, or a signal is in flight.
  - Run `./scripts/clang_tidy.sh changed` after a Release configure/build, or `./scripts/clang_tidy.sh full` for the backlog report. CI job **Linux Qt 6.12 clang-tidy** fails only on findings in added or changed lines. A changed header is checked only when a compiled translation unit includes it.
- **Review fixes:** after a fix, re-check neighboring paths (chart menu and View menu, typing and refresh, pan and clamp).
- **Save files / settings:** write through `QSaveFile` or a temp file, check every close, and never truncate the destination before the data is validated.
  - Keep settings backward compatible; corrupt values fall back to defaults.
- **Hidden / disabled:** hidden or disabled items must be inactive (no hover, hit test, menu, or shortcut). Call `setToolTipsVisible(true)` on menus that set action tooltips.
- **Tests:** a new test for a bug must fail when the fix is reverted; verify by reverting. Do not depend on sleeps or wall-clock timing.
  - Prefer real key and mouse events over setters. Cover every entry path the user can take, including the View menu and the chart menu.
  - New dialogs and fields are incomplete until the scenario helpers cover them.
  - A `QEXPECT_FAIL` for a known bug must be narrowed to that exact failure and be deterministic.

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
A third Linux job runs the curated clang-tidy baseline from
`.clang-tidy` against `compile_commands.json`. CodeQL scans Python and,
with a manual Qt 6.12 Release build, C/C++.
Reproduce the sanitizer suite locally with `./scripts/build.sh --sanitize`
or, from `cpp/`:

```bash
cmake --preset sanitize -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build --preset sanitize
ctest --preset sanitize
```
