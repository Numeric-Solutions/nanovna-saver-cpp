#!/usr/bin/env python3
#  NanoVNASaver
#
#  Qt 6 / C++ port of NanoVNA-Saver
#  Copyright (C) 2019, 2020  Rune B. Broberg
#  Copyright (C) 2020ff NanoVNA-Saver Authors
#
#  This program is free software: you can redistribute it and/or modify
#  it under the terms of the GNU General Public License as published by
#  the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with this program.  If not, see <https://www.gnu.org/licenses/>.
"""Generate deterministic JSON golden vectors from the Python reference.

Imports modules from src/NanoVNASaver without modifying Python sources.
Writes cpp/tests/golden/*.json for the C++ port to match in later phases.
"""

from __future__ import annotations

import cmath
import json
import math
import os
import sys
from pathlib import Path
from typing import Any

# Headless Qt for Windows/TDR.py imports (PySide6) without a display.
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

REPO_ROOT = Path(__file__).resolve().parents[2]
SRC_ROOT = REPO_ROOT / "src"
GOLDEN_DIR = REPO_ROOT / "cpp" / "tests" / "golden"
TEST_DATA = REPO_ROOT / "tests" / "data"

if str(SRC_ROOT) not in sys.path:
    sys.path.insert(0, str(SRC_ROOT))

from NanoVNASaver import AnalyticTools as At  # noqa: E402
from NanoVNASaver.Calibration import Calibration  # noqa: E402
from NanoVNASaver.Formatting import (  # noqa: E402
    format_frequency,
    format_frequency_short,
    parse_frequency,
    parse_value,
)
from NanoVNASaver.RFTools import (  # noqa: E402
    Datapoint,
    corr_att_data,
    gamma_to_impedance,
    groupDelay,
    impedance_to_capacitance,
    impedance_to_inductance,
    impedance_to_norm,
    norm_to_impedance,
    parallel_to_serial,
    reflection_coefficient,
    serial_to_parallel,
)
from NanoVNASaver.SITools import Format, Value  # noqa: E402
from NanoVNASaver.Touchstone import Touchstone  # noqa: E402
from NanoVNASaver.Windows.TDR import (  # noqa: E402
    WINDOWING_FUNCTION,
    kaiser_correction,
)

import numpy as np  # noqa: E402
from scipy.constants import speed_of_light  # noqa: E402
from scipy.signal import convolve  # noqa: E402

SCHEMA_VERSION = 1
LICENSE = "GPL-3.0-or-later"
GENERATOR = "cpp/tools/generate_golden.py"


def json_safe(value: Any) -> Any:
    """Convert Python/NumPy values into JSON-serializable data.

    Non-finite floats become the strings Infinity / -Infinity / NaN so the
    files remain strict JSON for the C++ loader.
    """
    if isinstance(value, complex):
        return {"re": json_safe(value.real), "im": json_safe(value.imag)}
    if isinstance(value, (np.complexfloating,)):
        return {"re": json_safe(float(value.real)), "im": json_safe(float(value.imag))}
    if isinstance(value, (np.floating, float)):
        number = float(value)
        if math.isinf(number):
            return "Infinity" if number > 0 else "-Infinity"
        if math.isnan(number):
            return "NaN"
        return number
    if isinstance(value, (np.integer,)):
        return int(value)
    if isinstance(value, np.ndarray):
        return [json_safe(v) for v in value.tolist()]
    if isinstance(value, Datapoint):
        return {
            "freq_hz": int(value.freq),
            "re": json_safe(value.re),
            "im": json_safe(value.im),
        }
    if isinstance(value, dict):
        return {str(k): json_safe(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [json_safe(v) for v in value]
    return value


def envelope(module: str, cases: list[dict[str, Any]], **extra: Any) -> dict[str, Any]:
    payload = {
        "schema_version": SCHEMA_VERSION,
        "generator": GENERATOR,
        "license": LICENSE,
        "source": "src/NanoVNASaver (untouched Python reference)",
        "module": module,
        "cases": cases,
    }
    payload.update(extra)
    return json_safe(payload)


def write_json(name: str, payload: dict[str, Any]) -> Path:
    GOLDEN_DIR.mkdir(parents=True, exist_ok=True)
    path = GOLDEN_DIR / name
    text = json.dumps(payload, indent=2, sort_keys=True, ensure_ascii=False)
    path.write_text(text + "\n", encoding="utf-8")
    return path


def datapoint_record(dp: Datapoint, ref_impedance: float = 50.0) -> dict[str, Any]:
    z = dp.impedance(ref_impedance)
    series = dp.seriesImpedance(ref_impedance)
    shunt = dp.shuntImpedance(ref_impedance)
    return {
        "freq_hz": dp.freq,
        "re": dp.re,
        "im": dp.im,
        "phase_rad": dp.phase,
        "gain_db": dp.gain,
        "return_loss_db": -dp.gain if math.isfinite(dp.gain) else dp.gain,
        "vswr": dp.vswr,
        "wavelength_m": dp.wavelength,
        "impedance": z,
        "q_factor": dp.qFactor(ref_impedance),
        "capacitive_equivalent_f": dp.capacitiveEquivalent(ref_impedance),
        "inductive_equivalent_h": dp.inductiveEquivalent(ref_impedance),
        "series_impedance": series,
        "shunt_impedance": shunt,
        "series_r": series.real if isinstance(series, complex) else series,
        "series_x": series.imag if isinstance(series, complex) else series,
        "shunt_r": shunt.real if isinstance(shunt, complex) else shunt,
        "shunt_x": shunt.imag if isinstance(shunt, complex) else shunt,
        "series_c_f": impedance_to_capacitance(series, dp.freq)
        if isinstance(series, complex)
        else series,
        "series_l_h": impedance_to_inductance(series, dp.freq)
        if isinstance(series, complex)
        else series,
        "shunt_c_f": impedance_to_capacitance(shunt, dp.freq)
        if isinstance(shunt, complex)
        else shunt,
        "shunt_l_h": impedance_to_inductance(shunt, dp.freq)
        if isinstance(shunt, complex)
        else shunt,
        "ref_impedance": ref_impedance,
    }


def generate_rftools() -> dict[str, Any]:
    samples = [
        ("matched_50ohm", Datapoint(100_000_000, 0.0, 0.0)),
        ("open", Datapoint(100_000_000, 1.0, 0.0)),
        ("short", Datapoint(100_000_000, -1.0, 0.0)),
        ("vswr_2", Datapoint(144_000_000, 1.0 / 3.0, 0.0)),
        ("inductive", Datapoint(14_200_000, 0.2, 0.4)),
        ("capacitive", Datapoint(14_200_000, 0.2, -0.4)),
        ("seventy_five_ohm", Datapoint(50_000_000, 0.2, 0.0)),
        ("near_open", Datapoint(10_000_000, 0.999, 0.0)),
        ("mag_gt_one", Datapoint(10_000_000, 1.1, 0.1)),
        ("zero_freq", Datapoint(0, 0.1, -0.2)),
        ("pure_imag", Datapoint(435_000_000, 0.0, 0.5)),
    ]
    cases: list[dict[str, Any]] = []
    for case_id, dp in samples:
        rec = datapoint_record(dp)
        if case_id in {"matched_50ohm", "seventy_five_ohm", "inductive", "capacitive"}:
            rec["id"] = f"impedance_{case_id}"
        elif case_id in {"open", "near_open", "mag_gt_one", "zero_freq"}:
            rec["id"] = f"gamma_edge_{case_id}"
        else:
            rec["id"] = case_id
        rec["kind"] = "datapoint"
        cases.append(rec)

    for case_id, dp in [
        ("vswr_matched", Datapoint(100_000_000, 0.0, 0.0)),
        ("vswr_ratio_2", Datapoint(100_000_000, 1.0 / 3.0, 0.0)),
        ("vswr_open", Datapoint(100_000_000, 1.0, 0.0)),
        ("vswr_mag_gt_one", Datapoint(100_000_000, 0.8, 0.8)),
    ]:
        rec = datapoint_record(dp)
        rec["id"] = case_id
        rec["kind"] = "vswr"
        cases.append(rec)

    sweep = [
        Datapoint(100_000_000, 0.10, -0.20),
        Datapoint(110_000_000, 0.12, -0.18),
        Datapoint(120_000_000, 0.14, -0.15),
        Datapoint(130_000_000, 0.16, -0.11),
        Datapoint(140_000_000, 0.18, -0.06),
    ]
    cases.append(
        {
            "id": "group_delay_sweep",
            "kind": "group_delay",
            "s11": sweep,
            "delays_s": [groupDelay(sweep, i) for i in range(len(sweep))],
        }
    )

    z_cases = [
        ("gamma_to_z_matched", 0j, 50.0),
        ("gamma_to_z_75", 0.2 + 0j, 50.0),
        ("gamma_to_z_open", 1 + 0j, 50.0),
        ("gamma_to_z_short", -1 + 0j, 50.0),
        ("gamma_to_z_complex", 0.3 - 0.4j, 50.0),
    ]
    for case_id, gamma, z0 in z_cases:
        cases.append(
            {
                "id": f"gamma_edge_{case_id}" if "open" in case_id else case_id,
                "kind": "gamma_to_impedance",
                "gamma": gamma,
                "ref_impedance": z0,
                "impedance": gamma_to_impedance(gamma, z0),
            }
        )

    for case_id, z, z0 in [
        ("reflect_50", 50 + 0j, 50.0),
        ("reflect_75", 75 + 0j, 50.0),
        ("reflect_short", 0 + 0j, 50.0),
        ("reflect_complex", 25 + 30j, 50.0),
        ("reflect_neg50_edge", -50 + 1e-12j, 50.0),
    ]:
        cases.append(
            {
                "id": f"gamma_edge_{case_id}",
                "kind": "reflection_coefficient",
                "impedance": z,
                "ref_impedance": z0,
                "gamma": reflection_coefficient(z, z0),
            }
        )

    cases.append(
        {
            "id": "norm_and_parallel_serial",
            "kind": "helpers",
            "impedance_to_norm_50": impedance_to_norm(50 + 0j),
            "norm_to_impedance_1": norm_to_impedance(1 + 0j),
            "parallel_to_serial": parallel_to_serial(100 + 50j),
            "serial_to_parallel": serial_to_parallel(20 + 10j),
            "corr_att_3db": corr_att_data(
                [Datapoint(100_000_000, 0.5, 0.0)], 3.0
            ),
        }
    )
    return envelope("RFTools", cases)


def generate_sitools() -> dict[str, Any]:
    format_values = [
        0,
        1,
        12.5,
        999,
        1000,
        145_500_000,
        1_250_000_000,
        6.3e9,
        1.2e-9,
        4.7e-12,
        -33.2,
        1e-15,
    ]
    cases: list[dict[str, Any]] = []
    default_fmt = Format()
    short_fmt = Format(max_nr_digits=4)
    sweep_fmt = Format(max_nr_digits=9, allow_strip=True)
    space_fmt = Format(space_str=" ")

    for value in format_values:
        cases.append(
            {
                "id": f"format_{value}",
                "kind": "format",
                "value": value,
                "unit": "Hz",
                "formatted": str(Value(value, "Hz", default_fmt)),
                "formatted_short": str(Value(value, "Hz", short_fmt)),
                "formatted_sweep": str(Value(value, "Hz", sweep_fmt)),
                "formatted_space": str(Value(value, "Hz", space_fmt)),
                "format_frequency": format_frequency(value),
                "format_frequency_short": format_frequency_short(value),
            }
        )

    parse_inputs = [
        "145500000",
        "145.5M",
        "145.5 MHz",
        "1.25GHz",
        "433.920MHz",
        "50k",
        "50 kHz",
        "7.1e6",
        "6.5e6",
        "  14.2 MHz ",
    ]
    for text in parse_inputs:
        parsed_value = Value(text, "Hz", Format(parse_sloppy_unit=True, parse_sloppy_kilo=True, parse_clamp_min=0))
        cases.append(
            {
                "id": f"parse_{text.strip()}",
                "kind": "parse",
                "input": text,
                "parsed": float(parsed_value),
                "formatted": str(parsed_value),
                "parse_frequency": parse_frequency(text),
                "parse_value": parse_value(text, "Hz"),
            }
        )
    return envelope("SITools", cases)


def _touchstone_from_text(text: str) -> Touchstone:
    ts = Touchstone()
    ts.loads(text)
    return ts


def _sparam_list(points: list[Datapoint], limit: int = 8) -> list[Datapoint]:
    return points[:limit]


def _touchstone_case(
    case_id: str,
    kind: str,
    text: str,
    nr_params: int,
    source: str,
) -> dict[str, Any]:
    ts = _touchstone_from_text(text)
    case = {
        "id": case_id,
        "kind": kind,
        "source": source,
        "unit": ts.opts.unit,
        "parameter": ts.opts.parameter,
        "format": ts.opts.format,
        "resistance": ts.opts.resistance,
        "comments": ts.comments,
        "s11": _sparam_list(ts.s11),
        "written_nr_params": nr_params,
    }
    if kind == "s2p":
        case["s21"] = _sparam_list(ts.s21)
        case["s12"] = _sparam_list(ts.s12)
        case["s22"] = _sparam_list(ts.s22)
    return case


def generate_touchstone() -> dict[str, Any]:
    cases: list[dict[str, Any]] = []

    valid_s1p = (TEST_DATA / "valid.s1p").read_text(encoding="utf-8")
    valid_s2p = (TEST_DATA / "valid.s2p").read_text(encoding="utf-8")
    ma_s2p = (TEST_DATA / "ma.s2p").read_text(encoding="utf-8")
    db_s2p = (TEST_DATA / "db.s2p").read_text(encoding="utf-8")

    cases.append(_touchstone_case("parse_valid_s1p_ri_hz", "s1p", valid_s1p, 1, "tests/data/valid.s1p"))
    cases.append(_touchstone_case("parse_valid_s2p_ri_hz", "s2p", valid_s2p, 4, "tests/data/valid.s2p"))
    cases.append(_touchstone_case("parse_ma_s2p_mhz", "s2p", ma_s2p, 4, "tests/data/ma.s2p"))
    cases.append(_touchstone_case("parse_db_s2p_hz", "s2p", db_s2p, 4, "tests/data/db.s2p"))

    synthetic = [
        (
            "synth_s1p_ri_hz",
            "s1p",
            "# HZ S RI R 50\n"
            "1000000 0.1 -0.2\n"
            "2000000 0.15 -0.18\n"
            "3000000 0.2 -0.1\n",
            1,
        ),
        (
            "synth_s1p_ma_khz",
            "s1p",
            "# KHZ S MA R 50\n"
            "1000 0.5 45.0\n"
            "2000 0.4 -30.0\n"
            "3000 0.25 90.0\n",
            1,
        ),
        (
            "synth_s1p_db_mhz",
            "s1p",
            "# MHZ S DB R 50\n"
            "10.0 -6.0206 0.0\n"
            "20.0 -3.0103 90.0\n"
            "30.0 -1.9382 -45.0\n",
            1,
        ),
        (
            "synth_s2p_ri_ghz",
            "s2p",
            "# GHZ S RI R 50\n"
            "1.0 0.1 0.0 0.8 -0.1 0.8 -0.1 0.1 0.0\n"
            "1.1 0.11 0.01 0.79 -0.12 0.79 -0.12 0.11 0.01\n"
            "1.2 0.12 0.02 0.78 -0.14 0.78 -0.14 0.12 0.02\n",
            4,
        ),
        (
            "synth_s2p_ma_mhz",
            "s2p",
            "# MHZ S MA R 50\n"
            "100 0.2 10 0.7 -20 0.7 -20 0.2 10\n"
            "200 0.25 15 0.65 -25 0.65 -25 0.25 15\n",
            4,
        ),
        (
            "synth_s2p_db_khz",
            "s2p",
            "# KHZ S DB R 50\n"
            "500000 -12.0 5.0 -1.0 -30.0 -1.0 -30.0 -12.0 5.0\n"
            "600000 -11.5 6.0 -1.2 -32.0 -1.2 -32.0 -11.5 6.0\n",
            4,
        ),
    ]
    for case_id, kind, text, nr_params in synthetic:
        case = _touchstone_case(case_id, kind, text, nr_params, "synthetic")
        case["input_text"] = text
        cases.append(case)

    # Round-trip write of a parsed file. Touchstone.saves() always emits
    # "# HZ S RI R 50"; unit/format/resistance below are the parsed opts.
    ts = _touchstone_from_text(valid_s1p)
    cases.append(
        {
            "id": "write_valid_s1p_ri",
            "kind": "s1p",
            "source": "tests/data/valid.s1p",
            "unit": ts.opts.unit,
            "parameter": ts.opts.parameter,
            "format": ts.opts.format,
            "resistance": ts.opts.resistance,
            "s11": _sparam_list(ts.s11),
            "written": ts.saves(1),
            "written_nr_params": 1,
        }
    )
    ts2 = _touchstone_from_text(valid_s2p)
    cases.append(
        {
            "id": "write_valid_s2p_ri",
            "kind": "s2p",
            "source": "tests/data/valid.s2p",
            "unit": ts2.opts.unit,
            "parameter": ts2.opts.parameter,
            "format": ts2.opts.format,
            "resistance": ts2.opts.resistance,
            "s11": _sparam_list(ts2.s11),
            "s21": _sparam_list(ts2.s21),
            "s12": _sparam_list(ts2.s12),
            "s22": _sparam_list(ts2.s22),
            "written": ts2.saves(4),
            "written_nr_params": 4,
        }
    )
    return envelope("Touchstone", cases)


def _ideal_calibration() -> Calibration:
    cal = Calibration()
    cal.cal_element.short_state = "IDEAL"
    cal.cal_element.open_state = "IDEAL"
    cal.cal_element.load_state = "IDEAL"
    cal.cal_element.through_is_ideal = True
    return cal


def _complex_list(values: list[complex], freqs: list[int]) -> list[dict[str, Any]]:
    return [
        {"freq_hz": freq, "re": z.real, "im": z.imag}
        for freq, z in zip(freqs, values, strict=True)
    ]


def _apply_sol_error(gamma: complex, freq: int) -> complex:
    """Simple frequency-dependent 1-port error box for realistic SOL data."""
    e00 = 0.02 + 0.01j * (freq / 1e9)
    e11 = 0.05 - 0.02j
    tracking = 0.97 + 0.03j
    return e00 + (tracking * gamma) / (1.0 - e11 * gamma)


def generate_calibration() -> dict[str, Any]:
    cases: list[dict[str, Any]] = []

    freqs_1p = [27_000_000 + i * 300_000 for i in range(11)]
    short = [_apply_sol_error(-1 + 0j, f) for f in freqs_1p]
    open_ = [_apply_sol_error(1 + 0j, f) for f in freqs_1p]
    load = [_apply_sol_error(0 + 0j, f) for f in freqs_1p]
    dut_gamma = [
        0.25 * cmath.exp(-1j * 2 * math.pi * f * 8e-9) for f in freqs_1p
    ]
    measured = [_apply_sol_error(g, f) for g, f in zip(dut_gamma, freqs_1p, strict=True)]

    cal = _ideal_calibration()
    cal.insert("short", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_1p, short, strict=True)])
    cal.insert("open", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_1p, open_, strict=True)])
    cal.insert("load", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_1p, load, strict=True)])
    cal.calc_corrections()
    corrected = [
        cal.correct11(Datapoint(f, z.real, z.imag))
        for f, z in zip(freqs_1p, measured, strict=True)
    ]
    cases.append(
        {
            "id": "synthetic_sol_1port_ideal_standards",
            "kind": "sol_1port",
            "standards": "IDEAL",
            "frequencies_hz": freqs_1p,
            "short": _complex_list(short, freqs_1p),
            "open": _complex_list(open_, freqs_1p),
            "load": _complex_list(load, freqs_1p),
            "measured_s11": _complex_list(measured, freqs_1p),
            "corrected_s11": corrected,
            "error_terms": [
                {
                    "freq_hz": freq,
                    "e00": cal.dataset[freq].e00,
                    "e11": cal.dataset[freq].e11,
                    "delta_e": cal.dataset[freq].delta_e,
                }
                for freq in freqs_1p
            ],
        }
    )

    # Realistic 1-port SOL from the committed NanoVNA-Saver calibration file.
    cal_text = (TEST_DATA / "sol_27_30.cal").read_text(encoding="utf-8")
    file_cal = _ideal_calibration()
    file_cal.dataset = file_cal.dataset.from_str(cal_text)
    file_cal.calc_corrections()
    file_freqs = file_cal.dataset.frequencies()[:11]
    file_measured = [
        Datapoint(f, 0.15 * math.cos(f / 1e7), 0.15 * math.sin(f / 1e7))
        for f in file_freqs
    ]
    file_corrected = [file_cal.correct11(dp) for dp in file_measured]
    cases.append(
        {
            "id": "file_sol_27_30_1port",
            "kind": "sol_1port",
            "standards": "IDEAL",
            "source": "tests/data/sol_27_30.cal",
            "frequencies_hz": file_freqs,
            "short": [
                {
                    "freq_hz": f,
                    "re": file_cal.dataset[f].short.real,
                    "im": file_cal.dataset[f].short.imag,
                }
                for f in file_freqs
            ],
            "open": [
                {
                    "freq_hz": f,
                    "re": file_cal.dataset[f].open.real,
                    "im": file_cal.dataset[f].open.imag,
                }
                for f in file_freqs
            ],
            "load": [
                {
                    "freq_hz": f,
                    "re": file_cal.dataset[f].load.real,
                    "im": file_cal.dataset[f].load.imag,
                }
                for f in file_freqs
            ],
            "measured_s11": file_measured,
            "corrected_s11": file_corrected,
        }
    )

    # 2-port SOLT from the committed full calibration file.
    two_text = (TEST_DATA / "full_v2_200_300.cal").read_text(encoding="utf-8")
    two = _ideal_calibration()
    two.dataset = two.dataset.from_str(two_text)
    two.calc_corrections()
    two_freqs = two.dataset.frequencies()[:11]
    dut_s11 = [
        Datapoint(f, 0.12 * math.cos(f / 2e7), -0.08 * math.sin(f / 2e7))
        for f in two_freqs
    ]
    dut_s21 = [
        Datapoint(f, 0.55 * math.cos(-f / 3e7), 0.55 * math.sin(-f / 3e7))
        for f in two_freqs
    ]
    corr11 = [two.correct11(dp) for dp in dut_s11]
    corr21 = [two.correct21(s21, s11) for s21, s11 in zip(dut_s21, dut_s11, strict=True)]
    cases.append(
        {
            "id": "file_solt_200_300_2port",
            "kind": "solt_2port",
            "standards": "IDEAL",
            "source": "tests/data/full_v2_200_300.cal",
            "frequencies_hz": two_freqs,
            "short": [
                {"freq_hz": f, "re": two.dataset[f].short.real, "im": two.dataset[f].short.imag}
                for f in two_freqs
            ],
            "open": [
                {"freq_hz": f, "re": two.dataset[f].open.real, "im": two.dataset[f].open.imag}
                for f in two_freqs
            ],
            "load": [
                {"freq_hz": f, "re": two.dataset[f].load.real, "im": two.dataset[f].load.imag}
                for f in two_freqs
            ],
            "through": [
                {
                    "freq_hz": f,
                    "re": two.dataset[f].through.real,
                    "im": two.dataset[f].through.imag,
                }
                for f in two_freqs
            ],
            "thrurefl": [
                {
                    "freq_hz": f,
                    "re": two.dataset[f].thrurefl.real,
                    "im": two.dataset[f].thrurefl.imag,
                }
                for f in two_freqs
            ],
            "isolation": [
                {
                    "freq_hz": f,
                    "re": two.dataset[f].isolation.real,
                    "im": two.dataset[f].isolation.imag,
                }
                for f in two_freqs
            ],
            "measured_s11": dut_s11,
            "measured_s21": dut_s21,
            "corrected_s11": corr11,
            "corrected_s21": corr21,
            "error_terms": [
                {
                    "freq_hz": f,
                    "e00": two.dataset[f].e00,
                    "e11": two.dataset[f].e11,
                    "delta_e": two.dataset[f].delta_e,
                    "e10e01": two.dataset[f].e10e01,
                    "e30": two.dataset[f].e30,
                    "e22": two.dataset[f].e22,
                    "e10e32": two.dataset[f].e10e32,
                }
                for f in two_freqs
            ],
        }
    )

    # Synthetic 2-port SOLT with known isolation / through.
    freqs_2p = [200_000_000 + i * 10_000_000 for i in range(11)]
    syn = _ideal_calibration()
    syn.insert(
        "short",
        [
            Datapoint(f, _apply_sol_error(-1 + 0j, f).real, _apply_sol_error(-1 + 0j, f).imag)
            for f in freqs_2p
        ],
    )
    syn.insert(
        "open",
        [
            Datapoint(f, _apply_sol_error(1 + 0j, f).real, _apply_sol_error(1 + 0j, f).imag)
            for f in freqs_2p
        ],
    )
    syn.insert(
        "load",
        [
            Datapoint(f, _apply_sol_error(0j, f).real, _apply_sol_error(0j, f).imag)
            for f in freqs_2p
        ],
    )
    through = [0.92 * cmath.exp(-1j * 2 * math.pi * f * 1.5e-9) for f in freqs_2p]
    isolation = [0.002 + 0.001j for _ in freqs_2p]
    thrurefl = [_apply_sol_error(0.01 + 0.0j, f) for f in freqs_2p]
    syn.insert("through", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_2p, through, strict=True)])
    syn.insert("isolation", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_2p, isolation, strict=True)])
    syn.insert("thrurefl", [Datapoint(f, z.real, z.imag) for f, z in zip(freqs_2p, thrurefl, strict=True)])
    syn.calc_corrections()
    syn_s11 = [Datapoint(f, 0.2, -0.05) for f in freqs_2p]
    syn_s21 = [
        Datapoint(f, (0.7 * cmath.exp(-1j * 2 * math.pi * f * 2e-9)).real,
                  (0.7 * cmath.exp(-1j * 2 * math.pi * f * 2e-9)).imag)
        for f in freqs_2p
    ]
    cases.append(
        {
            "id": "synthetic_solt_2port_ideal_standards",
            "kind": "solt_2port",
            "standards": "IDEAL",
            "frequencies_hz": freqs_2p,
            "short": [
                {"freq_hz": dp.freq, "re": dp.re, "im": dp.im}
                for dp in [
                    Datapoint(f, _apply_sol_error(-1 + 0j, f).real, _apply_sol_error(-1 + 0j, f).imag)
                    for f in freqs_2p
                ]
            ],
            "open": [
                {"freq_hz": f, "re": _apply_sol_error(1 + 0j, f).real, "im": _apply_sol_error(1 + 0j, f).imag}
                for f in freqs_2p
            ],
            "load": [
                {"freq_hz": f, "re": _apply_sol_error(0j, f).real, "im": _apply_sol_error(0j, f).imag}
                for f in freqs_2p
            ],
            "through": _complex_list(through, freqs_2p),
            "thrurefl": _complex_list(thrurefl, freqs_2p),
            "isolation": _complex_list(isolation, freqs_2p),
            "measured_s11": syn_s11,
            "measured_s21": syn_s21,
            "corrected_s11": [syn.correct11(dp) for dp in syn_s11],
            "corrected_s21": [
                syn.correct21(s21, s11) for s21, s11 in zip(syn_s21, syn_s11, strict=True)
            ],
        }
    )
    return envelope("Calibration", cases)


def _window_entry(name_prefix: str):
    for method_name, method_call, method_correction, method_arg in WINDOWING_FUNCTION:
        if method_name.startswith(name_prefix) or method_name == name_prefix:
            return method_name, method_call, method_correction, method_arg
    raise KeyError(name_prefix)


def _tdr_lowpass(
    s11_points: list[Datapoint],
    velocity_factor: float,
    window_name: str,
    fft_points: int,
    tdr_format: str,
) -> dict[str, Any]:
    """Mirror Windows/TDR.py::updateTDR + _tdr_lowpass using imported windows."""
    step_size = s11_points[1].freq - s11_points[0].freq
    s11 = np.array([complex(d.re, d.im) for d in s11_points])
    method_name, method_call, method_correction, method_arg = _window_entry(window_name)

    s11_lowpass = np.fft.fftshift(np.concatenate([s11, np.conj(s11[-1:0:-1])]))
    if method_arg is None:
        windowed = method_call(len(s11_lowpass)) * s11_lowpass
    else:
        windowed = method_call(len(s11_lowpass), method_arg) * s11_lowpass

    pad_points = (fft_points - len(windowed)) // 2
    windowed_padded = np.pad(windowed, [pad_points + 1, pad_points])
    windowed_shifted = np.fft.ifftshift(windowed_padded)
    td = np.fft.ifft(windowed_shifted)
    step = np.ones(fft_points)
    step_response = convolve(td, step)
    step_response_rev = convolve(td[::-1], step)
    step_response = step_response + step_response_rev
    step_z = 50 * (1 + step_response) / (1 - step_response)

    if tdr_format == "|Z| (lowpass)":
        step_out = np.abs(step_z)
    elif tdr_format == "Refl (lowpass)":
        corr = method_correction(len(s11_lowpass), method_arg)
        step_out = np.real(td * fft_points / corr)
    else:
        step_out = np.abs(step_z)

    time_axis = np.linspace(0, 1 / step_size, fft_points)
    distance_axis = time_axis * velocity_factor * speed_of_light
    # Windows/TDR.py uses np.argmax(td) on the complex IFFT result.
    index_peak = int(np.argmax(td))
    cable_len = round(float(distance_axis[index_peak] / 2), 3)

    window_values = (
        method_call(len(s11_lowpass))
        if method_arg is None
        else method_call(len(s11_lowpass), method_arg)
    )
    corr = method_correction(len(s11_lowpass), method_arg)

    return {
        "window": method_name,
        "format": tdr_format,
        "velocity_factor": velocity_factor,
        "fft_points": fft_points,
        "step_size_hz": step_size,
        "kaiser_correction_imported": float(kaiser_correction(len(s11_lowpass), 6)),
        "window_correction": float(corr),
        "s11": s11_points,
        "s11_lowpass_hermitian": s11_lowpass,
        "window_coefficients": window_values,
        "windowed_s11": windowed,
        "windowed_s11_padded": windowed_shifted,
        "ifft": td,
        "ifft_magnitude": np.abs(td),
        "step_response": step_out,
        "step_response_raw": step_response[:fft_points],
        "distance_axis_m": distance_axis,
        "index_peak": index_peak,
        "cable_length_m": cable_len,
    }


def _delayed_s11(
    freqs: list[int], length_m: float, velocity_factor: float, reflection: complex
) -> list[Datapoint]:
    delay = 2.0 * length_m / (velocity_factor * speed_of_light)
    points = []
    for freq in freqs:
        gamma = reflection * cmath.exp(-1j * 2 * math.pi * freq * delay)
        points.append(Datapoint(freq, gamma.real, gamma.imag))
    return points


def generate_tdr() -> dict[str, Any]:
    n = 51
    start = 1_000_000
    stop = 300_000_000
    freqs = [int(round(start + i * (stop - start) / (n - 1))) for i in range(n)]
    vf = 0.66
    length_m = 2.5
    fft_points = 256
    # cable_length_m follows Windows/TDR.py: index_peak = np.argmax(td) on the
    # *complex* IFFT array. NumPy compares complex values by real part first,
    # then imaginary part, so this is not the same as argmax(|td|). Phase 1
    # must reproduce that Python behaviour rather than "fixing" the peak pick.
    cable_length_note = (
        "cable_length_m uses np.argmax(td) on the complex IFFT, matching "
        "Windows/TDR.py. Do not replace this with argmax(abs(td)) in Phase 1."
    )

    sweeps = [
        (
            "delayed_short",
            _delayed_s11(freqs, length_m, vf, -0.85 + 0j),
        ),
        (
            "delayed_open",
            _delayed_s11(freqs, length_m, vf, 0.85 + 0j),
        ),
    ]
    windows = [
        ("Hanning", "|Z| (lowpass)", "hanning_z_lowpass"),
        ("Normal", "Refl (lowpass)", "kaiser6_refl_lowpass"),
        ("Blackman", "|Z| (lowpass)", "blackman_z_lowpass"),
    ]

    cases = []
    for termination, s11 in sweeps:
        for window_name, fmt, suffix in windows:
            rec = _tdr_lowpass(s11, vf, window_name, fft_points, fmt)
            rec["id"] = f"tdr_{termination}_{suffix}"
            rec["kind"] = "tdr_lowpass"
            rec["termination"] = termination
            rec["cable_length_true_m"] = length_m
            rec["cable_length_note"] = cable_length_note
            cases.append(rec)
    return envelope(
        "TDR",
        cases,
        notes=(
            "TDR math mirrors src/NanoVNASaver/Windows/TDR.py using imported "
            "WINDOWING_FUNCTION and kaiser_correction. FFT length is 256 in "
            "these goldens so the JSON stays compact; the Python GUI uses "
            "2**12 or 2**14. cable_length_m is derived from np.argmax(td) on "
            "the complex IFFT result, which NumPy orders by real part then "
            "imaginary part; Phase 1 must match that peak index."
        ),
    )


def generate_analysis() -> dict[str, Any]:
    gains = [
        -40.0,
        -28.0,
        -16.0,
        -8.0,
        -3.2,
        -1.0,
        -0.4,
        -0.2,
        -0.5,
        -1.4,
        -3.5,
        -9.0,
        -18.0,
        -30.0,
        -42.0,
    ]
    vswr = [3.2, 2.4, 1.8, 1.4, 1.2, 1.15, 1.3, 1.6, 2.1, 2.8, 1.9, 1.35, 1.22, 1.5, 2.0]
    s21 = [
        Datapoint(100_000_000 + i * 10_000_000, 10 ** (g / 20.0), 0.0)
        for i, g in enumerate(gains)
    ]
    peak = int(np.argmax(gains))
    cases = [
        {
            "id": "zero_crossings_reactance",
            "kind": "zero_crossings",
            "data": [1.0, 0.5, -0.2, -0.8, 0.0, 0.4, -0.1],
            "indices": At.zero_crossings([1.0, 0.5, -0.2, -0.8, 0.0, 0.4, -0.1]),
        },
        {
            "id": "vswr_minima",
            "kind": "minima",
            "data": vswr,
            "threshold": 1.5,
            "indices": At.minima(vswr, 1.5),
        },
        {
            "id": "gain_maxima",
            "kind": "maxima",
            "data": gains,
            "threshold": -10.0,
            "indices": At.maxima(gains, -10.0),
        },
        {
            "id": "bandpass_cutoffs",
            "kind": "cutoffs",
            "gains": gains,
            "peak_index": peak,
            "peak_db": gains[peak],
            "cut_off_left_3db": At.cut_off_left(gains, peak, gains[peak], 3.0),
            "cut_off_right_3db": At.cut_off_right(gains, peak, gains[peak], 3.0),
            "cut_off_left_10db": At.cut_off_left(gains, peak, gains[peak], 10.0),
            "cut_off_right_10db": At.cut_off_right(gains, peak, gains[peak], 10.0),
            "center_from_idx": At.center_from_idx(gains, peak, 3.0),
        },
        {
            "id": "rolloff_10_20",
            "kind": "rolloff",
            "s21": s21,
            "idx_1": At.cut_off_right(gains, peak, gains[peak], 10.0),
            "idx_2": At.cut_off_right(gains, peak, gains[peak], 20.0),
            "octave_decade": At.calculate_rolloff(
                s21,
                At.cut_off_right(gains, peak, gains[peak], 10.0),
                At.cut_off_right(gains, peak, gains[peak], 20.0),
            ),
        },
    ]
    return envelope("Analysis", cases)


def main() -> int:
    GOLDEN_DIR.mkdir(parents=True, exist_ok=True)
    outputs = {
        "rftools_golden.json": generate_rftools(),
        "sitools_golden.json": generate_sitools(),
        "touchstone_golden.json": generate_touchstone(),
        "calibration_golden.json": generate_calibration(),
        "tdr_golden.json": generate_tdr(),
        "analysis_golden.json": generate_analysis(),
    }
    for name, payload in outputs.items():
        path = write_json(name, payload)
        print(f"wrote {path.relative_to(REPO_ROOT)} ({path.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
