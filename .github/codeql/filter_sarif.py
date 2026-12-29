#!/usr/bin/env python3
# NanoVNA-Saver CodeQL SARIF path filter
# Copyright (C) 2019, 2020 Rune B. Broberg
# Copyright (C) 2020ff NanoVNA-Saver Authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Drop CodeQL SARIF results whose primary location is vendored or generated.

C/C++ manual builds ignore CodeQL paths-ignore, so this filter is the
exclusion step that actually keeps PocketFFT, CMake/Qt build trees, and
moc/uic/rcc outputs out of uploaded alerts.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path, PurePosixPath
from typing import Any
from urllib.parse import unquote, urlparse

IGNORE_PREFIXES = (
    "cpp/third_party/",
    "cpp/build/",
    "cpp/build-debug/",
    "cpp/build-sanitize/",
)

GENERATED_NAME_PREFIXES = ("moc_", "qrc_", "ui_", "mocs_compilation")


def normalize_uri(uri: str) -> str:
    value = unquote(uri.strip())
    if value.startswith("file:"):
        parsed = urlparse(value)
        value = unquote(parsed.path)
    value = value.replace("\\", "/")
    while value.startswith("./"):
        value = value[2:]
    marker = "/cpp/"
    idx = value.find(marker)
    if idx != -1 and not value.startswith("cpp/"):
        value = value[idx + 1 :]
    return value.lstrip("/")


def is_ignored(uri: str) -> bool:
    path = normalize_uri(uri)
    if not path:
        return False
    posix = PurePosixPath(path)
    parts = posix.parts
    if "_autogen" in parts or any(part.endswith("_autogen") for part in parts):
        return True
    name = posix.name
    if name.startswith(GENERATED_NAME_PREFIXES):
        return True
    for prefix in IGNORE_PREFIXES:
        if path == prefix.rstrip("/") or path.startswith(prefix):
            return True
    if path.startswith("cpp/build-"):
        return True
    return False


def primary_uri(result: dict[str, Any]) -> str:
    locations = result.get("locations") or []
    if not locations:
        return ""
    physical = locations[0].get("physicalLocation") or {}
    artifact = physical.get("artifactLocation") or {}
    return str(artifact.get("uri") or "")


def filter_sarif(document: dict[str, Any]) -> tuple[dict[str, Any], int, int]:
    kept = 0
    dropped = 0
    for run in document.get("runs") or []:
        original = list(run.get("results") or [])
        filtered: list[dict[str, Any]] = []
        for result in original:
            uri = primary_uri(result)
            if uri and is_ignored(uri):
                dropped += 1
                continue
            filtered.append(result)
            kept += 1
        run["results"] = filtered
    return document, kept, dropped


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(f"usage: {argv[0]} SARIF_DIR_OR_FILE", file=sys.stderr)
        return 2

    target = Path(argv[1])
    files = [target] if target.is_file() else sorted(target.rglob("*.sarif"))
    if not files:
        print(f"no SARIF files found under {target}", file=sys.stderr)
        return 1

    total_kept = 0
    total_dropped = 0
    for path in files:
        document = json.loads(path.read_text(encoding="utf-8"))
        document, kept, dropped = filter_sarif(document)
        path.write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
        print(f"{path}: kept {kept} result(s), dropped {dropped} vendored/generated result(s)")
        total_kept += kept
        total_dropped += dropped

    print(f"SARIF filter totals: kept {total_kept}, dropped {total_dropped}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
