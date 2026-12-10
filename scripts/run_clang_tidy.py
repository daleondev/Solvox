#!/usr/bin/env python3
"""Run clang-tidy over Solvox host and STM32 compile databases."""

import argparse
import json
import os
import pathlib
import subprocess
import sys

HOST_PRESETS = (
    "tools",
    "motion-desktop-debug",
    "scanner-desktop-debug",
    "client-debug",
    "simulation-debug",
)
ARM_PRESET = "motion-stm32-debug"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--host-only", action="store_true")
    mode.add_argument("--arm-only", action="store_true")
    parser.add_argument(
        "--plugin",
        default="build/tools/tools/clang-tidy/custom-style.so",
        help="clang-tidy plugin path",
    )
    parser.add_argument(
        "--files",
        nargs="+",
        default=[],
        help="limit analysis to these source files",
    )
    parser.add_argument("presets", nargs="*", help="presets to analyze")
    return parser.parse_args()


def filtered_sources(database: pathlib.Path, requested: list[str]) -> list[str]:
    entries = json.loads(database.read_text())
    sources = [str(pathlib.Path(entry["file"]).resolve()) for entry in entries]
    sources = [
        source
        for source in sources
        if not source.endswith((".cu", ".cuh"))
    ]
    if requested:
        requested_resolved = {str(pathlib.Path(item).resolve()) for item in requested}
        sources = [source for source in sources if source in requested_resolved]
    sources = list(dict.fromkeys(sources))
    if not sources:
        raise SystemExit(f"{database} has no matching translation units")
    return sources


def discover_arm_include_paths() -> tuple[str, list[str]]:
    sysroot = subprocess.run(
        ["arm-none-eabi-g++", "-print-sysroot"],
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()
    if not sysroot:
        sysroot = os.environ.get("ARM_NONE_EABI_SYSROOT", "")
    if not sysroot:
        raise SystemExit(
            "arm-none-eabi-g++ and ARM_NONE_EABI_SYSROOT did not report a sysroot"
        )

    query = [
        "arm-none-eabi-g++",
        "-mcpu=cortex-m4",
        "-mthumb",
        "-mfpu=fpv4-sp-d16",
        "-mfloat-abi=hard",
        "-std=c++20",
        "-E",
        "-x",
        "c++",
        "-",
        "-v",
    ]
    output = subprocess.run(
        query, input="", capture_output=True, text=True, check=True
    ).stderr
    raw_paths = []
    inside = False
    for line in output.splitlines():
        if line.startswith("#include <...> search starts here:"):
            inside = True
            continue
        if line.startswith("End of search list."):
            inside = False
            continue
        if inside and line.strip():
            raw_paths.append(line.strip())

    paths = [pathlib.Path(item).resolve(strict=False) for item in raw_paths]
    paths = [
        str(item)
        for item in paths
        if "/lib/gcc/" not in f"{item.as_posix()}/"
    ]
    if len(paths) < 3:
        raise SystemExit(
            f"Expected at least 3 non-GCC ARM C++ include paths, got {len(paths)}"
        )
    return sysroot, paths


def analyze(
    preset: str,
    plugin: pathlib.Path,
    files: list[str],
    arm_args: list[str],
) -> None:
    database = pathlib.Path("build", preset, "compile_commands.json")
    sources = filtered_sources(database, files)
    print(f"clang-tidy: {preset} ({len(sources)} translation units)")
    subprocess.run(
        [
            "clang-tidy",
            f"--load={plugin}",
            "-p",
            str(database.parent),
            *arm_args,
            *sources,
        ],
        check=True,
    )


def main() -> int:
    launch_dir = pathlib.Path.cwd()
    args = parse_args()
    repo_root = pathlib.Path(__file__).resolve().parent.parent
    os.chdir(repo_root)
    plugin = pathlib.Path(args.plugin)
    if not plugin.is_file():
        raise SystemExit(f"clang-tidy plugin is missing: {plugin}")

    requested_files = [
        str(
            pathlib.Path(item).resolve(strict=False)
            if pathlib.Path(item).is_absolute()
            else (launch_dir / item).resolve(strict=False)
        )
        for item in args.files
    ]

    if args.arm_only:
        presets = args.presets or [ARM_PRESET]
        if any(not item.startswith("motion-stm32-") for item in presets):
            raise SystemExit("--arm-only accepts only motion-stm32-* presets")
        sysroot, include_paths = discover_arm_include_paths()
        print("ARM clang-tidy includes:")
        for path in include_paths:
            print(f"  {path}")
        arm_args = [
            "--extra-arg=--target=arm-none-eabi",
            f"--extra-arg=--sysroot={sysroot}",
        ]
        for path in include_paths:
            arm_args.extend(("--extra-arg=-isystem", f"--extra-arg={path}"))
        for preset in presets:
            analyze(preset, plugin, requested_files, arm_args)
        return 0

    presets = args.presets or list(HOST_PRESETS)
    arm_presets = [
        item for item in presets if item.startswith("motion-stm32-")
    ]
    if args.host_only and arm_presets:
        raise SystemExit(
            f"--host-only cannot analyze ARM preset: {arm_presets[0]}"
        )
    if arm_presets:
        raise SystemExit(f"{arm_presets[0]} requires --arm-only")
    for preset in presets:
        analyze(preset, plugin, requested_files, [])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
