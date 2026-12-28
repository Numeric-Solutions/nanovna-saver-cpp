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

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/.." && pwd)"

build_type="Release"
build_dir="${repo_root}/cpp/build"
do_clean=0
do_test=1
do_run=0
cli_qt_prefix=""

usage() {
    cat <<'EOF'
Usage: scripts/build.sh [options]

Configure, build, and test the NanoVNA Saver C++ / Qt 6 port.

Options:
  --release          Release build in cpp/build (default)
  --debug            Debug build in cpp/build-debug
  --clean            Remove the selected build directory before configuring
  --no-test          Skip ctest after the build
  --run              Launch the built application after build/test
  --qt-prefix PATH   Qt 6.12+ prefix (overrides QT_PREFIX / CMAKE_PREFIX_PATH)
  -h, --help         Show this help
EOF
}

die() {
    printf 'scripts/build.sh: %s\n' "$1" >&2
    exit 1
}

detect_qt_prefix() {
    if [[ -n "${cli_qt_prefix}" ]]; then
        printf '%s\n' "${cli_qt_prefix}"
        return
    fi
    if [[ -n "${QT_PREFIX:-}" ]]; then
        printf '%s\n' "${QT_PREFIX}"
        return
    fi
    if [[ -n "${CMAKE_PREFIX_PATH:-}" ]]; then
        printf '%s\n' "${CMAKE_PREFIX_PATH}"
        return
    fi

    local matches=()
    local candidate
    shopt -s nullglob
    for candidate in "${HOME}"/Qt/6.12.*/gcc_64; do
        if [[ -d "${candidate}" ]]; then
            matches+=("${candidate}")
        fi
    done
    shopt -u nullglob

    if ((${#matches[@]} > 0)); then
        printf '%s\n' "${matches[@]}" | sort -V | tail -n 1
        return
    fi
}

while (($# > 0)); do
    case "$1" in
    --release)
        build_type="Release"
        build_dir="${repo_root}/cpp/build"
        shift
        ;;
    --debug)
        build_type="Debug"
        build_dir="${repo_root}/cpp/build-debug"
        shift
        ;;
    --clean)
        do_clean=1
        shift
        ;;
    --no-test)
        do_test=0
        shift
        ;;
    --run)
        do_run=1
        shift
        ;;
    --qt-prefix)
        [[ $# -ge 2 ]] || die "--qt-prefix requires a path"
        cli_qt_prefix="$2"
        shift 2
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

if ((do_clean)); then
    rm -rf "${build_dir}"
fi

qt_prefix="$(detect_qt_prefix || true)"
cmake_args=(
    -S "${repo_root}/cpp"
    -B "${build_dir}"
    -G Ninja
    "-DCMAKE_BUILD_TYPE=${build_type}"
)
if [[ -n "${qt_prefix}" ]]; then
    cmake_args+=("-DCMAKE_PREFIX_PATH=${qt_prefix}")
fi

cmake "${cmake_args[@]}"
cmake --build "${build_dir}" --parallel

if ((do_test)); then
    QT_QPA_PLATFORM=offscreen ctest --test-dir "${build_dir}" --output-on-failure
fi

if ((do_run)); then
    exec "${build_dir}/nanovna-saver-cpp"
fi
