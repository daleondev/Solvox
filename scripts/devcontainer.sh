#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
cd "${REPO_ROOT}"
IMAGE="${SVX_DEVCONTAINER_IMAGE:-solvox-devcontainer:m1}"

usage() {
    cat <<'EOF'
Usage: scripts/devcontainer.sh build
       scripts/devcontainer.sh run [--] <cmd> [args...]
       scripts/devcontainer.sh shell
       scripts/devcontainer.sh -h|--help

Build or use the Solvox development container.
EOF
}

docker_base() {
    printf '%s\n' \
        --rm \
        -u "$(id -u):$(id -g)" \
        -v "${REPO_ROOT}:/workspaces/Solvox" \
        -w /workspaces/Solvox
}

if (( $# == 0 )); then
    usage >&2
    exit 2
fi

case "$1" in
    -h|--help)
        usage
        ;;
    build)
        if (( $# != 1 )); then
            usage >&2
            exit 2
        fi
        exec docker build -t "${IMAGE}" \
            -f "${REPO_ROOT}/.devcontainer/Dockerfile" \
            "${REPO_ROOT}/.devcontainer"
        ;;
    run)
        shift
        if (( $# > 0 )) && [[ "$1" == "--" ]]; then
            shift
        fi
        if (( $# == 0 )); then
            echo "run requires a command" >&2
            exit 2
        fi
        mapfile -t base < <(docker_base)
        exec docker run "${base[@]}" "${IMAGE}" "$@"
        ;;
    shell)
        if (( $# != 1 )); then
            usage >&2
            exit 2
        fi
        mapfile -t base < <(docker_base)
        if [[ -t 0 && -t 1 ]]; then
            exec docker run "${base[@]}" -it "${IMAGE}" bash
        fi
        exec docker run "${base[@]}" "${IMAGE}" bash
        ;;
    *)
        echo "unknown command: $1" >&2
        usage >&2
        exit 2
        ;;
esac
