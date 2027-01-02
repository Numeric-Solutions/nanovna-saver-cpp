#!/usr/bin/env bash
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

set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(CDPATH= cd -- "${script_dir}/.." && pwd)"

mode="changed"
build_dir="${repo_root}/cpp/build"
base_ref="${CLANG_TIDY_BASE_REF:-origin/main}"
report_path=""
clang_tidy_bin="${CLANG_TIDY:-}"
jobs="${CLANG_TIDY_JOBS:-}"
required_major="${CLANG_TIDY_REQUIRED_MAJOR:-18}"
file_timeout="${CLANG_TIDY_FILE_TIMEOUT:-600}"

usage() {
    cat <<'EOF'
Usage: scripts/clang_tidy.sh [changed|full] [options]

Run the curated clang-tidy baseline on cpp/src and cpp/tests.

Modes:
  changed   Fail on findings in lines added or changed versus the merge
            base with origin/main (default). Existing backlog is ignored.
            Local mode diffs the working tree against that merge base and
            treats untracked cpp/src and cpp/tests sources as fully changed.
  full      Print every finding in our C++ sources. Does not fail unless
            --fail-on-findings is set.

Options:
  --build-dir PATH     CMake build directory with compile_commands.json
                       (default: cpp/build)
  --base-ref REF       Git ref used as the changed-mode merge base
                       (default: origin/main, or CLANG_TIDY_BASE_REF)
  --report PATH        Write the full-repo report to PATH
  --clang-tidy PATH    clang-tidy binary (default: clang-tidy-18, then
                       clang-tidy)
  --jobs N             Parallel clang-tidy jobs (default: nproc)
  --fail-on-findings   In full mode, exit 1 when any finding is reported
  -h, --help           Show this help

Each file is limited to CLANG_TIDY_FILE_TIMEOUT seconds (default: 600).

A header change is analyzed only when a translation unit in
compile_commands.json includes that header. A changed .cpp that is missing
from the compile database is reported as a warning.

The compile database must come from a configured CMake build, for example:

  cmake -S cpp -B cpp/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  cmake --build cpp/build
  ./scripts/clang_tidy.sh changed
EOF
}

die() {
    printf 'scripts/clang_tidy.sh: %s\n' "$1" >&2
    exit 1
}

while (($# > 0)); do
    case "$1" in
    changed | full)
        mode="$1"
        shift
        ;;
    --build-dir)
        [[ $# -ge 2 ]] || die "--build-dir requires a path"
        build_dir="$2"
        shift 2
        ;;
    --base-ref)
        [[ $# -ge 2 ]] || die "--base-ref requires a git ref"
        base_ref="$2"
        shift 2
        ;;
    --report)
        [[ $# -ge 2 ]] || die "--report requires a path"
        report_path="$2"
        shift 2
        ;;
    --clang-tidy)
        [[ $# -ge 2 ]] || die "--clang-tidy requires a path"
        clang_tidy_bin="$2"
        shift 2
        ;;
    --jobs)
        [[ $# -ge 2 ]] || die "--jobs requires a number"
        jobs="$2"
        shift 2
        ;;
    --fail-on-findings)
        fail_on_findings=1
        shift
        ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        die "unknown option: $1 (try --help)"
        ;;
    esac
done

fail_on_findings="${fail_on_findings:-0}"

if [[ -z "${clang_tidy_bin}" ]]; then
    if command -v clang-tidy-18 >/dev/null 2>&1; then
        clang_tidy_bin="$(command -v clang-tidy-18)"
    elif command -v clang-tidy >/dev/null 2>&1; then
        clang_tidy_bin="$(command -v clang-tidy)"
    else
        die "clang-tidy not found (install clang-tidy-18 or set CLANG_TIDY)"
    fi
fi

if [[ ! -x "${clang_tidy_bin}" ]] && ! command -v "${clang_tidy_bin}" >/dev/null 2>&1; then
    die "clang-tidy binary is not executable: ${clang_tidy_bin}"
fi

tidy_version="$("${clang_tidy_bin}" --version)"
if [[ "${tidy_version}" != *"LLVM version ${required_major}."* && "${tidy_version}" != *"clang-tidy version ${required_major}."* ]]; then
    die "expected clang-tidy ${required_major}.x, got: ${tidy_version}"
fi

# Clang 18 on Ubuntu can pick a newer GCC install dir than the libstdc++
# headers that are actually present. Point it at the g++ that built the tree.
gcc_install_dir=""
if command -v g++ >/dev/null 2>&1; then
    gcc_install_dir="$(dirname "$(g++ -print-libgcc-file-name)")"
fi

if [[ "${build_dir}" != /* ]]; then
    build_dir="${PWD}/${build_dir}"
fi
compile_commands="${build_dir}/compile_commands.json"
if [[ ! -f "${compile_commands}" ]]; then
    die "missing ${compile_commands}; configure CMake with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON and build once so moc/autogen headers exist"
fi

if [[ -z "${jobs}" ]]; then
    jobs="$(nproc 2>/dev/null || printf '2')"
fi

if [[ -z "${report_path}" ]]; then
    report_path="${build_dir}/clang-tidy-full.txt"
fi

# Drop a stale local report so a failed run cannot look current.
rm -f "${report_path}"

python3 - "${repo_root}" "${compile_commands}" "${clang_tidy_bin}" "${jobs}" \
    "${mode}" "${base_ref}" "${report_path}" "${fail_on_findings}" \
    "${gcc_install_dir}" "${file_timeout}" <<'PY'
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

repo_root = Path(sys.argv[1]).resolve()
compile_commands = Path(sys.argv[2]).resolve()
clang_tidy = sys.argv[3]
jobs = max(1, int(sys.argv[4]))
mode = sys.argv[5]
base_ref = sys.argv[6]
report_path = Path(sys.argv[7])
fail_on_findings = sys.argv[8] == "1"
gcc_install_dir = sys.argv[9] if len(sys.argv) > 9 else ""
file_timeout = max(1, int(sys.argv[10])) if len(sys.argv) > 10 else 600

FINDING_RE = re.compile(
    r"^(?P<file>.*?):(?P<line>\d+):(?P<col>\d+): "
    r"(?P<severity>warning|error): (?P<message>.*) \[(?P<check>[^\]]+)\]\s*$"
)
HUNK_RE = re.compile(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@")
SOURCE_SUFFIXES = {".cpp", ".cc", ".cxx", ".hpp", ".h", ".hh"}
IMPL_SUFFIXES = {".cpp", ".cc", ".cxx"}


def is_our_source(path: Path) -> bool:
    try:
        rel = path.resolve().relative_to(repo_root)
    except ValueError:
        return False
    parts = rel.parts
    if len(parts) < 2 or parts[0] != "cpp":
        return False
    if parts[1] not in {"src", "tests"}:
        return False
    if path.suffix not in SOURCE_SUFFIXES:
        return False
    if any(part.endswith("_autogen") or part == "third_party" for part in parts):
        return False
    name = path.name
    if name.startswith("moc_") or name.startswith("qrc_") or name.startswith("mocs_compilation"):
        return False
    return True


def load_translation_units() -> list[Path]:
    entries = json.loads(compile_commands.read_text())
    units = []
    seen = set()
    for entry in entries:
        raw = Path(entry["file"])
        if not raw.is_absolute():
            raw = Path(entry.get("directory", compile_commands.parent)) / raw
        path = raw.resolve()
        if path.suffix not in IMPL_SUFFIXES:
            continue
        if not is_our_source(path):
            continue
        if path in seen:
            continue
        seen.add(path)
        units.append(path)
    units.sort()
    if not units:
        raise SystemExit("scripts/clang_tidy.sh: no cpp/src or cpp/tests translation units in compile_commands.json")
    return units


def run_tidy(path: Path) -> tuple[Path, int, str]:
    cmd = [
        clang_tidy,
        "-p",
        str(compile_commands.parent),
        "--quiet",
        "--extra-arg=-Qunused-arguments",
    ]
    if gcc_install_dir:
        cmd.append(f"--extra-arg=--gcc-install-dir={gcc_install_dir}")
    cmd.append(str(path))
    try:
        proc = subprocess.run(
            cmd,
            cwd=repo_root,
            capture_output=True,
            text=True,
            timeout=file_timeout,
        )
    except subprocess.TimeoutExpired as exc:
        output = ((exc.stdout or "") + (exc.stderr or "")).strip()
        return path, 124, f"timed out after {file_timeout}s\n{output}"
    output = (proc.stdout or "") + (proc.stderr or "")
    return path, proc.returncode, output


def parse_findings(text: str) -> list[dict]:
    findings = []
    seen = set()
    for raw_line in text.splitlines():
        match = FINDING_RE.match(raw_line)
        if not match:
            continue
        file_path = Path(match.group("file"))
        if not file_path.is_absolute():
            file_path = (repo_root / file_path).resolve()
        else:
            file_path = file_path.resolve()
        if not is_our_source(file_path):
            continue
        key = (
            str(file_path),
            int(match.group("line")),
            int(match.group("col")),
            match.group("check"),
            match.group("message"),
        )
        if key in seen:
            continue
        seen.add(key)
        findings.append(
            {
                "file": file_path,
                "rel": str(file_path.relative_to(repo_root)),
                "line": int(match.group("line")),
                "col": int(match.group("col")),
                "severity": match.group("severity"),
                "message": match.group("message"),
                "check": match.group("check").split(",")[0],
                "text": raw_line,
            }
        )
    findings.sort(key=lambda item: (item["rel"], item["line"], item["col"], item["check"]))
    return findings


def git_output(args: list[str]) -> str:
    proc = subprocess.run(
        ["git", *args],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        raise SystemExit(
            f"scripts/clang_tidy.sh: git {' '.join(args)} failed:\n{proc.stderr}"
        )
    return proc.stdout


def git_ok(args: list[str]) -> bool:
    proc = subprocess.run(
        ["git", *args],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=False,
    )
    return proc.returncode == 0


def resolve_base_ref(ref: str) -> str:
    if git_ok(["cat-file", "-e", f"{ref}^{{commit}}"]):
        return ref
    if git_ok(["cat-file", "-e", "HEAD^1^{commit}"]):
        print(
            f"scripts/clang_tidy.sh: base {ref} is missing; falling back to HEAD^1",
            flush=True,
        )
        return "HEAD^1"
    raise SystemExit(f"scripts/clang_tidy.sh: base {ref} is not a valid commit")


def merge_base(ref: str) -> str:
    resolved = resolve_base_ref(ref)
    return git_output(["merge-base", "HEAD", resolved]).strip()


def parse_diff(diff: str) -> dict[str, set[int]]:
    changed: dict[str, set[int]] = defaultdict(set)
    current = None
    for line in diff.splitlines():
        if line.startswith("+++ "):
            path = line[4:]
            if path == "/dev/null":
                current = None
            elif path.startswith("b/"):
                current = path[2:]
            else:
                current = path
            continue
        if not line.startswith("@@") or current is None:
            continue
        match = HUNK_RE.match(line)
        if not match:
            continue
        start = int(match.group(1))
        count = int(match.group(2)) if match.group(2) is not None else 1
        if count > 0:
            changed[current].update(range(start, start + count))
    return changed


def add_untracked(changed: dict[str, set[int]]) -> None:
    listing = git_output(
        ["ls-files", "--others", "--exclude-standard", "--", "cpp/src", "cpp/tests"]
    )
    for rel in listing.splitlines():
        path = repo_root / rel
        if not path.is_file() or path.suffix not in SOURCE_SUFFIXES:
            continue
        text = path.read_text(errors="replace")
        line_count = len(text.splitlines())
        if text and not text.endswith("\n"):
            line_count = max(line_count, 1)
        if line_count:
            changed[rel].update(range(1, line_count + 1))


def changed_lines(base: str) -> dict[str, set[int]]:
    # One working-tree diff against the merge base keeps line numbers aligned
    # with clang-tidy, including uncommitted local edits.
    diff = git_output(
        [
            "diff",
            "-U0",
            "--no-ext-diff",
            "--src-prefix=a/",
            "--dst-prefix=b/",
            base,
            "--",
            "cpp/src",
            "cpp/tests",
        ]
    )
    changed = parse_diff(diff)
    add_untracked(changed)
    return changed


def write_report(
    findings: list[dict],
    units: list[Path],
    version: str,
    failures: list[tuple[str, int, str]],
    warnings: list[str],
) -> str:
    counts = Counter(item["check"] for item in findings)
    lines = [
        "NanoVNA-Saver clang-tidy full report",
        version.strip(),
        f"translation units: {len(units)}",
        f"findings: {len(findings)}",
    ]
    if failures:
        lines.append("INCOMPLETE: clang-tidy failed on one or more files")
    lines.extend(["", "Counts per check:"])
    if counts:
        for check, count in sorted(counts.items(), key=lambda pair: (-pair[1], pair[0])):
            lines.append(f"  {count:5d}  {check}")
    else:
        lines.append("  (none)")
    if warnings:
        lines.extend(["", "Warnings:"])
        lines.extend(f"  {item}" for item in warnings)
    if failures:
        lines.extend(["", "Failures:"])
        for rel, code, output in failures:
            lines.append(f"  {rel}: exit {code}")
            for raw in output.strip().splitlines()[:20]:
                lines.append(f"    {raw}")
    lines.extend(["", "Findings:"])
    if findings:
        for item in findings:
            lines.append(
                f"{item['rel']}:{item['line']}:{item['col']}: {item['severity']}: "
                f"{item['message']} [{item['check']}]"
            )
    else:
        lines.append("  (none)")
    text = "\n".join(lines) + "\n"
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(text)
    return text


units = load_translation_units()
unit_rels = {str(path.relative_to(repo_root)) for path in units}
version = subprocess.check_output([clang_tidy, "--version"], text=True)
print(f"clang-tidy: {clang_tidy}")
print(version.strip())
print(f"compile_commands: {compile_commands}")
print(f"translation units: {len(units)}")
print(f"jobs: {jobs}")
print(f"per-file timeout: {file_timeout}s")

changed = {}
base = ""
warnings: list[str] = []
if mode == "changed":
    base = merge_base(base_ref)
    changed = changed_lines(base)
    print(f"changed-mode merge base: {base} ({base_ref})")
    print(f"changed files: {len(changed)}")
    for rel in sorted(changed):
        path = repo_root / rel
        if path.suffix in IMPL_SUFFIXES and rel not in unit_rels:
            warning = (
                f"changed file {rel} is missing from compile_commands.json "
                "and was not analyzed"
            )
            warnings.append(warning)
            print(f"warning: {warning}")
    if any(Path(rel).suffix in {".h", ".hh", ".hpp"} for rel in changed):
        print(
            "note: a changed header is analyzed only when a compile_commands.json "
            "translation unit includes it"
        )
    if not changed:
        print("no changed C++ lines; running the backlog report only")

outputs = []
failures: list[tuple[str, int, str]] = []
with ThreadPoolExecutor(max_workers=jobs) as pool:
    futures = {pool.submit(run_tidy, path): path for path in units}
    done = 0
    for future in as_completed(futures):
        path, code, output = future.result()
        rel = str(path.relative_to(repo_root))
        if code != 0:
            failures.append((rel, code, output))
        else:
            outputs.append(output)
        done += 1
        if done == 1 or done == len(units) or done % 10 == 0:
            print(f"analyzed {done}/{len(units)}: {rel}", flush=True)

findings = parse_findings("\n".join(outputs))
report = write_report(findings, units, version, failures, warnings)
print(f"full report: {report_path}")
print(report, end="")

if failures:
    print("INCOMPLETE: clang-tidy failed on one or more files")
    raise SystemExit(1)

if mode == "full":
    if fail_on_findings and findings:
        raise SystemExit(1)
    raise SystemExit(0)

changed_findings = [
    item
    for item in findings
    if item["line"] in changed.get(item["rel"], set())
]
print(f"findings on changed lines: {len(changed_findings)}")
if changed_findings:
    print("clang-tidy findings on added or changed lines:")
    for item in changed_findings:
        print(
            f"{item['rel']}:{item['line']}:{item['col']}: {item['severity']}: "
            f"{item['message']} [{item['check']}]"
        )
    raise SystemExit(1)
print("no clang-tidy findings on added or changed lines")
PY
