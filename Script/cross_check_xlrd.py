import sys
from pathlib import Path

from dump_util import parse_row, run_program, sheet_lines, take_merges, unescape

try:
    import xlrd
except ImportError:
    print("SKIP: xlrd not installed")
    raise SystemExit(77)

ROOT = Path(__file__).resolve().parents[1]
DUMP: Path | None = None


def dump_lines(path: Path) -> list[str]:
    if DUMP is None:
        raise RuntimeError("xls_csv_dump.exe path not given (--dump=)")
    res = run_program([str(DUMP), str(path)])
    if res.returncode != 0:
        raise RuntimeError(res.stdout + res.stderr)
    res_fast = run_program([str(DUMP), str(path), "--fast"])
    if res_fast.returncode != 0:
        raise RuntimeError(res_fast.stdout + res_fast.stderr)
    if res.stdout != res_fast.stdout:
        raise RuntimeError("fast mode dump differs from full mode")
    return [line.rstrip("\r") for line in res.stdout.split("\n")]


def cells_agree(path: Path) -> list[str]:
    problems = []
    book = xlrd.open_workbook(str(path), formatting_info=True)
    lines = dump_lines(path)
    if not lines[0].startswith("sheets:"):
        return [f"{path.name}: bad header {lines[0]!r}"]
    for si in range(book.nsheets):
        sh = book.sheet_by_index(si)
        rows = sheet_lines(lines, sh.name)
        rows, merges = take_merges(rows)
        if merges is None:
            problems.append(f"{path.name}:{sh.name} merge line missing")
        else:
            ours = sorted((r1, r2 + 1, c1, c2 + 1) for r1, r2, c1, c2 in merges)
            theirs = sorted(tuple(m) for m in sh.merged_cells)
            if ours != theirs:
                problems.append(
                    f"{path.name}:{sh.name} merges dump={ours} xlrd={theirs}")
        for r in range(sh.nrows):
            if r >= len(rows):
                problems.append(f"{path.name}:{sh.name} row {r} missing in dump")
                break
            parts = parse_row(rows[r])
            for c in range(sh.ncols):
                v = sh.cell_value(r, c)
                t = sh.cell_type(r, c)
                m = unescape(parts[c]) if c < len(parts) else ""
                if t == xlrd.XL_CELL_ERROR:
                    agree = m == "#ERR"
                elif t == xlrd.XL_CELL_BOOLEAN:
                    agree = m == ("true" if v else "false")
                elif isinstance(v, float):
                    try:
                        mv = float(m)
                        agree = abs(mv - v) <= max(1e-9, abs(v) * 1e-9)
                    except ValueError:
                        agree = v == 0.0 and m in ("", "<missing>")
                else:
                    agree = m == str(v)
                if not agree:
                    problems.append(
                        f"{path.name}:{sh.name} r{r}c{c} dump={m!r} xlrd={v!r}")
    return problems


def main() -> int:
    global DUMP
    args = []
    for arg in sys.argv[1:]:
        if arg.startswith("--dump="):
            DUMP = Path(arg[len("--dump="):])
        else:
            args.append(arg)
    if DUMP is None:
        print("usage: cross_check_xlrd.py --dump=<xls_csv_dump.exe>"
              " [file.xls ...]")
        return 2
    paths = [Path(a) for a in args]
    if not paths:
        paths = sorted((ROOT / "Test" / "files").glob("*.xls"))
    if not paths:
        print("no .xls files given and Test/files empty")
        return 2
    bad = 0
    for p in paths:
        try:
            problems = cells_agree(p)
        except Exception as exc:
            problems = [f"{p}: {exc}"]
        if problems:
            bad += 1
            for line in problems[:10]:
                print("FAIL", line)
        else:
            print("PASS", p.name)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
