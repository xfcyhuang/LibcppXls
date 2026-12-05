import importlib.util
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

SPEC = importlib.util.spec_from_file_location(
    "cross", ROOT / "Script" / "cross_check_xlrd.py")
CROSS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CROSS)

FREE = 0xFFFFFFFF
ENDOF = 0xFFFFFFFE
FATSCT = 0xFFFFFFFD
PAD = 4200


def rec(rid: int, body: bytes) -> bytes:
    return struct.pack("<HH", rid, len(body)) + body


def utf16z(text: str) -> bytes:
    return text.encode("utf-16-le") + b"\x00\x00"


def dir_entry(name: bytes, etype: int, child: int, start: int,
              size: int) -> bytes:
    ent = bytearray(128)
    ent[:len(name)] = name
    struct.pack_into("<H", ent, 64, len(name))
    ent[66] = etype
    ent[67] = 1
    struct.pack_into("<I", ent, 68, FREE)
    struct.pack_into("<I", ent, 72, FREE)
    struct.pack_into("<I", ent, 76, child)
    struct.pack_into("<I", ent, 116, start)
    struct.pack_into("<I", ent, 120, size)
    return bytes(ent)


def cfb(stream: bytes) -> bytes:
    sector = 512
    n = (len(stream) + sector - 1) // sector
    fat = [FATSCT, ENDOF]
    for i in range(n):
        fat.append(i + 3 if i + 1 < n else ENDOF)
    fat += [FREE] * (sector // 4 - len(fat))
    dir_sector = (dir_entry(utf16z("Root Entry"), 5, 1, ENDOF, 0)
                  + dir_entry(utf16z("Workbook"), 2, FREE, 2, len(stream)))
    dir_sector += b"\x00" * (sector - len(dir_sector))
    head = bytearray(512)
    head[:8] = bytes([0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1])
    head[28] = 0xFE
    head[29] = 0xFF
    struct.pack_into("<H", head, 30, 9)
    struct.pack_into("<H", head, 32, 6)
    struct.pack_into("<I", head, 44, 1)
    struct.pack_into("<I", head, 48, 1)
    struct.pack_into("<I", head, 60, ENDOF)
    struct.pack_into("<I", head, 68, ENDOF)
    struct.pack_into("<I", head, 72, 0)
    for i in range(109):
        struct.pack_into("<I", head, 76 + i * 4, 0 if i == 0 else FREE)
    body = stream + b"\x00" * (n * sector - len(stream))
    return bytes(head) + struct.pack("<128I", *fat) + dir_sector + body


def dims_record(rw_mac: int, col_mac: int) -> bytes:
    return rec(0x0200, struct.pack("<iiHHH", 0, rw_mac, 0, col_mac, 0))


def sheet_stream(records: list) -> bytes:
    pos = 8 + 13 + 4 + (PAD + 4)
    parts = [
        rec(0x0809, struct.pack("<HH", 0x0600, 0x0005)),
        rec(0x0085, struct.pack("<IBBBB", pos, 0, 0, 1, 0) + b"S"),
        rec(0x000A, b""),
        rec(0x0001, b"\x00" * PAD),
        rec(0x0809, struct.pack("<HH", 0x0600, 0x0010)),
    ]
    parts.extend(records)
    parts.append(rec(0x000A, b""))
    return b"".join(parts)


def mixed_cells() -> list:
    label = rec(0x0204, struct.pack("<HHHH", 2, 3, 0, 4) + b"\x00beta")
    mulrk = rec(0x00BD, struct.pack("<HH", 4, 0)
                + struct.pack("<HI", 0, 0x06)
                + struct.pack("<HI", 0, 0x3FF40000)
                + struct.pack("<HI", 0, 0x0E)
                + struct.pack("<H", 2))
    formula = rec(0x0006, struct.pack("<HHHdHIH", 7, 4, 0, 5.0, 0, 0, 3)
                  + b"\x1e\x05\x00")
    return [
        rec(0x0203, struct.pack("<HHHd", 0, 1, 0, 1.5)),
        label,
        rec(0x027E, struct.pack("<HHHI", 3, 1, 0, 0x1E)),
        mulrk,
        rec(0x0205, struct.pack("<HHHBB", 5, 5, 0, 1, 0)),
        rec(0x0205, struct.pack("<HHHBB", 6, 0, 0, 0x7F, 1)),
        formula,
        rec(0x0201, struct.pack("<HHH", 9, 6, 0)),
        rec(0x00E5, struct.pack("<HHHHH", 1, 11, 12, 1, 2)),
    ]


CASES = [
    {"name": "dims-oversize", "stream": sheet_stream(
        [dims_record(5, 3),
         rec(0x0203, struct.pack("<HHHd", 0, 0, 0, 1.5))]), "shape": True},
    {"name": "dims-missing", "stream": sheet_stream(mixed_cells()),
     "shape": True},
    {"name": "dims-row-low", "stream": sheet_stream(
        [dims_record(2, 7)] + mixed_cells()), "shape": True},
    {"name": "dims-col-low", "stream": sheet_stream(
        [dims_record(13, 2)] + mixed_cells()), "shape": True},
    {"name": "row-only", "stream": sheet_stream(
        [rec(0x0208, struct.pack("<H", 5) + b"\x00" * 14)]), "shape": False},
]


def dump_shape(path: Path):
    lines = CROSS.dump_lines(path)
    if lines and lines[-1] == "":
        lines.pop()
    rows = CROSS.sheet_lines(lines, "S")
    rows, merges = CROSS.take_merges(rows)
    if merges is None:
        merges = []
    cols = 0
    blank_only = True
    for line in rows:
        parts = CROSS.parse_row(line) if line != "" else [""]
        cols = max(cols, len(parts))
        if any(part != "" for part in parts):
            blank_only = False
    return len(rows), cols, merges, blank_only


def xlrd_has_values(sheet) -> bool:
    blank = (CROSS.xlrd.XL_CELL_EMPTY, CROSS.xlrd.XL_CELL_BLANK)
    return any(sheet.cell_type(r, c) not in blank
               for r in range(sheet.nrows) for c in range(sheet.ncols))


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: check_synth.py <xls_csv_dump.exe>")
        return 2
    CROSS.DUMP = Path(sys.argv[1])
    out = Path(sys.argv[1]).resolve().parent / "synth"
    out.mkdir(parents=True, exist_ok=True)
    bad = 0
    for case in CASES:
        path = out / f"{case['name']}.xls"
        path.write_bytes(cfb(case["stream"]))
        try:
            problems = CROSS.cells_agree(path)
            rows, cols, merges, blank_only = dump_shape(path)
            book = CROSS.xlrd.open_workbook(str(path), formatting_info=True)
            sheet = book.sheet_by_index(0)
            if (rows, cols) != (sheet.nrows, sheet.ncols):
                if case["shape"]:
                    problems.append(
                        f"{path.name}: rows x cols dump={rows}x{cols} "
                        f"xlrd={sheet.nrows}x{sheet.ncols}")
                else:
                    print(f"NOTE {path.name}: row and col count differ "
                          f"(dump {rows}x{cols}, xlrd {sheet.nrows}x"
                          f"{sheet.ncols}), only cell values compared")
            if not case["shape"] and (not blank_only or merges
                                      or xlrd_has_values(sheet)):
                problems.append(f"{path.name}: unexpected cell values")
        except Exception as exc:
            problems = [f"{path}: {exc}"]
        if problems:
            bad += 1
            for line in problems[:10]:
                print("FAIL", line)
        else:
            print("PASS", path.name)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
