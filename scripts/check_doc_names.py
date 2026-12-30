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

Each extracted name must match a UI string under ``cpp/src`` after
normalizing Qt accelerators on the code side (``&File`` → ``File``,
``&&`` → ``&``), trailing ellipsis, form-label colons, and whitespace.
``Menu → Item`` / ``Menu ▸ Item`` paths are checked one part at a time.
Parent/child nesting is verified only when that parent is a menu whose
children are all string literals in ``addMenu`` / ``addAction``. Separate
bold names such as ``**Grid ▸** **Quit**`` are not nesting-checked. A path
whose parent is not a menu, or whose menu also receives a non-literal or
``%1`` child, is not rejected for nesting.

Qt ``%1`` placeholders are capture groups. A match is accepted only when
each captured part is itself a UI string literal in ``cpp/src``, a number,
or a guide placeholder such as ``<Trace>``. Marker labels from ``M%1``
accept only a numeric capture. Quoted messages follow the same rule.

``setObjectName`` arguments and QSettings keys/values are not UI strings.
Legitimate non-UI terms belong in ``scripts/doc_names_allowlist.txt``.
"""

from __future__ import annotations

import argparse
import html
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

# Qt supplies these QDialogButtonBox labels; the C++ sources do not repeat them.
QT_STANDARD_BUTTONS = ("OK", "Cancel", "Close")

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
PLACEHOLDER_RE = re.compile(r"^<[^>]+>$")
QT_PLACEHOLDER_RE = re.compile(r"%(\d+|n)")
ELLIPSIS_RE = re.compile(r"(?:\.\.\.|…)$")
NUMBER_RE = re.compile(r"^[+-]?(?:\d+(?:\.\d*)?|\.\d+)$")
ACCEL_RE = re.compile(r"&(?!&)")

MENU_ASSIGN_RE = re.compile(
    r"(?:auto\s*\*\s*|QMenu\s*\*\s*|QMenu\s+)?"
    r"([A-Za-z_][A-Za-z0-9_]*)\s*=\s*"
    r"(?:(?P<parent>[A-Za-z_][A-Za-z0-9_]*)\s*->\s*)?"
    r"(?:menuBar\(\)\s*->\s*)?"
    r"addMenu\(\s*(?:QStringLiteral\()?\s*\"(?P<title>(?:\\.|[^\"\\])*)\""
)
MENU_CALL_RE = re.compile(
    r"(?P<var>[A-Za-z_][A-Za-z0-9_]*)\s*->\s*"
    r"(?P<kind>addAction|addMenu)\(\s*"
    r"(?:QStringLiteral\s*\(\s*)?"
    r"(?:\"(?P<title>(?:\\.|[^\"\\])*)\")?"
)
MARKER_LABEL_RE = re.compile(r"^M%\d+$")


@dataclass(frozen=True)
class DocName:
    path: Path
    line: int
    text: str
    kind: str  # "name" or "message"


@dataclass
class CodeIndex:
    ui_exact: set[str] = field(default_factory=set)
    message_exact: set[str] = field(default_factory=set)
    ui_patterns: list[tuple[re.Pattern[str], bool]] = field(default_factory=list)
    message_patterns: list[tuple[re.Pattern[str], bool]] = field(default_factory=list)
    menu_children: dict[str, set[str]] = field(default_factory=dict)
    incomplete_menus: set[str] = field(default_factory=set)


def repo_root_from(start: Path) -> Path:
    here = start.resolve()
    for candidate in (here, *here.parents):
        if (candidate / "cpp" / "src").is_dir() and (candidate / "docs").is_dir():
            return candidate
    raise SystemExit("check_doc_names.py: could not find repository root")


def collapse_ws(text: str) -> str:
    return re.sub(r"\s+", " ", text).strip()


def strip_code_accelerators(text: str) -> str:
    return ACCEL_RE.sub("", text).replace("&&", "&")


def normalize_ui_name(text: str, *, code: bool) -> str:
    text = html.unescape(text)
    text = text.replace("\\|", "|")
    text = collapse_ws(text)
    if code:
        text = strip_code_accelerators(text)
    text = text.rstrip(" ▸►")
    text = ELLIPSIS_RE.sub("", text).strip()
    if text.endswith(":"):
        text = text[:-1].rstrip()
    return text


def normalize_message(text: str, *, code: bool) -> str:
    text = html.unescape(text)
    text = collapse_ws(text)
    if code:
        text = strip_code_accelerators(text)
    return text


def has_literal_text(text: str) -> bool:
    leftover = QT_PLACEHOLDER_RE.sub("", text)
    leftover = re.sub(r"[\s:.\-—–/|]+", "", leftover)
    return bool(leftover)


def code_to_regex(text: str, *, strip_ellipsis: bool) -> re.Pattern[str]:
    normalized = (
        normalize_ui_name(text, code=True) if strip_ellipsis else normalize_message(text, code=True)
    )
    parts: list[str] = []
    last = 0
    for match in QT_PLACEHOLDER_RE.finditer(normalized):
        parts.append(re.escape(normalized[last : match.start()]))
        parts.append("(.*?)")
        last = match.end()
    parts.append(re.escape(normalized[last:]))
    return re.compile("^" + "".join(parts) + "$")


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
        entries[normalize_ui_name(name, code=False)] = reason
        entries[normalize_message(name, code=False)] = reason
    return entries


def _decode_cpp_string(src: str, start: int) -> tuple[int, str]:
    """Decode a C++ string body starting after the opening quote. Return (end, text)."""
    n = len(src)
    j = start
    out = bytearray()
    while j < n:
        ch = src[j]
        if ch == '"':
            return j + 1, out.decode("utf-8", errors="replace")
        if ch != "\\":
            out.extend(ch.encode("utf-8"))
            j += 1
            continue
        if j + 1 >= n:
            break
        esc = src[j + 1]
        simple = {
            "n": b"\n",
            "t": b"\t",
            "r": b"\r",
            "a": b"\a",
            "b": b"\b",
            "f": b"\f",
            "v": b"\v",
            "\\": b"\\",
            '"': b'"',
            "'": b"'",
            "?": b"?",
        }
        if esc in simple:
            out.extend(simple[esc])
            j += 2
            continue
        if esc == "x":
            k = j + 2
            while k < n and src[k] in "0123456789abcdefABCDEF":
                k += 1
            if k == j + 2:
                out.extend(b"x")
                j += 2
                continue
            value = int(src[j + 2 : k], 16)
            # Keep the low bytes; UI strings use these as UTF-8 units.
            width = max(1, (value.bit_length() + 7) // 8)
            out.extend(value.to_bytes(width, "big"))
            j = k
            continue
        if esc in "01234567":
            k = j + 1
            while k < n and k < j + 4 and src[k] in "01234567":
                k += 1
            out.append(int(src[j + 1 : k], 8) & 0xFF)
            j = k
            continue
        if esc in "uU":
            width = 4 if esc == "u" else 8
            hexpart = src[j + 2 : j + 2 + width]
            if len(hexpart) == width and re.fullmatch(r"[0-9A-Fa-f]+", hexpart):
                out.extend(chr(int(hexpart, 16)).encode("utf-8"))
                j += 2 + width
                continue
        out.extend(esc.encode("utf-8"))
        j += 2
    return n, out.decode("utf-8", errors="replace")


def _skip_char_literal(src: str, i: int) -> int:
    n = len(src)
    j = i + 1
    while j < n:
        if src[j] == "\\":
            j += 2
            continue
        if src[j] == "'":
            return j + 1
        j += 1
    return n


def extract_cpp_strings_with_spans(src: str) -> list[tuple[int, int, str]]:
    """Return (start, end, decoded) for each string literal, skipping comments and chars."""
    found: list[tuple[int, int, str]] = []
    i = 0
    n = len(src)
    pending: str | None = None
    pending_start = 0
    while i < n:
        ch = src[i]
        nxt = src[i + 1] if i + 1 < n else ""
        if ch == "/" and nxt == "/":
            nl = src.find("\n", i)
            i = n if nl < 0 else nl
            continue
        if ch == "/" and nxt == "*":
            end = src.find("*/", i + 2)
            i = n if end < 0 else end + 2
            continue
        # Digit separators such as 1'000 are not character literals.
        if ch == "'" and i > 0 and src[i - 1].isdigit() and nxt.isdigit():
            i += 1
            continue
        # Character literal, including prefixes L'x' u'x' U'x' u8'x'.
        char_at = i
        if ch == "u" and src.startswith("u8'", i):
            char_at = i + 2
        elif ch in "LuU" and nxt == "'":
            char_at = i + 1
        if (char_at < n and src[char_at] == "'") and (
            char_at == i or ch in "LuU" or (ch == "u" and src.startswith("u8'", i))
        ):
            if pending is not None:
                found.append((pending_start, i, pending))
                pending = None
            i = _skip_char_literal(src, char_at)
            continue
        raw_at = i
        if ch == "u" and src.startswith('u8R"', i):
            raw_at = i + 2
        elif ch in "LuU" and src.startswith('R"', i + 1):
            raw_at = i + 1
        if raw_at < n and src.startswith('R"', raw_at):
            delim_end = src.find("(", raw_at + 2)
            if delim_end < 0:
                break
            delim = src[raw_at + 2 : delim_end]
            closer = ")" + delim + '"'
            end = src.find(closer, delim_end + 1)
            body = src[delim_end + 1 : n if end < 0 else end]
            lit_end = n if end < 0 else end + len(closer)
            if pending is None:
                pending = body
                pending_start = i
            else:
                pending += body
            i = lit_end
            k = i
            while k < n and src[k] in " \t\r\n":
                k += 1
            if k < n and _starts_string(src, k):
                i = k
                continue
            found.append((pending_start, i, pending))
            pending = None
            continue
        str_at = i
        if ch == "u" and src.startswith('u8"', i):
            str_at = i + 2
        elif ch in "LuU" and nxt == '"':
            str_at = i + 1
        if str_at < n and src[str_at] == '"' and (
            str_at == i or ch in "LuU" or (ch == "u" and src.startswith('u8"', i))
        ):
            end, body = _decode_cpp_string(src, str_at + 1)
            if pending is None:
                pending = body
                pending_start = i
            else:
                pending += body
            i = end
            k = i
            while k < n and src[k] in " \t\r\n":
                k += 1
            if k < n and _starts_string(src, k):
                i = k
                continue
            found.append((pending_start, i, pending))
            pending = None
            continue
        if pending is not None:
            found.append((pending_start, i, pending))
            pending = None
        i += 1
    if pending is not None:
        found.append((pending_start, n, pending))
    return found


def _starts_string(src: str, i: int) -> bool:
    if src[i] == '"':
        return True
    if src.startswith(('u8"', 'u8R"', 'R"'), i):
        return True
    return src[i] in "LuU" and i + 1 < len(src) and src[i + 1] in "\"R"


def _call_context(src: str, start: int) -> str:
    window = src[max(0, start - 80) : start]
    return window


def _is_excluded_occurrence(src: str, start: int) -> bool:
    window = _call_context(src, start)
    if re.search(r"setObjectName\s*\(\s*(?:QStringLiteral\s*\(\s*)?$", window):
        return True
    if re.search(
        r"(?:settings|sets)\s*(?:\.|->)\s*(?:setValue|value|contains)\s*\(\s*(?:QStringLiteral\s*\(\s*)?$",
        window,
    ):
        return True
    if re.search(r"QLatin1String\s*\(\s*$", window) and src[start:].startswith(
        ('"true"', '"false"', '"yes"', '"no"', '"1"', '"0"')
    ):
        return True
    return False


def strip_comments_keep_strings(src: str) -> str:
    """Replace comments with spaces so menu regexes do not see commented-out calls."""
    out: list[str] = []
    i = 0
    n = len(src)
    while i < n:
        if src[i] == "/" and i + 1 < n and src[i + 1] == "/":
            nl = src.find("\n", i)
            end = n if nl < 0 else nl
            out.append(" " * (end - i))
            i = end
            continue
        if src[i] == "/" and i + 1 < n and src[i + 1] == "*":
            end = src.find("*/", i + 2)
            end = n if end < 0 else end + 2
            out.append("".join("\n" if ch == "\n" else " " for ch in src[i:end]))
            i = end
            continue
        out.append(src[i])
        i += 1
    return "".join(out)


def extract_ui_xml_strings(src: str) -> list[str]:
    return [html.unescape(m) for m in re.findall(r"<string[^>]*>([^<]*)</string>", src)]


def _decode_menu_title(raw: str) -> str:
    # Menu titles in this tree are ordinary escaped string literals.
    return _decode_cpp_string('"' + raw + '"', 1)[1]


def collect_menu_children(sources: list[str]) -> tuple[dict[str, set[str]], set[str]]:
    children: dict[str, set[str]] = {}
    incomplete: set[str] = set()
    for src in sources:
        if "addMenu(" not in src and "addAction(" not in src:
            continue
        text = strip_comments_keep_strings(src)
        var_title: dict[str, str] = {}
        for match in MENU_ASSIGN_RE.finditer(text):
            title = normalize_ui_name(_decode_menu_title(match.group("title")), code=True)
            var_title[match.group(1)] = title
            parent_var = match.group("parent")
            if parent_var and parent_var in var_title:
                children.setdefault(var_title[parent_var], set()).add(title)
        for match in MENU_CALL_RE.finditer(text):
            var = match.group("var")
            if var not in var_title:
                continue
            menu_title = var_title[var]
            raw_title = match.group("title")
            if raw_title is None:
                incomplete.add(menu_title)
                continue
            decoded = _decode_menu_title(raw_title)
            if QT_PLACEHOLDER_RE.search(decoded):
                incomplete.add(menu_title)
                continue
            children.setdefault(menu_title, set()).add(normalize_ui_name(decoded, code=True))
    return children, incomplete


def collect_code_strings(src_root: Path) -> CodeIndex:
    kept: set[str] = set(QT_STANDARD_BUTTONS)
    sources: list[str] = []
    for path in sorted(src_root.rglob("*")):
        if path.suffix.lower() not in SOURCE_SUFFIXES or not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        sources.append(text)
        if path.suffix.lower() == ".ui":
            kept.update(extract_ui_xml_strings(text))
            continue
        seen_ui: set[str] = set()
        for start, _end, literal in extract_cpp_strings_with_spans(text):
            if not _is_excluded_occurrence(text, start):
                seen_ui.add(literal)
        kept.update(seen_ui)

    menu_children, incomplete_menus = collect_menu_children(sources)
    index = CodeIndex(menu_children=menu_children, incomplete_menus=incomplete_menus)
    for item in kept:
        if not item or not item.strip() or not has_literal_text(item):
            continue
        index.ui_exact.add(normalize_ui_name(item, code=True))
        index.message_exact.add(normalize_message(item, code=True))
        if QT_PLACEHOLDER_RE.search(item):
            numeric_only = bool(MARKER_LABEL_RE.fullmatch(normalize_ui_name(item, code=True)))
            index.ui_patterns.append((code_to_regex(item, strip_ellipsis=True), numeric_only))
            index.message_patterns.append((code_to_regex(item, strip_ellipsis=False), False))
    return index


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
    quote_src = BOLD_RE.sub(
        lambda match: re.sub(r"[^\n]", " ", match.group(0)),
        _mask_fences_and_code(text),
    )
    for match in QUOTE_RE.finditer(quote_src):
        body = collapse_ws(html.unescape(match.group(1)))
        if body:
            names.append(DocName(path, _line_of(text, match.start()), body, "message"))
    return names


def split_path(name: str) -> list[str]:
    held: list[str] = []

    def hold(match: re.Match[str]) -> str:
        held.append(match.group(0))
        return f"\x00{len(held) - 1}\x00"

    masked = re.sub(r"<[^>]+>", hold, name)
    parts = [p.strip() for p in PATH_SPLIT_RE.split(masked) if p.strip()]
    restored: list[str] = []
    for part in parts or [masked]:
        for index, value in enumerate(held):
            part = part.replace(f"\x00{index}\x00", value)
        restored.append(part)
    return restored


def capture_allowed(part: str, index: CodeIndex, *, message: bool, numeric_only: bool) -> bool:
    if not part:
        return False
    if NUMBER_RE.fullmatch(part):
        return True
    if numeric_only:
        return False
    if PLACEHOLDER_RE.fullmatch(part):
        return True
    exact = index.message_exact if message else index.ui_exact
    normalized = normalize_message(part, code=False) if message else normalize_ui_name(part, code=False)
    return normalized in exact or part in exact


def matches_code(probe: str, index: CodeIndex, *, message: bool) -> bool:
    if not probe:
        return True
    exact = index.message_exact if message else index.ui_exact
    if probe in exact:
        return True
    patterns = index.message_patterns if message else index.ui_patterns
    for pattern, numeric_only in patterns:
        matched = pattern.fullmatch(probe)
        if matched and all(
            capture_allowed(group, index, message=message, numeric_only=numeric_only)
            for group in matched.groups()
        ):
            return True
    return False


def path_nesting_error(parts: list[str], index: CodeIndex) -> str | None:
    normalized = [normalize_ui_name(part, code=False) for part in parts]
    for parent, child in zip(normalized, normalized[1:]):
        if parent in index.incomplete_menus:
            continue
        known = index.menu_children.get(parent)
        if known and child not in known:
            return f"{child} is not under menu {parent}"
    return None


def name_error(entry: DocName, index: CodeIndex, allowlist: dict[str, str]) -> str | None:
    message = entry.kind == "message"
    whole = (
        normalize_message(entry.text, code=False) if message else normalize_ui_name(entry.text, code=False)
    )
    if whole in allowlist or entry.text in allowlist:
        return None
    parts = [entry.text] if message else split_path(entry.text)
    for part in parts:
        key = (
            normalize_message(part, code=False) if message else normalize_ui_name(part, code=False)
        )
        if key in allowlist:
            continue
        if not matches_code(key, index, message=message):
            return "not found in cpp/src"
    if not message and len(parts) > 1:
        return path_nesting_error(parts, index)
    return None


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
            reason = name_error(entry, index, allowlist)
            if reason:
                misses.append(f"{entry.path}:{entry.line}: {entry.text}: {reason}")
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
        print(f"{len(misses)} documented name check failure(s)", file=sys.stderr)
        return 1
    print("All documented UI names were found in cpp/src")
    return 0


if __name__ == "__main__":
    sys.exit(main())
