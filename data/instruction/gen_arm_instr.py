import csv
from pathlib import Path
import struct
import sys

ARM_OPCODES = [
    ("ARM", "000", 0x0FFFFFF0, 0x012FFF10, "BRANCH_EX", "BX", "high"),
    ("ARM", "000", 0x0FC000F0, 0x00000090, "MULTIPLY", "MUL / MLA", "medium"),
    ("ARM", "000", 0x0E0000F0, 0x00000090, "EXTRA_LS", "LDRH / STRH / LDRSB / LDRSH", "medium"),
    ("ARM", "000", 0x0E000010, 0x00000000, "DP_REG", "AND/EOR/SUB/RSB/ADD/ADC/SBC/RSC/TST/TEQ/CMP/CMN/ORR/MOV/BIC/MVN", "high"),
    ("ARM", "001", 0x0E000000, 0x02000000, "DP_IMM", "AND/EOR/SUB/RSB/ADD/ADC/SBC/RSC/TST/TEQ/CMP/CMN/ORR/MOV/BIC/MVN (imm)", "high"),
    ("ARM", "010", 0x0E000000, 0x04000000, "LS_IMM", "LDR / STR (imm offset, word/byte)", "high"),
    ("ARM", "011", 0x0E000010, 0x06000000, "LS_REG", "LDR / STR (reg offset, word/byte)", "high"),
    ("ARM", "100", 0x0E000000, 0x08000000, "BLOCK_LS", "LDM / STM", "high"),
    ("ARM", "101", 0x0E000000, 0x0A000000, "BRANCH", "B / BL", "high"),
    ("ARM", "111", 0x0F000000, 0x0F000000, "SWI", "SWI", "medium"),
]

def scan_rom(rom_path: Path) -> dict[str, int]:
    data = rom_path.read_bytes()
    counts = {row[4]: 0 for row in ARM_OPCODES}
    counts["OTHER_OR_DATA"] = 0

    # Legge word a 32-bit little-endian; per un'analisi grezza parte da 0x00
    usable_len = len(data) - (len(data) % 4)
    for (word,) in struct.iter_unpack("<I", data[:usable_len]):
        matched = False
        for _, _, mask, match, family, _, _ in ARM_OPCODES:
            if (word & mask) == match:
                counts[family] += 1
                matched = True
                break
        if not matched:
            counts["OTHER_OR_DATA"] += 1

    return counts

def main() -> None:
    if len(sys.argv) < 2:
        print("Uso: python gen_arm_todo.py <percorso_rom.gba>")
        sys.exit(1)

    rom_path = Path(sys.argv[1])
    counts = scan_rom(rom_path)

    out_path = Path("todo_arm_instructions.csv")
    with out_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow([
            "set", "group_27_25", "mask", "match", "family",
            "mnemonics", "priority", "count_in_rom", "status"
        ])
        for s, grp, mask, match, fam, mnem, prio in ARM_OPCODES:
            writer.writerow([
                s, grp, f"0x{mask:08X}", f"0x{match:08X}",
                fam, mnem, prio, counts[fam], "todo"
            ])

    print(f"Generato {out_path} analizzando {rom_path.name}.")
    print(f"Word non classificate / dati / Thumb: {counts['OTHER_OR_DATA']}")

if __name__ == "__main__":
    main()