import subprocess
import sys
import tempfile
from pathlib import Path

try:
    import openpyxl
except ImportError:
    print("openpyxl not installed, skipping")
    sys.exit(77)


def check(name: str, got, want, identical: bool = False) -> int:
    agree = got is want if identical else got == want
    if agree:
        return 0
    print(f"FAIL {name}: got {got!r} want {want!r}")
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: check_xlsx_write.py <xlsx_write_demo>")
        return 2
    demo = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as td:
        path = Path(td) / "out.xlsx"
        out = subprocess.run(
            [str(demo), str(path)],
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
        if out.returncode != 0:
            raise RuntimeError("demo failed: " + out.stdout + out.stderr)
        wb = openpyxl.load_workbook(path)
        if check("sheetnames", wb.sheetnames, ["Data", "隐藏表"]):
            return 1
        ws = wb["Data"]
        fails = 0
        fails += check("Data!A1", ws["A1"].value, "hello")
        fails += check("Data!B1", ws["B1"].value, "中文😀")
        fails += check("Data!C1", ws["C1"].value, 'quote"inside<>&')
        fails += check("Data!A2", ws["A2"].value, 3.5)
        fails += check("Data!B2", ws["B2"].value, -7)
        fails += check("Data!C2", ws["C2"].value, 1e-9)
        fails += check("Data!D2", ws["D2"].value, 123456789.25)
        fails += check("Data!A3", ws["A3"].value, True, identical=True)
        fails += check("Data!B3", ws["B3"].value, False, identical=True)
        fails += check("Data!E1", ws["E1"].value, "line1\r\nline2\tend")
        fails += check("Data!E2", ws["E2"].value, "a\rb")
        fails += check("Data!E3", ws["E3"].value, " \r ")
        fails += check("Data!E7", ws["E7"].value, "#REF!")
        ws2 = wb["隐藏表"]
        fails += check("隐藏表!state", ws2.sheet_state, "hidden")
        fails += check("隐藏表!A1", ws2["A1"].value, "x")
        fails += check("隐藏表!A2", ws2["A2"].value, 42)
    if fails:
        print(f"{fails} mismatches")
        return 1
    print("xlsx write cross-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
