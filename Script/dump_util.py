import csv
import io
import subprocess

csv.field_size_limit(10 ** 7)

ESCAPES = {"n": "\n", "r": "\r", "t": "\t", "\\": "\\"}


def run_program(cmd) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )


def run_dump(dump_exe, path, extra=()) -> subprocess.CompletedProcess:
    return run_program([dump_exe, str(path), *extra])


def unescape(text: str) -> str:
    if "\\" not in text:
        return text
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == "\\" and i + 1 < len(text) and text[i + 1] in ESCAPES:
            out.append(ESCAPES[text[i + 1]])
            i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def parse_row(line: str) -> list[str]:
    row = next(csv.reader(io.StringIO(line), delimiter=";", quotechar='"'), None)
    return row if row is not None else []


def split_sheets(lines: list[str]) -> dict[str, list[str]]:
    sheets = {}
    current = None
    for line in lines:
        if line.startswith("=== "):
            current = line[4:]
            sheets[current] = []
        elif current is not None:
            sheets[current].append(line)
    return sheets


def sheet_lines(lines: list[str], name: str) -> list[str]:
    header = f"=== {name}"
    rows = split_sheets(lines).get(name)
    if rows is None:
        raise RuntimeError(f"sheet header missing: {header}")
    return rows


def take_merges(rows: list[str]):
    if rows and rows[0].startswith("#merges"):
        spec = rows[0][len("#merges"):].strip()
        rows = rows[1:]
        merges = []
        if spec:
            for part in spec.split(";"):
                merges.append(tuple(int(x) for x in part.split(",")))
        return rows, merges
    return rows, None


def parse_dump(lines: list[str]) -> dict:
    header = lines[0]
    if not header.startswith("sheets: "):
        raise RuntimeError("bad header: " + header)
    sheets = {}
    for name, rows in split_sheets(lines).items():
        rows, merges = take_merges(rows)
        sheets[name] = {
            "merges": [
                (r1, r2 + 1, c1, c2 + 1) for r1, r2, c1, c2 in merges or []
            ],
            "rows": [parse_row(line) for line in rows],
        }
    return sheets
