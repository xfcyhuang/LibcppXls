import importlib.util
import subprocess
import sys
from pathlib import Path

try:
    import xlrd
except ImportError:
    print("SKIP: xlrd not installed")
    raise SystemExit(77)

ROOT = Path(__file__).resolve().parents[1]

SPEC = importlib.util.spec_from_file_location(
    "cross", ROOT / "Script" / "cross_check_xlrd.py")
CROSS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CROSS)

DATA_MERGES = [(0, 1, 0, 2), (1, 3, 2, 4)]
MERGES_SHEET = [(i, i + 1, 0, 2) for i in range(1100)]
SPARSE_MERGES = [(0, 3, 0, 3)]


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: check_write_xlrd.py <xls_write_demo.exe>"
              " <xls_csv_dump.exe>")
        return 2
    demo = Path(sys.argv[1])
    dump = Path(sys.argv[2])
    out = demo.resolve().parent / "write_check"
    out.mkdir(parents=True, exist_ok=True)
    path = out / "fixture.xls"
    mini = out / "mini.xls"
    fast = out / "fixture_fast.xls"
    res = subprocess.run([str(demo), str(path), str(mini), str(fast)],
                         capture_output=True, text=True, encoding="utf-8")
    if res.returncode != 0:
        print("FAIL demo:", res.stdout, res.stderr)
        return 1
    if path.read_bytes() != fast.read_bytes():
        print("FAIL fast-mode bytes differ from full mode")
        return 1

    problems = []
    book = xlrd.open_workbook(str(path), formatting_info=True)
    if book.nsheets != 3:
        problems.append(f"nsheets {book.nsheets} != 3")
    if book.sheet_names() != ["Data", "Merges", "Sparse"]:
        problems.append(f"names {book.sheet_names()}")

    sh = book.sheet_by_name("Data")
    if sh.cell_value(0, 0) != "标题A1":
        problems.append(f"r0c0 {sh.cell_value(0, 0)!r}")
    if sh.cell_value(0, 1) != 1.5:
        problems.append(f"r0c1 {sh.cell_value(0, 1)!r}")
    if sh.cell_value(1, 0) != "中文😀":
        problems.append(f"r1c0 {sh.cell_value(1, 0)!r}")
    if sh.cell_value(1, 2) != -2.25:
        problems.append(f"r1c2 {sh.cell_value(1, 2)!r}")
    if sh.cell_value(2, 1) != 3.0:
        problems.append(f"r2c1 formula {sh.cell_value(2, 1)!r}")
    if sh.cell_value(2, 2) != -2.3:
        problems.append(f"r2c2 formula {sh.cell_value(2, 2)!r}")
    if sh.cell_value(3, 0) != 6.5625:
        problems.append(f"r3c0 formula {sh.cell_value(3, 0)!r}")
    if sorted(sh.merged_cells) != DATA_MERGES:
        problems.append(f"Data merges {sh.merged_cells}")

    if len(book.font_list) != 3:
        problems.append(f"font count {len(book.font_list)}")
    else:
        fonts = book.font_list
        if fonts[0].name != "Arial" or fonts[0].height != 220:
            problems.append(f"font0 {fonts[0].name} {fonts[0].height}")
        if fonts[1].name != "宋体" or fonts[1].height != 280:
            problems.append(f"font1 {fonts[1].name} {fonts[1].height}")
        if not fonts[1].italic or fonts[1].weight != 700:
            problems.append(
                f"font1 italic {fonts[1].italic} weight {fonts[1].weight}")
        if fonts[1].family != 3 or fonts[1].character_set != 134:
            problems.append(
                f"font1 family {fonts[1].family}"
                f" charset {fonts[1].character_set}")
        if fonts[2].name != "Calibri" or not fonts[2].struck_out:
            problems.append(
                f"font2 {fonts[2].name} struck {fonts[2].struck_out}")
        if fonts[2].underline_type != 1:
            problems.append(f"font2 underline {fonts[2].underline_type}")

    def cell_font(r, c):
        xfi = sh.cell_xf_index(r, c)
        return book.font_list[book.xf_list[xfi].font_index]

    if cell_font(0, 0).name != "宋体":
        problems.append(f"r0c0 font {cell_font(0, 0).name!r}")
    if cell_font(0, 1).name != "Arial":
        problems.append(f"r0c1 font {cell_font(0, 1).name!r}")
    if cell_font(1, 0).name != "Calibri":
        problems.append(f"r1c0 font {cell_font(1, 0).name!r}")

    sh = book.sheet_by_name("Merges")
    if sorted(sh.merged_cells) != MERGES_SHEET:
        problems.append(f"Merges count {len(sh.merged_cells)}")

    sh = book.sheet_by_name("Sparse")
    if sorted(sh.merged_cells) != SPARSE_MERGES:
        problems.append(f"Sparse merges {sh.merged_cells}")

    CROSS.DUMP = dump
    problems += CROSS.cells_agree(path)

    mini_book = xlrd.open_workbook(str(mini), formatting_info=True)
    if mini_book.sheet_names() != ["Mini"]:
        problems.append(f"mini names {mini_book.sheet_names()}")
    if mini_book.sheet_by_index(0).cell_value(0, 0) != 9.0:
        problems.append(
            f"mini value {mini_book.sheet_by_index(0).cell_value(0, 0)!r}")
    if mini_book.font_list[0].name != "Arial":
        problems.append(f"mini font {mini_book.font_list[0].name!r}")
    problems += CROSS.cells_agree(mini)

    if problems:
        for line in problems[:10]:
            print("FAIL", line)
        return 1
    print("PASS", path.name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
