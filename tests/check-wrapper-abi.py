#!/usr/bin/env python3
"""Compare the compiled wrappers with the existing four-argument x86 wrapper.

Requires an unstripped DLL and GNU objdump. This is static ABI evidence only.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--objdump", default="i686-w64-mingw32-objdump")
    args = parser.parse_args()
    symbols = ["_on_menu_hud_text_asm", "_on_calibration_menu_text_asm",
               "_on_calibration_menu_text_2_asm", "_on_calibration_menu_prompt_asm",
               "_on_calibration_menu_buttons_asm"]
    records = {}
    for symbol in symbols:
        output = subprocess.check_output(
            [args.objdump, "-d", "-Mintel", "--disassemble=" + symbol, str(args.binary)],
            text=True,
        )
        instructions = []
        callbacks = []
        for line in output.splitlines():
            match = re.match(r"^\s*[0-9a-f]+:\s+((?:[0-9a-f]{2}\s+)+)\s*(.+)$", line)
            if not match:
                continue
            raw, instruction = match.groups()
            opcode = " ".join(raw.split())
            if instruction.startswith("call"):
                callbacks.append(instruction)
                # Only the relative callback address may differ.
                opcode = opcode.split()[0] + " CALLBACK_REL32"
            instructions.append(opcode)
            # Assembly labels have no ELF-style size in PE; objdump may append
            # the next section-alignment padding after the terminating return.
            if instruction.strip() == "ret":
                break
        records[symbol] = {"opcodes": instructions, "callbacks": callbacks}
    expected = ["9c", "60", "6a ff", "6a 01", "51", "ff 74 24 3c",
                "e8 CALLBACK_REL32", "83 c4 10", "61", "9d", "c3"]
    errors = []
    for symbol in symbols:
        record = records[symbol]
        if record["opcodes"] != expected:
            errors.append(symbol + ": wrapper ABI differs from reviewed push/stack/pop sequence")
        target = symbol[:-4]
        if len(record["callbacks"]) != 1 or "<" + target + ">" not in record["callbacks"][0]:
            errors.append(symbol + ": unexpected callback target")
    print(json.dumps({
        "kind": "static x86 disassembly only; no Windows/Halo execution",
        "wrappers": records,
        "errors": errors,
        "passed": not errors,
    }, indent=2))
    return bool(errors)


if __name__ == "__main__":
    sys.exit(main())
