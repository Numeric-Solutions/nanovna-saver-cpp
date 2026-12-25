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
  tools/               generate_golden.py and helpers
```

Libraries:

- `nanovna_core` — headless math, calibration, Touchstone, serial logic
- `nanovna_ui` — Qt Widgets + Canvas Painter UI
- `nanovna-saver-cpp` — application executable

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

## License

GPL-3.0-or-later. See [`../licenses/LICENSE.txt`](../licenses/LICENSE.txt).
