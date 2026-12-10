#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
cd "${REPO_ROOT}"

expected_llvm="19.1.1"
assert_no_qt=false

usage() {
    cat <<'EOF'
Usage: scripts/check_toolchain.sh [--llvm-version <X.Y.Z>] [--assert-no-qt] [-h|--help]
EOF
}

while (( $# > 0 )); do
    case "$1" in
        --llvm-version)
            if (( $# < 2 )); then
                echo "--llvm-version requires a value" >&2
                exit 2
            fi
            expected_llvm="$2"
            shift 2
            ;;
        --assert-no-qt)
            assert_no_qt=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [[ ! "${expected_llvm}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Invalid LLVM version: ${expected_llvm}" >&2
    exit 2
fi
llvm_major="${expected_llvm%%.*}"
llvm_config="/usr/lib/llvm-${llvm_major}/bin/llvm-config"
run_clang_tidy="/usr/lib/llvm-${llvm_major}/bin/run-clang-tidy"

cmake --version
ninja --version
gcc-11 --version
g++-11 --version
arm-none-eabi-g++ --version
cmake-format --version
clang-format --version
clang-tidy --version
"${llvm_config}" --version

versions=(
    "$("${llvm_config}" --version)"
    "$(clang-format --version | sed -n 's/.*version \([0-9][0-9.]*\).*/\1/p')"
    "$(clang-tidy --version | sed -n 's/.*LLVM version \([0-9][0-9.]*\).*/\1/p')"
)
for actual in "${versions[@]}"; do
    if [[ "${actual}" != "${expected_llvm}" ]]; then
        echo "LLVM tool version mismatch: expected ${expected_llvm}, got ${actual}" >&2
        exit 1
    fi
done

if [[ ! -x "${run_clang_tidy}" ]]; then
    echo "Required tool is not executable: ${run_clang_tidy}" >&2
    exit 1
fi

if "${assert_no_qt}"; then
    dpkg_out="$(dpkg -l)"
    if printf '%s\n' "${dpkg_out}" |
        awk '$1 ~ /^[hi]i$/ && $2 ~ /(qt6-|libqt6|cuda)/ { print; found = 1 } END { exit !found }'; then
        echo "Forbidden Qt 6 or CUDA package installed" >&2
        exit 1
    fi
    if command -v qmake >/dev/null 2>&1 || command -v qmake6 >/dev/null 2>&1; then
        echo "Qt qmake found" >&2
        exit 1
    fi
fi
