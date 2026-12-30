#!/usr/bin/env python3
# NanoVNASaver
#
# Qt 6 / C++ port of NanoVNA-Saver
# Copyright (C) 2019, 2020 Rune B. Broberg
# Copyright (C) 2020ff NanoVNA-Saver Authors
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""Self-test for scripts/check_doc_names.py."""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CHECKER = ROOT / "scripts" / "check_doc_names.py"

H1_BAD_NAMES = (
    "Show Hover Box",
    "Show Cross hairs",
    "Show Invisible Traces",
    "Capture Shorted",
    "Hide the trace",
    "Marker1",
    "VNA6000 (6GHz)",
    "Nanosecs (nsec)",
)

SOURCE = r'''
        auto *file_menu = menuBar()->addMenu(QStringLiteral("&File"));
        file_menu->addAction(QStringLiteral("Open sweep…"));
        file_menu->addAction(QStringLiteral("Quit"));
        auto *export_menu = file_menu->addMenu(QStringLiteral("Export"));
        export_menu->addAction(QStringLiteral("CSV (.csv)…"));
        auto *view_menu = menuBar()->addMenu(QStringLiteral("&View"));
        view_menu->addAction(QStringLiteral("Reset All Zooms"));
        // view_menu->addAction(QStringLiteral("Quit"));
        auto *y_units = menu->addMenu(QStringLiteral("Y Units"));
        y_units->addAction(QStringLiteral("dB"));
        y_units->addAction(unit_label);
        auto *hidden = menu->addMenu(QStringLiteral("Show Hidden Traces"));
        hidden->addAction(QStringLiteral("Show %1"));
        hidden->addAction(QStringLiteral("Show All Hidden Traces"));
        button->setText(QStringLiteral("Connect"));
        button->setText(QStringLiteral("Grid"));
        button->setText(QStringLiteral("Seconds (s)"));
        button->setText(QStringLiteral("Show Reference"));
        menu->addAction(QStringLiteral("Show %1"));
        menu->addAction(QStringLiteral("Hide %1"));
        menu->addAction(QStringLiteral("Show Hover Readout"));
        menu->addAction(QStringLiteral("Show Crosshairs"));
        menu->addAction(QStringLiteral("Show Hidden Traces"));
        button->setText(QStringLiteral("Capture %1"));
        label->setText(QStringLiteral("M%1"));
        combo->addItem(QStringLiteral("%1 (%2)"));
        emit statusMessage(QStringLiteral("Stop the sweep first"));
        emit statusMessage(QStringLiteral("Saved %1"));
        action->setText(QStringLiteral("Save && Exit"));
        widget->setObjectName(QStringLiteral("notAUiName"));
        settings.setValue(QStringLiteral("window/geometry"), bytes);
        if (text == QLatin1String("true")) { }
        const char quote = '"';
        label->setText(QStringLiteral("Escaped \"quote\""));
        label->setText(QStringLiteral(
            "Multi line label"));
        label->setText(QStringLiteral("Ohm \xce\xa9"));
        label->setText(QStringLiteral("Pi \u03c0"));
        label->setText(QStringLiteral("Degree \U000000b0"));
        label->setText(QStringLiteral("Octal \110i"));
        const int grouped = 1'000000;
        label->setText(QStringLiteral("After digit separator"));
        (void)quote;
        (void)grouped;
'''


def write_tree(
    base: Path,
    doc: str,
    source: str | None = None,
    extra_sources: dict[str, str] | None = None,
) -> tuple[Path, Path, Path]:
    docs = base / "docs"
    src = base / "cpp" / "src"
    docs.mkdir(parents=True)
    src.mkdir(parents=True)
    guide = docs / "USER_GUIDE.md"
    guide.write_text(doc, encoding="utf-8")
    (src / "ui.cpp").write_text(SOURCE if source is None else source, encoding="utf-8")
    if extra_sources:
        for name, text in extra_sources.items():
            (src / name).write_text(text, encoding="utf-8")
    allowlist = base / "allowlist.txt"
    allowlist.write_text("# empty\n", encoding="utf-8")
    return guide, src, allowlist


def run_checker(guide: Path, src: Path, allowlist: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [
            sys.executable,
            str(CHECKER),
            "--root",
            str(guide.parents[1]),
            "--src",
            str(src),
            "--allowlist",
            str(allowlist),
            "--doc",
            str(guide),
        ],
        check=False,
        capture_output=True,
        text=True,
    )


def expect_pass(
    doc: str,
    label: str,
    extra_sources: dict[str, str] | None = None,
    source: str | None = None,
) -> str | None:
    with tempfile.TemporaryDirectory() as tmp:
        guide, src, allowlist = write_tree(Path(tmp), doc, source=source, extra_sources=extra_sources)
        result = run_checker(guide, src, allowlist)
        if result.returncode != 0:
            return f"{label} should pass:\n{result.stdout}{result.stderr}"
    return None


def expect_fail(
    doc: str,
    needle: str,
    label: str,
    reason: str = "not found in cpp/src",
    extra_sources: dict[str, str] | None = None,
) -> str | None:
    with tempfile.TemporaryDirectory() as tmp:
        guide, src, allowlist = write_tree(Path(tmp), doc, extra_sources=extra_sources)
        result = run_checker(guide, src, allowlist)
        combined = result.stdout + result.stderr
        if result.returncode == 0:
            return f"{label} should fail"
        if needle not in combined or reason not in combined:
            return f"{label} failure output missing {needle!r} / {reason!r}:\n{combined}"
        if "USER_GUIDE.md:" not in combined:
            return f"{label} failure output missing file:line:\n{combined}"
    return None


def main() -> int:
    errors: list[str] = []

    passing = [
        (
            "Click **Connect** or use **File → Open sweep…**.\n"
            "The app reports “Stop the sweep first”.\n",
            "real UI names",
        ),
        ("Show **Show <Trace>** and hide **Hide <Trace>**.\n", "%1 with <Trace>"),
        ("Open the **File** menu.\n", "& accelerator on the code side"),
        ("Use **Open sweep...** or **Open sweep…**.\n", "ellipsis forms"),
        ("The label is **Multi line label**.\n", "multi-line literal"),
        ('The label is **Escaped "quote"**.\n', "escaped quotes"),
        ("Choose **Save & Exit**.\n", "&& accelerator"),
        ("Units **Ohm Ω**, **Pi π**, **Degree °**, and **Octal Hi**.\n", "decoded escapes"),
        ("Marker **M1** and capture **Capture Short**.\n", "numeric and literal captures"),
        ("The label is **Connect**.\n", "literal after a character quote and digit separators"),
        ("The label is **After digit separator**.\n", "digit separators"),
        ("Use **Y Units → Seconds (s)**.\n", "mixed fixed and dynamic menu path"),
        ("Use **Show Hidden Traces → Show Reference**.\n", "path under a %1 menu"),
        ("Use **File → Export → CSV (.csv)…**.\n", "submenu linking"),
        ("Use **Grid ▸** **Quit**.\n", "separate bold names are not nesting-checked"),
    ]
    global SOURCE
    SOURCE = SOURCE + '\n        button->setText(QStringLiteral("Short"));\n'

    for doc, label in passing:
        err = expect_pass(doc, label)
        if err:
            errors.append(err)

    ui_file = 'button->setText(QStringLiteral("SharedName"));\n'
    object_file = 'widget->setObjectName(QStringLiteral("SharedName"));\n'
    for extra, label in (
        ({"a_ui.cpp": ui_file, "z_object.cpp": object_file}, "UI name before objectName file"),
        ({"a_object.cpp": object_file, "z_ui.cpp": ui_file}, "objectName file before UI name"),
    ):
        err = expect_pass("Keep **SharedName**.\n", label, extra_sources=extra, source="")
        if err:
            errors.append(err)

    failing = [
        ("Open **Not A Real Menu** from the menu bar.\n", "Not A Real Menu", "fake menu", "not found in cpp/src"),
        ("The app reports “Stop the sweep later”.\n", "Stop the sweep later", "wrong quoted message", "not found in cpp/src"),
        ("The app reports “Saved later”.\n", "Saved later", "quoted Saved %1 wildcard", "not found in cpp/src"),
        (
            "Use **File → Reset All Zooms**.\n",
            "File → Reset All Zooms",
            "wrong menu parent",
            "Reset All Zooms is not under menu File",
        ),
        ("Use **File → Not A Real Item**.\n", "Not A Real Item", "wrong Menu → Item part", "not found in cpp/src"),
        (
            "Use **Export → Quit**.\n",
            "Export → Quit",
            "submenu child of the wrong parent",
            "Quit is not under menu Export",
        ),
        (
            "Use **View → Quit**.\n",
            "View → Quit",
            "commented-out menu code ignored",
            "Quit is not under menu View",
        ),
        ("Name **notAUiName**.\n", "notAUiName", "setObjectName", "not found in cpp/src"),
        ("Key **window/geometry**.\n", "window/geometry", "QSettings key", "not found in cpp/src"),
        ("Value **true**.\n", "true", "settings boolean token", "not found in cpp/src"),
        ("Click **Restore Defaults**.\n", "Restore Defaults", "trimmed standard-button list", "not found in cpp/src"),
        ("Marker **MShort**.\n", "MShort", "M%1 capture must be numeric", "not found in cpp/src"),
    ]
    for name in H1_BAD_NAMES:
        failing.append((f"Bad name **{name}**.\n", name, f"H1 {name}", "not found in cpp/src"))

    for doc, needle, label, reason in failing:
        err = expect_fail(doc, needle, label, reason=reason)
        if err:
            errors.append(err)

    if errors:
        for err in errors:
            print(err, file=sys.stderr)
        return 1
    print("check_doc_names self-test passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
