#!/usr/bin/env python3
"""Static PE checks; never claimed as a Windows LoadLibrary or Halo test."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys


def inspect(path):
    data = path.read_bytes()
    def u16(offset):
        return struct.unpack_from("<H", data, offset)[0]
    def u32(offset):
        return struct.unpack_from("<I", data, offset)[0]
    if data[:2] != b"MZ":
        raise ValueError("missing MZ header")
    pe = u32(0x3C)
    if data[pe:pe+4] != b"PE\0\0":
        raise ValueError("missing PE header")
    optional = pe + 24
    section_count = u16(pe + 6)
    section_start = optional + u16(pe + 20)
    sections = []
    for index in range(section_count):
        off = section_start + 40 * index
        virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from("<4I", data, off + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_pointer, raw_size))
    def rva_to_offset(rva):
        for address, length, offset, raw_size in sections:
            if address <= rva < address + length:
                relative = rva - address
                if relative >= raw_size or offset + relative >= len(data):
                    raise ValueError("RVA has no file-backed data")
                return offset + relative
        raise ValueError("RVA outside sections")
    if u16(optional) != 0x10B:
        raise ValueError("not PE32")
    imports = []
    import_rva = u32(optional + 104)
    if import_rva:
        descriptor = rva_to_offset(import_rva)
        for _ in range(256):
            fields = struct.unpack_from("<5I", data, descriptor)
            if not any(fields):
                break
            name = rva_to_offset(fields[3])
            end = data.index(b"\0", name, min(name + 260, len(data)))
            imports.append(data[name:end].decode("ascii"))
            descriptor += 20
        else:
            raise ValueError("too many import descriptors")
    flags = u16(optional + 70)
    return {
        "path": path.name,
        "bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "machine": hex(u16(pe + 4)),
        "optional_header_magic": hex(u16(optional)),
        "coff_timestamp": u32(pe + 8),
        "dll": bool(u16(pe + 22) & 0x2000),
        "aslr": bool(flags & 0x40),
        "nx": bool(flags & 0x100),
        "imports": imports,
        "runtime_executed": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--require-dll", action="store_true")
    parser.add_argument("--version")
    args = parser.parse_args()
    result = inspect(args.binary)
    errors = []
    for key, expected in (("machine", "0x14c"), ("optional_header_magic", "0x10b"),
                          ("coff_timestamp", 0), ("aslr", True), ("nx", True)):
        if result[key] != expected:
            errors.append(f"{key}: expected {expected}, received {result[key]}")
    if args.require_dll and not result["dll"]:
        errors.append("not marked as a DLL")
    allowed = {
        "advapi32.dll", "bcrypt.dll", "crypt32.dll", "d3dcompiler_47.dll", "gdi32.dll",
        "iphlpapi.dll", "kernel32.dll", "msvcrt.dll", "secur32.dll", "user32.dll",
        "version.dll", "ws2_32.dll", "shlwapi.dll",
    }
    errors += [f"unreviewed runtime import: {name}" for name in result["imports"] if name.lower() not in allowed]
    if args.version:
        result["version"] = args.version
        if args.version.encode() not in args.binary.read_bytes():
            errors.append("expected version string absent")
    result["errors"] = errors
    result["static_checks_passed"] = not errors
    print(json.dumps(result, indent=2))
    return bool(errors)


if __name__ == "__main__":
    sys.exit(main())
