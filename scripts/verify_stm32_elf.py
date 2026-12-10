#!/usr/bin/env python3
"""Verify STM32 firmware size, linkage, and compile-database isolation."""

import argparse
import json
import os
import pathlib
import re
import subprocess
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent

FLASH_LIMIT = 131072
STATIC_RAM_LIMIT = 32768

# Keep this expression in sync with src/firmware/motion/CMakeLists.txt.
FORBIDDEN_SYMBOL_PATTERN = (
    r"(^|\s)(malloc|free|calloc|realloc|_malloc_r|_free_r|_calloc_r|"
    r"_realloc_r|_sbrk|_(malloc|free|calloc|realloc|sbrk)_r|_Znwj|_Znaj|"
    r"_Zn[wa]j\w*|__cxa_guard_acquire|__cxa_atexit|__aeabi_atexit)"
    r"(@\S+)?$"
)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "presets",
        nargs="*",
        default=["motion-stm32-debug", "motion-stm32-release"],
        help="STM32 build presets to verify",
    )
    return parser.parse_args()


def run(command: list[str]) -> str:
    return subprocess.run(
        command, check=True, capture_output=True, text=True
    ).stdout


def verify_elf(preset: str) -> None:
    elf = REPO_ROOT / pathlib.Path(
        "build", preset, "src/firmware/motion/svx_firmware_motion.elf"
    )
    if not elf.is_file():
        raise SystemExit(f"missing firmware ELF: {elf}")

    output = run(["arm-none-eabi-size", "--format=berkeley", str(elf)])
    print(output, end="")
    rows = [line.split() for line in output.splitlines() if line.strip()]
    if len(rows) < 2 or len(rows[1]) < 3:
        raise SystemExit(f"unexpected arm-none-eabi-size output:\n{output}")
    text, data, bss = (int(value) for value in rows[1][:3])
    flash = text + data
    static_ram = data + bss
    print(f"{elf}: Flash={flash} B, static RAM={static_ram} B")
    if flash > FLASH_LIMIT:
        raise SystemExit(f"Flash budget exceeded: {flash} > {FLASH_LIMIT}")
    if static_ram > STATIC_RAM_LIMIT:
        raise SystemExit(
            f"static RAM budget exceeded: {static_ram} > {STATIC_RAM_LIMIT}"
        )

    symbols = run(["arm-none-eabi-nm", str(elf)])
    matches = [
        line
        for line in symbols.splitlines()
        if re.search(FORBIDDEN_SYMBOL_PATTERN, line)
    ]
    if matches:
        print("\n".join(matches), file=sys.stderr)
        raise SystemExit(f"Forbidden heap/runtime symbol found in {elf}")

    database = REPO_ROOT / pathlib.Path("build", preset, "compile_commands.json")
    entries = json.loads(database.read_text())
    if not entries:
        raise SystemExit(f"{database} has no compile commands")
    forbidden = ("hal/desktop", "osal/desktop", "api/simulation")
    violations = [
        entry
        for entry in entries
        if any(token in json.dumps(entry) for token in forbidden)
    ]
    print(f"{preset}: {len(violations)} forbidden compile database entries")
    if violations:
        raise SystemExit("\n".join(json.dumps(item) for item in violations))


def main() -> int:
    args = parse_args()
    os.chdir(REPO_ROOT)
    for preset in args.presets:
        verify_elf(preset)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
