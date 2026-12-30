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


def write_tree(base: Path, doc: str, source: str) -> tuple[Path, Path, Path]:
    docs = base / "docs"
    src = base / "cpp" / "src"
    docs.mkdir(parents=True)
    src.mkdir(parents=True)
    guide = docs / "USER_GUIDE.md"
    guide.write_text(doc, encoding="utf-8")
    (src / "ui.cpp").write_text(source, encoding="utf-8")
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


def main() -> int:
    source = '''
        auto *menu = menuBar()->addMenu(QStringLiteral("&File"));
        menu->addAction(QStringLiteral("Open sweep…"));
        button->setText(QStringLiteral("Connect"));
        emit statusMessage(QStringLiteral("Stop the sweep first"));
    '''

    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        guide, src, allowlist = write_tree(
            base,
            "Click **Connect** or use **File → Open sweep…**.\n"
            "The app reports “Stop the sweep first”.\n",
            source,
        )
        ok = run_checker(guide, src, allowlist)
        if ok.returncode != 0:
            sys.stderr.write(ok.stdout + ok.stderr)
            print("expected real UI names to pass", file=sys.stderr)
            return 1

    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        guide, src, allowlist = write_tree(
            base,
            "Open **Not A Real Menu** from the menu bar.\n",
            source,
        )
        bad = run_checker(guide, src, allowlist)
        combined = bad.stdout + bad.stderr
        if bad.returncode == 0:
            print("expected a fake menu name to fail", file=sys.stderr)
            return 1
        if "Not A Real Menu" not in combined or "not found in cpp/src" not in combined:
            sys.stderr.write(combined)
            print("failure output did not name the missing UI label", file=sys.stderr)
            return 1
        if "USER_GUIDE.md:" not in combined:
            sys.stderr.write(combined)
            print("failure output did not include file:line", file=sys.stderr)
            return 1

    print("check_doc_names self-test passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
