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

build_type="Release"
build_dir="${repo_root}/cpp/build"
do_clean=0
do_test=1
do_run=0
do_sanitize=0
cli_qt_prefix=""
qt_prefix_required=0

usage() {
    cat <<'EOF'
Usage: scripts/build.sh [options]

Configure, build, and test the NanoVNA Saver C++ / Qt 6 port.

Options:
  --release          Release build in cpp/build (default)
  --debug            Debug build in cpp/build-debug
  --sanitize         Debug ASan+UBSan build in cpp/build-sanitize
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

canonicalize_dir() {
    local input="$1"
    if [[ -z "${input}" ]]; then
        return 1
    fi
    if [[ "${input}" != /* ]]; then
        input="${PWD}/${input}"
    fi
    if [[ ! -d "${input}" ]]; then
        return 1
    fi
    CDPATH= cd -- "${input}" && pwd
}

qt6_config_path() {
    printf '%s/lib/cmake/Qt6/Qt6Config.cmake\n' "$1"
}

require_qt_prefix() {
    local raw="$1"
    local label="$2"
    local resolved=""
    if ! resolved="$(canonicalize_dir "${raw}")"; then
        die "${label} does not exist or is not a directory: ${raw}"
    fi
    if [[ ! -f "$(qt6_config_path "${resolved}")" ]]; then
        die "${label} is missing $(qt6_config_path "${resolved}")"
    fi
    printf '%s\n' "${resolved}"
}

detect_optional_qt_prefix() {
    if [[ -n "${CMAKE_PREFIX_PATH:-}" ]]; then
        local first="${CMAKE_PREFIX_PATH%%:*}"
        local resolved=""
        if resolved="$(canonicalize_dir "${first}")" && [[ -f "$(qt6_config_path "${resolved}")" ]]; then
            printf '%s\n' "${resolved}"
            return
        fi
        printf '%s\n' "${CMAKE_PREFIX_PATH}"
        return
    fi

    local home_dir="${HOME:-}"
    if [[ -z "${home_dir}" ]]; then
        return
    fi

    local matches=()
    local candidate
    local resolved
    shopt -s nullglob
    for candidate in "${home_dir}"/Qt/6.12.*/gcc_64; do
        if resolved="$(canonicalize_dir "${candidate}")" && [[ -f "$(qt6_config_path "${resolved}")" ]]; then
            matches+=("${resolved}")
        fi
    done
    shopt -u nullglob

    if ((${#matches[@]} > 0)); then
        printf '%s\n' "${matches[@]}" | sort -V | tail -n 1
    fi
}

cached_qt6_dir() {
    local cache_file="${build_dir}/CMakeCache.txt"
    if [[ ! -f "${cache_file}" ]]; then
        return
    fi
    local line
    line="$(grep -E '^Qt6_DIR:' "${cache_file}" || true)"
    if [[ -n "${line}" ]]; then
        printf '%s\n' "${line#*=}"
    fi
}

while (($# > 0)); do
    case "$1" in
    --release)
        build_type="Release"
        build_dir="${repo_root}/cpp/build"
        do_sanitize=0
        shift
        ;;
    --debug)
        build_type="Debug"
        build_dir="${repo_root}/cpp/build-debug"
        do_sanitize=0
        shift
        ;;
    --sanitize)
        build_type="Debug"
        build_dir="${repo_root}/cpp/build-sanitize"
        do_sanitize=1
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
        [[ "$2" != -* ]] || die "--qt-prefix requires a path, not another flag: $2"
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

qt_prefix=""
if [[ -n "${cli_qt_prefix}" ]]; then
    qt_prefix_required=1
    qt_prefix="$(require_qt_prefix "${cli_qt_prefix}" "--qt-prefix")"
elif [[ -n "${QT_PREFIX:-}" ]]; then
    qt_prefix_required=1
    qt_prefix="$(require_qt_prefix "${QT_PREFIX}" "QT_PREFIX")"
else
    qt_prefix="$(detect_optional_qt_prefix || true)"
fi

cmake_args=(
    -S "${repo_root}/cpp"
    -B "${build_dir}"
    -G Ninja
    "-DCMAKE_BUILD_TYPE=${build_type}"
)
if ((do_sanitize)); then
    cmake_args+=("-DNANOVNA_ENABLE_SANITIZERS=ON")
    # CTest uses the per-test ENVIRONMENT set in cpp/tests/CMakeLists.txt.
    # These exports apply to --run of the instrumented application.
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:halt_on_error=1:abort_on_error=1:detect_stack_use_after_return=1:check_initialization_order=1}"
    export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:print_stacktrace=1}"
    export LSAN_OPTIONS="${LSAN_OPTIONS:-exitcode=23}"
fi
if [[ -n "${qt_prefix}" ]]; then
    cmake_args+=("-DCMAKE_PREFIX_PATH=${qt_prefix}")
    local_qt6_dir="${qt_prefix}/lib/cmake/Qt6"
    if [[ -f "${local_qt6_dir}/Qt6Config.cmake" ]]; then
        cached_dir="$(cached_qt6_dir || true)"
        if [[ -n "${cached_dir}" && "${cached_dir}" != "${local_qt6_dir}" ]]; then
            cmake_args+=("-UQt6_DIR")
        fi
        cmake_args+=("-DQt6_DIR=${local_qt6_dir}")
    elif ((qt_prefix_required)); then
        die "Qt prefix is missing ${local_qt6_dir}/Qt6Config.cmake"
    fi
fi

cmake "${cmake_args[@]}"
cmake --build "${build_dir}" --parallel

if ((do_test)); then
    QT_QPA_PLATFORM=offscreen ctest --test-dir "${build_dir}" --output-on-failure
fi

if ((do_run)); then
    exec "${build_dir}/nanovna-saver-cpp"
fi
