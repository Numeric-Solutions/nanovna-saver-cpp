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

"""Check that documented UI names exist in the C++ sources.

Convention
----------
``docs/USER_GUIDE.md`` and ``cpp/README.md`` mark user-visible control names
with Markdown **bold**. Status and error messages are written in quotes
(``"..."`` or ``“...”``). ``code`` spans are shortcuts, values, and
identifiers and are not treated as UI names.

Each extracted name must match a string literal under ``cpp/src`` after
normalizing Qt accelerators (``&``), trailing ellipsis, form-label colons,
and whitespace. ``Menu → Item`` / ``Menu > Item`` paths are checked one
part at a time. Qt ``%1`` placeholders and guide placeholders such as
``<Trace>`` are wildcards. Quoted messages must match a source string
exactly, aside from those placeholders and wrapped whitespace.

Legitimate non-UI terms belong in ``scripts/doc_names_allowlist.txt``.
"""

from __future__ import annotations

import argparse
import html
import re
import sys
from dataclasses import dataclass
from pathlib import Path

# QDialogButtonBox standard labels are user-visible even when the C++ code
# does not repeat the English string. Qt's English "OK" is the on-screen text.
QT_STANDARD_BUTTONS = (
    "OK",
    "Cancel",
    "Close",
    "Apply",
    "Reset",
    "Yes",
    "No",
    "Abort",
    "Retry",
    "Ignore",
    "Help",
    "Open",
    "Save",
    "Discard",
    "Restore Defaults",
)

DOC_FILES = (
    Path("docs/USER_GUIDE.md"),
    Path("cpp/README.md"),
)

SOURCE_SUFFIXES = {".cpp", ".hpp", ".h", ".ui", ".cc", ".cxx"}

BOLD_RE = re.compile(r"\*\*(.+?)\*\*", re.DOTALL)
QUOTE_RE = re.compile(r"[\"“](.+?)[\"”]", re.DOTALL)
FENCE_RE = re.compile(r"```.*?```", re.DOTALL)
INLINE_CODE_RE = re.compile(r"`[^`]*`")
PATH_SPLIT_RE = re.compile(r"\s*(?:→|->|▸|>)\s*")
PLACEHOLDER_RE = re.compile(r"<[^>]+>")
QT_PLACEHOLDER_RE = re.compile(r"%(\d+|n)")
ELLIPSIS_RE = re.compile(r"(?:\.\.\.|…)$")
ACCEL_RE = re.compile(r"&(?!&)")


@dataclass(frozen=True)
class DocName:
    path: Path
    line: int
    text: str
    kind: str  # "name" or "message"


@dataclass(frozen=True)
class CodeIndex:
    ui_exact: set[str]
    message_exact: set[str]
    ui_patterns: list[re.Pattern[str]]
    message_patterns: list[re.Pattern[str]]


def repo_root_from(start: Path) -> Path:
    here = start.resolve()
    for candidate in (here, *here.parents):
        if (candidate / "cpp" / "src").is_dir() and (candidate / "docs").is_dir():
            return candidate
    raise SystemExit("check_doc_names.py: could not find repository root")


def collapse_ws(text: str) -> str:
    return re.sub(r"\s+", " ", text).strip()


def strip_accelerators(text: str) -> str:
    return ACCEL_RE.sub("", text).replace("&&", "&")


def normalize_ui_name(text: str) -> str:
    text = html.unescape(text)
    text = text.replace("\\|", "|")
    text = collapse_ws(text)
    text = strip_accelerators(text)
    text = text.rstrip(" ▸►")
    text = ELLIPSIS_RE.sub("", text).strip()
    if text.endswith(":"):
        text = text[:-1].rstrip()
    return text


def normalize_message(text: str) -> str:
    text = html.unescape(text)
    text = collapse_ws(text)
    text = strip_accelerators(text)
    return text


def has_literal_text(text: str) -> bool:
    """Reject strings that are only Qt placeholders, which would match anything."""
    leftover = QT_PLACEHOLDER_RE.sub("", text)
    leftover = re.sub(r"[\s:.\-—–/|]+", "", leftover)
    return bool(leftover)


def literal_alnum_count(text: str) -> int:
    return sum(1 for ch in QT_PLACEHOLDER_RE.sub("", text) if ch.isalnum())


def code_to_regex(text: str, *, strip_ellipsis: bool) -> re.Pattern[str]:
    normalized = normalize_ui_name(text) if strip_ellipsis else normalize_message(text)
    # Short literals such as "M%1" must not let ".+" swallow unrelated phrases.
    wildcard = r"\S+" if literal_alnum_count(normalized) < 3 else ".+"
    parts: list[str] = []
    last = 0
    for match in QT_PLACEHOLDER_RE.finditer(normalized):
        parts.append(re.escape(normalized[last : match.start()]))
        parts.append(wildcard)
        last = match.end()
    parts.append(re.escape(normalized[last:]))
    return re.compile("^" + "".join(parts) + "$")


def doc_probe(text: str, *, message: bool) -> str:
    normalized = normalize_message(text) if message else normalize_ui_name(text)
    return PLACEHOLDER_RE.sub("PLACEHOLDER", normalized)


def load_allowlist(path: Path) -> dict[str, str]:
    entries: dict[str, str] = {}
    if not path.is_file():
        return entries
    for lineno, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if "#" not in line:
            raise SystemExit(f"{path}:{lineno}: allowlist entry needs a # reason")
        name, reason = line.split("#", 1)
        name = collapse_ws(name)
        reason = reason.strip()
        if not name or not reason:
            raise SystemExit(f"{path}:{lineno}: allowlist entry needs a name and a # reason")
        entries[normalize_ui_name(name)] = reason
        entries[normalize_message(name)] = reason
    return entries


def _skip_cpp_comment_or_string(src: str, i: int) -> tuple[int, str | None]:
    """Return (next_index, literal_or_None). literal is set when a string ends."""
    n = len(src)
    if src.startswith("//", i):
        nl = src.find("\n", i)
        return (n if nl < 0 else nl, None)
    if src.startswith("/*", i):
        end = src.find("*/", i + 2)
        return (n if end < 0 else end + 2, None)
    # Raw string: R"delim(...)delim"
    if src[i] == "R" and i + 1 < n and src[i + 1] == '"':
        delim_end = src.find("(", i + 2)
        if delim_end < 0:
            return (n, None)
        delim = src[i + 2 : delim_end]
        closer = ")" + delim + '"'
        end = src.find(closer, delim_end + 1)
        if end < 0:
            return (n, src[delim_end + 1 :])
        return (end + len(closer), src[delim_end + 1 : end])
    prefix_len = 0
    if src.startswith(("u8\"", "U\"", "u\"", "L\""), i):
        prefix_len = 3 if src.startswith("u8\"", i) else 2
    elif src[i] == '"':
        prefix_len = 1
    if prefix_len:
        j = i + prefix_len
        chars: list[str] = []
        while j < n:
            ch = src[j]
            if ch == "\\":
                if j + 1 >= n:
                    break
                esc = src[j + 1]
                mapping = {
                    "n": "\n",
                    "t": "\t",
                    "r": "\r",
                    "\\": "\\",
                    '"': '"',
                    "'": "'",
                    "0": "\0",
                }
                if esc in mapping:
                    chars.append(mapping[esc])
                    j += 2
                    continue
                if esc == "x":
                    hexdigits = re.match(r"[0-9A-Fa-f]{1,2}", src[j + 2 :])
                    if hexdigits:
                        chars.append(chr(int(hexdigits.group(0), 16)))
                        j += 2 + len(hexdigits.group(0))
                        continue
                chars.append(esc)
                j += 2
                continue
            if ch == '"':
                return (j + 1, "".join(chars))
            chars.append(ch)
            j += 1
        return (n, "".join(chars))
    return (i + 1, None)


def extract_cpp_strings(src: str) -> list[str]:
    strings: list[str] = []
    i = 0
    n = len(src)
    pending: str | None = None
    while i < n:
        ch = src[i]
        if ch in "\"RruUL/" or src.startswith(("u8\"",), i):
            next_i, literal = _skip_cpp_comment_or_string(src, i)
            if literal is not None:
                if pending is None:
                    pending = literal
                else:
                    pending += literal
                i = next_i
                # Adjacent concatenation: "foo" "bar"
                k = i
                while k < n and src[k] in " \t\r\n":
                    k += 1
                if k < n and (src[k] == '"' or src.startswith(("u8\"", "U\"", "u\"", "L\"", "R\""), k)):
                    i = k
                    continue
                strings.append(pending)
                pending = None
                continue
            if next_i != i + 1 or ch == "/":
                i = next_i
                continue
        if pending is not None:
            strings.append(pending)
            pending = None
        i += 1
    if pending is not None:
        strings.append(pending)
    return strings


def extract_ui_xml_strings(src: str) -> list[str]:
    return [html.unescape(m) for m in re.findall(r"<string[^>]*>([^<]*)</string>", src)]


def collect_code_strings(src_root: Path) -> CodeIndex:
    raw: set[str] = set(QT_STANDARD_BUTTONS)
    for path in sorted(src_root.rglob("*")):
        if path.suffix.lower() not in SOURCE_SUFFIXES or not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        if path.suffix.lower() == ".ui":
            raw.update(extract_ui_xml_strings(text))
        else:
            raw.update(extract_cpp_strings(text))
    ui_exact: set[str] = set()
    message_exact: set[str] = set()
    ui_patterns: list[re.Pattern[str]] = []
    message_patterns: list[re.Pattern[str]] = []
    for item in raw:
        if not item or not item.strip() or not has_literal_text(item):
            continue
        ui_exact.add(normalize_ui_name(item))
        message_exact.add(normalize_message(item))
        if QT_PLACEHOLDER_RE.search(item):
            ui_patterns.append(code_to_regex(item, strip_ellipsis=True))
            message_patterns.append(code_to_regex(item, strip_ellipsis=False))
    return CodeIndex(ui_exact, message_exact, ui_patterns, message_patterns)


def _line_of(text: str, index: int) -> int:
    return text.count("\n", 0, index) + 1


def _mask_fences_and_code(text: str) -> str:
    def blank(match: re.Match[str]) -> str:
        return re.sub(r"[^\n]", " ", match.group(0))

    masked = FENCE_RE.sub(blank, text)
    return INLINE_CODE_RE.sub(blank, masked)


def extract_doc_names(path: Path, text: str) -> list[DocName]:
    names: list[DocName] = []
    masked = _mask_fences_and_code(text)
    for match in BOLD_RE.finditer(masked):
        body = collapse_ws(html.unescape(match.group(1).replace("\\|", "|")))
        if body:
            names.append(DocName(path, _line_of(text, match.start()), body, "name"))
    # Quoted messages: search the original text so quotes inside code spans
    # stay ignored by masking, but keep line numbers from the source.
    quote_src = _mask_fences_and_code(text)
    for match in QUOTE_RE.finditer(quote_src):
        body = collapse_ws(html.unescape(match.group(1)))
        if body:
            names.append(DocName(path, _line_of(text, match.start()), body, "message"))
    return names


def split_path(name: str) -> list[str]:
    parts = [p.strip() for p in PATH_SPLIT_RE.split(name) if p.strip()]
    return parts or [name]


def matches_code(probe: str, index: CodeIndex, *, message: bool) -> bool:
    if not probe:
        return True
    exact = index.message_exact if message else index.ui_exact
    if probe in exact:
        return True
    patterns = index.message_patterns if message else index.ui_patterns
    return any(pattern.fullmatch(probe) for pattern in patterns)


def name_found(entry: DocName, index: CodeIndex, allowlist: dict[str, str]) -> bool:
    message = entry.kind == "message"
    whole = normalize_message(entry.text) if message else normalize_ui_name(entry.text)
    if whole in allowlist or entry.text in allowlist:
        return True
    parts = [entry.text] if message else split_path(entry.text)
    for part in parts:
        key = normalize_message(part) if message else normalize_ui_name(part)
        if key in allowlist:
            continue
        probe = doc_probe(part, message=message)
        if not matches_code(probe, index, message=message):
            return False
    return True


def check_docs(
    root: Path,
    doc_paths: list[Path],
    src_root: Path,
    allowlist_path: Path,
) -> list[str]:
    allowlist = load_allowlist(allowlist_path)
    index = collect_code_strings(src_root)
    misses: list[str] = []
    for doc in doc_paths:
        if not doc.is_file():
            misses.append(f"{doc}: file not found")
            continue
        text = doc.read_text(encoding="utf-8")
        try:
            rel = doc.resolve().relative_to(root.resolve())
        except ValueError:
            rel = doc
        for entry in extract_doc_names(rel, text):
            if not name_found(entry, index, allowlist):
                misses.append(f"{entry.path}:{entry.line}: {entry.text}: not found in cpp/src")
    return misses


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=None, help="Repository root")
    parser.add_argument("--src", type=Path, default=None, help="C++ source root")
    parser.add_argument("--allowlist", type=Path, default=None, help="Allowlist file")
    parser.add_argument(
        "--doc",
        action="append",
        type=Path,
        default=None,
        help="Markdown file to check (repeatable)",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    root = args.root.resolve() if args.root else repo_root_from(Path(__file__).resolve().parent)
    src_root = (args.src if args.src else root / "cpp" / "src").resolve()
    allowlist = (
        args.allowlist if args.allowlist else root / "scripts" / "doc_names_allowlist.txt"
    ).resolve()
    if args.doc:
        docs = [p if p.is_absolute() else root / p for p in args.doc]
    else:
        docs = [root / rel for rel in DOC_FILES]
    misses = check_docs(root, docs, src_root, allowlist)
    if misses:
        for line in misses:
            print(line)
        print(f"{len(misses)} documented name(s) not found in cpp/src", file=sys.stderr)
        return 1
    print("All documented UI names were found in cpp/src")
    return 0


if __name__ == "__main__":
    sys.exit(main())
