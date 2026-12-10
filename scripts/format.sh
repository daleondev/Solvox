#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
ORIGINAL_PWD="${PWD}"

mode="check"

usage() {
    cat <<'EOF'
Usage: scripts/format.sh [--check | --fix] [--] [file ...]
EOF
}

if (( $# > 0 )) && [[ "$1" == "--check" || "$1" == "--fix" ]]; then
    mode="${1#--}"
    shift
fi
if (( $# > 0 )) && [[ "$1" == "--" ]]; then
    shift
elif (( $# > 0 )) && [[ "$1" == "-h" || "$1" == "--help" ]]; then
    usage
    exit 0
fi

resolved_args=()
for file in "$@"; do
    if [[ "${file}" == /* ]]; then
        resolved_args+=("${file}")
    else
        resolved_args+=("$(realpath -m -- "${ORIGINAL_PWD}/${file}")")
    fi
done
cd "${REPO_ROOT}"

clang_files=()
cmake_files=()
if (( $# == 0 )); then
    exec {clang_fd}< <(
        git ls-files -z -- \
            "*.c" "*.cc" "*.cpp" "*.cxx" "*.h" "*.hh" "*.hpp" "*.hxx" "*.cu" "*.cuh"
    )
    clang_pid=$!
    mapfile -d "" -t clang_files <&"${clang_fd}"
    wait "${clang_pid}"
    exec {clang_fd}<&-

    exec {cmake_fd}< <(
        git ls-files -z -- \
            "CMakeLists.txt" ":(glob)**/CMakeLists.txt" ":(glob)**/*.cmake"
    )
    cmake_pid=$!
    mapfile -d "" -t cmake_files <&"${cmake_fd}"
    wait "${cmake_pid}"
    exec {cmake_fd}<&-
    if (( ${#clang_files[@]} == 0 )); then
        echo "No tracked C/C++/CUDA files found" >&2
        exit 1
    fi
    if (( ${#cmake_files[@]} == 0 )); then
        echo "No tracked CMake files found" >&2
        exit 1
    fi
else
    for file in "${resolved_args[@]}"; do
        case "$(basename -- "${file}")" in
            CMakeLists.txt)
                cmake_files+=("${file}")
                ;;
            *)
                case "${file}" in
                    *.c|*.cc|*.cpp|*.cxx|*.h|*.hh|*.hpp|*.hxx|*.cu|*.cuh)
                        clang_files+=("${file}")
                        ;;
                    *.cmake)
                        cmake_files+=("${file}")
                        ;;
                    *)
                        echo "Unsupported formatting file: ${file}" >&2
                        exit 2
                        ;;
                esac
                ;;
        esac
    done
fi

if (( ${#clang_files[@]} > 0 )); then
    if [[ "${mode}" == "check" ]]; then
        clang-format --dry-run --Werror "${clang_files[@]}"
    else
        clang-format -i "${clang_files[@]}"
    fi
fi
if (( ${#cmake_files[@]} > 0 )); then
    if [[ "${mode}" == "check" ]]; then
        cmake-format --check "${cmake_files[@]}"
    else
        cmake-format -i "${cmake_files[@]}"
    fi
fi
