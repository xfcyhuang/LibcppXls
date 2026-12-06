import subprocess
import sys
import tempfile
from pathlib import Path

try:
    import openpyxl
except ImportError:
    print("openpyxl not installed, skipping")
    sys.exit(77)


def run_dump(dump_exe, path, extra=()):
    out = subprocess.run(
        [dump_exe, str(path), *extra],
        capture_output=True,
        text=True,
        encoding="utf-8",
    )
    if out.returncode != 0:
        raise RuntimeError("dump failed: " + out.stdout + out.stderr)
    return out.stdout.splitlines()


def split_quoted(line):
    out = []
    buf = []
    i = 0
    quoted = False
    while i < len(line):
        ch = line[i]
        if not quoted and ch == ";":
            out.append("".join(buf))
            buf = []
            i += 1
            continue
        if ch == '"':
            if quoted and line[i + 1 : i + 2] == '"':
                buf.append('"')
                i += 2
                continue
            quoted = not quoted
            i += 1
            continue
        if quoted and ch == "\\":
            nxt = line[i + 1 : i + 2]
            if nxt == "n":
                buf.append("\n")
            elif nxt == "r":
                buf.append("\r")
            elif nxt == "t":
                buf.append("\t")
            elif nxt == "\\":
                buf.append("\\")
            else:
                buf.append(nxt)
            i += 2
            continue
        buf.append(ch)
        i += 1
    out.append("".join(buf))
    return out


def parse_dump(lines):
    header = lines[0]
    if not header.startswith("sheets: "):
        raise RuntimeError("bad header: " + header)
    sheets = {}
    current = None
    for line in lines[1:]:
        if line.startswith("=== "):
            current = line[4:]
            sheets[current] = {"merges": [], "rows": []}
        elif line.startswith("#merges "):
            body = line[len("#merges ") :]
            if body and current is not None:
                for part in body.split(";"):
                    r1, r2, c1, c2 = (int(x) for x in part.split(","))
                    sheets[current]["merges"].append((r1, r2 + 1, c1, c2 + 1))
        else:
            if current is not None:
                sheets[current]["rows"].append(split_quoted(line))
    return sheets


def build_workbook():
    wb = openpyxl.Workbook()
    ws = wb.active
    ws.title = "一张表"
    ws["A1"] = "hello"
    ws["B1"] = "with;semicolon"
    ws["C1"] = 'quote"inside'
    ws["A2"] = 3.5
    ws["B2"] = -7
    ws["C2"] = 1e-9
    ws["D2"] = 123456789.25
    ws["A3"] = True
    ws["B3"] = False
    ws["E7"] = "#REF!"
    ws.merge_cells("A5:B6")
    ws2 = wb.create_sheet("second")
    ws2["A1"] = "world"
    ws2["A2"] = 42
    ws2["F100"] = 9.5
    ws2.merge_cells("B2:D4")
    return wb


def unquote(field):
    field = field or ""
    if len(field) >= 2 and field.startswith('"') and field.endswith('"'):
        return field[1:-1].replace('""', '"')
    return field


def norm_cell(v):
    v = unquote(v) if isinstance(v, str) else v
    if v is None or v == "":
        return None
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, (int, float)):
        return repr(float(v))
    try:
        return repr(float(v))
    except (TypeError, ValueError):
        return v


def expected(wb):
    out = {}
    for ws in wb.worksheets:
        merges = set(
            (m.min_row - 1, m.max_row, m.min_col - 1, m.max_col)
            for m in ws.merged_cells.ranges
        )
        rows = {}
        max_row = 0
        max_col = 0
        for row in ws.iter_rows():
            for cell in row:
                if cell.value is None:
                    continue
                r, c = cell.row - 1, cell.column - 1
                rows[(r, c)] = cell.value
                max_row = max(max_row, r)
                max_col = max(max_col, c)
        for m in merges:
            max_row = max(max_row, m[1] - 1)
            max_col = max(max_col, m[3] - 1)
        grid = []
        for r in range(max_row + 1):
            grid.append([None] * (max_col + 1))
        for (r, c), v in rows.items():
            if isinstance(v, bool):
                grid[r][c] = "true" if v else "false"
            elif isinstance(v, (int, float)):
                grid[r][c] = repr(float(v))
            elif isinstance(v, str) and v.startswith("#") and v.endswith(("!", "?", "A")):
                grid[r][c] = "#ERR"
            else:
                grid[r][c] = v
        out[ws.title] = {"merges": merges, "rows": grid}
    return out


def main():
    if len(sys.argv) != 2:
        print("usage: check_xlsx_openpyxl.py <xls_csv_dump.exe>")
        return 2
    dump = sys.argv[1]
    wb = build_workbook()
    with tempfile.TemporaryDirectory() as td:
        path = Path(td) / "cross.xlsx"
        wb.save(path)
        lines_full = run_dump(dump, path)
        lines_fast = run_dump(dump, path, ["--fast"])
        if lines_full != lines_fast:
            print("full/fast mismatch")
            for a, b in zip(lines_full, lines_fast):
                if a != b:
                    print("  full: {!r}".format(a))
                    print("  fast: {!r}".format(b))
            return 1
    got = parse_dump(lines_full)
    want = expected(wb)
    if set(got) != set(want):
        print("sheet names differ: {} vs {}".format(sorted(got), sorted(want)))
        return 1
    fails = 0
    for name in want:
        g, w = got[name], want[name]
        if set(g["merges"]) != set(w["merges"]):
            print(
                "[{}] merges differ: {} vs {}".format(
                    name, sorted(g["merges"]), sorted(w["merges"])
                )
            )
            fails += 1
        for r in range(max(len(g["rows"]), len(w["rows"]))):
            row_g = g["rows"][r] if r < len(g["rows"]) else []
            row_w = w["rows"][r] if r < len(w["rows"]) else []
            for c in range(max(len(row_g), len(row_w))):
                cg = row_g[c] if c < len(row_g) else None
                cw = row_w[c] if c < len(row_w) else None
                ng, nw = norm_cell(cg), norm_cell(cw)
                if ng is None and nw is None:
                    continue
                if ng != nw:
                    print("[{}] r{}c{}: got {!r} want {!r}".format(name, r, c, cg, cw))
                    fails += 1
    if fails:
        print("{} mismatches".format(fails))
        return 1
    print("openpyxl cross-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
