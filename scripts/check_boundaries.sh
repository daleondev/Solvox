#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
cd "${REPO_ROOT}"

usage() {
    echo "Usage: scripts/check_boundaries.sh [-h|--help]"
}

if (( $# > 0 )); then
    if (( $# == 1 )) && [[ "$1" == "-h" || "$1" == "--help" ]]; then
        usage
        exit 0
    fi
    usage >&2
    exit 2
fi

check_gate() {
    set +e
    "$@"
    local rc=$?
    set -e
    if (( rc >= 2 )); then
        exit "${rc}"
    elif (( rc == 0 )); then
        exit 1
    fi
}

check_gate grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' src/apps/client/ src/shared/api/client/
check_gate grep -rEn '#include <Q' src/firmware/
check_gate grep -rEn 'api/simulation|hal/desktop|osal/desktop' src/firmware/motion/app src/firmware/motion/hal/concepts.hpp src/firmware/motion/hal/stm32 src/firmware/motion/osal/concepts.hpp src/firmware/motion/osal/stm32 src/firmware/scanner/platform/jetson src/apps/client/
check_gate grep -rEn '#include .*(firmware/|apps/client/)' src/apps/simulation/ src/shared/api/simulation/
