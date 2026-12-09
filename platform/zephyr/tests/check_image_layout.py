#!/usr/bin/env python3
"""Verify SP-1 flash placement and no-format constraints from the linked ELF/map."""
import argparse
import re
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile

APP_START = 0x20000
APP_END = 0xFF000
NAME = "stemware"

REQUIRED_CONFIG = {
    "CONFIG_KERNEL_BIN_NAME": "stemware",
    "CONFIG_USE_DT_CODE_PARTITION": "y",
    "CONFIG_FLASH_LOAD_OFFSET": "0x20000",
    "CONFIG_CLOCK_CONTROL_NRF_K32SRC_SYNTH": "y",
    # Stemware reloads the bootloader-owned WDT channels directly via Guardian;
    # enabling Zephyr's WDT driver risks reconfiguring bootloader-owned hardware.
    "CONFIG_WATCHDOG": "n",
    "CONFIG_BUILD_OUTPUT_BIN": "n",
    "CONFIG_BUILD_OUTPUT_HEX": "n",
}

results = []


def check(ok, what, detail=""):
    results.append(bool(ok))
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}" + (f" ({detail})" if detail else ""))


def zephyr_dir(path):
    path = Path(path)
    return path / "zephyr" if (path / "zephyr" / f"{NAME}.elf").exists() else path


def read_config(zd, flashable):
    cfg = {}
    for line in (zd / ".config").read_text(encoding="utf-8").splitlines():
        if line.startswith("CONFIG_") and "=" in line:
            key, value = line.split("=", 1)
            cfg[key] = value.strip().strip('"')
        elif line.startswith("# CONFIG_") and line.endswith(" is not set"):
            cfg[line[2:-len(" is not set")]] = "n"
    expected_config = dict(REQUIRED_CONFIG)
    expected_config["CONFIG_BUILD_OUTPUT_BIN"] = "y" if flashable else "n"
    for key, expected in expected_config.items():
        got = cfg.get(key)
        if key == "CONFIG_FLASH_LOAD_OFFSET" and got is not None:
            try:
                ok = int(got, 0) == APP_START
            except ValueError:
                ok = False
        else:
            ok = got == expected
        check(ok, f"{key}={expected}", f"got {got}")
    return cfg


def check_elf(zd):
    elf_path = zd / f"{NAME}.elf"
    if not elf_path.exists():
        check(False, "linked Stemware ELF exists", str(elf_path))
        return 0
    with elf_path.open("rb") as stream:
        elf = ELFFile(stream)
        symtab = elf.get_section_by_name(".symtab")
        symbols = symtab.get_symbol_by_name("_vector_table") if symtab else None
        addresses = [symbol["st_value"] for symbol in (symbols or [])]
        check(addresses == [APP_START], "_vector_table starts at 0x20000",
              ", ".join(hex(value) for value in addresses) or "symbol missing")

        loads = [
            (segment["p_paddr"], segment["p_filesz"])
            for segment in elf.iter_segments()
            if segment["p_type"] == "PT_LOAD" and segment["p_filesz"] > 0
        ]
        if not loads:
            check(False, "ELF has loadable flash segments", "no PT_LOAD segments")
            return 0
        low = min(address for address, _ in loads)
        high = max(address + size for address, size in loads)
        check(low >= APP_START, "no load segment below protected app origin",
              f"lowest LMA {low:#x}")
        check(high <= APP_END, "no load segment reaches reserved storage/boot area",
              f"highest LMA end {high:#x}")
        return high - low


def check_map(zd):
    map_path = zd / f"{NAME}.map"
    if not map_path.exists():
        check(False, "linker map exists", str(map_path))
        return
    content = map_path.read_text(encoding="utf-8", errors="replace")
    match = re.search(r"^FLASH\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)", content, re.M)
    if not match:
        check(False, "FLASH region starts at 0x20000 and ends at 0xFF000",
              "no FLASH region in map")
        return
    origin, length = (int(match.group(1), 16), int(match.group(2), 16))
    check(origin == APP_START, "map FLASH origin is 0x20000", f"{origin:#x}")
    check(origin + length == APP_END, "map FLASH end is 0xFF000",
          f"{origin + length:#x}")
    vector = re.search(r"^\s+(0x[0-9a-fA-F]+)\s+_vector_table\s*$", content, re.M)
    check(vector is not None and int(vector.group(1), 16) == APP_START,
          "map vector table is at 0x20000",
          vector.group(1) if vector else "not found")


def check_bin(zd, span):
    bin_path = zd / f"{NAME}.bin"
    if not bin_path.exists():
        check(False, "flashable Stemware BIN exists", str(bin_path))
        return
    size = bin_path.stat().st_size
    check(size == span, "BIN length matches linked flash span",
          f"{size} bytes vs {span} bytes")
    check(not (zd / f"{NAME}.hex").exists(), "HEX output remains disabled")


def check_no_format_symbols(zd):
    with (zd / f"{NAME}.elf").open("rb") as stream:
        elf = ELFFile(stream)
        symtab = elf.get_section_by_name(".symtab")
        forbidden = ("disk_format", "emmc_format", "f_mkfs", "mkfs")
        found = []
        if symtab:
            for name in forbidden:
                if symtab.get_symbol_by_name(name):
                    found.append(name)
        check(not found, "no eMMC format/mkfs symbols in firmware",
              ", ".join(found) if found else "no formatter linked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--flashable", action="store_true",
                        help="expect a BIN artifact and verify its size; use only in the manual candidate workflow")
    parser.add_argument("build", help="west build directory or its zephyr subdirectory")
    args = parser.parse_args()
    zd = zephyr_dir(args.build)
    print(f"Stemware SP-1 image-layout check: {zd}")
    span = check_elf(zd)
    check_map(zd)
    read_config(zd, args.flashable)
    if args.flashable:
        check_bin(zd, span)
    check_no_format_symbols(zd)
    failed = results.count(False)
    print(f"Loadable image span: {span} bytes")
    print(("PASS: flashable candidate stays inside the SP-1 application slot; no formatter linked."
           if args.flashable else
           "PASS: ELF remains inside the SP-1 application slot; no formatter linked.")
          if not failed else f"FAILED: {failed} safety check(s). Do not flash.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
