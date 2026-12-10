#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
cd "${REPO_ROOT}"

test_mode="auto"
configure_only=false
clean=false
presets=()

usage() {
    cat <<'EOF'
Usage: scripts/build_presets.sh [--test | --no-test] [--configure-only] [--clean] <preset>...
EOF
}

while (( $# > 0 )); do
    case "$1" in
        --test)
            test_mode="test"
            shift
            ;;
        --no-test)
            test_mode="no-test"
            shift
            ;;
        --configure-only)
            configure_only=true
            shift
            ;;
        --clean)
            clean=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            presets+=("$@")
            break
            ;;
        -*)
            echo "unknown option: $1" >&2
            exit 2
            ;;
        *)
            presets+=("$1")
            shift
            ;;
    esac
done

if (( ${#presets[@]} == 0 )); then
    echo "At least one preset is required" >&2
    exit 2
fi
for preset in "${presets[@]}"; do
    if [[ ! "${preset}" =~ ^[a-z0-9-]+$ ]]; then
        echo "Invalid preset name: ${preset}" >&2
        exit 2
    fi
done

has_test_preset() {
    local wanted="$1"
    python3 - "${wanted}" <<'PY'
import json
import pathlib
import sys

data = json.loads(pathlib.Path("CMakePresets.json").read_text())
present = any(item["name"] == sys.argv[1] for item in data.get("testPresets", []))
print("yes" if present else "no")
PY
}

if "${clean}"; then
    rm -rf build
fi

cmake --preset tools
if ! "${configure_only}"; then
    cmake --build --preset tools
    test -f build/tools/tools/clang-tidy/custom-style.so
fi

for preset in "${presets[@]}"; do
    if [[ "${preset}" != "tools" ]]; then
        cmake --preset "${preset}"
    fi
    if "${configure_only}"; then
        continue
    fi
    if [[ "${preset}" != "tools" ]]; then
        cmake --build --preset "${preset}"
    fi

    should_test=false
    case "${test_mode}" in
        test) should_test=true ;;
        auto)
            test_present="$(has_test_preset "${preset}")"
            if [[ "${test_present}" == "yes" ]]; then
                should_test=true
            fi
            ;;
    esac
    if "${should_test}"; then
        ctest --preset "${preset}" --output-on-failure
    fi
done
