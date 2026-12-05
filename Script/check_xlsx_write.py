import subprocess
import sys
import tempfile
from pathlib import Path

try:
    import openpyxl
except ImportError:
    print("openpyxl not installed, skipping")
    sys.exit(77)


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
        assert wb.sheetnames == ["Data", "隐藏表"], wb.sheetnames
        ws = wb["Data"]
        assert ws["A1"].value == "hello", ws["A1"].value
        assert ws["B1"].value == "中文😀", ws["B1"].value
        assert ws["C1"].value == 'quote"inside<>&', ws["C1"].value
        assert ws["A2"].value == 3.5, ws["A2"].value
        assert ws["B2"].value == -7, ws["B2"].value
        assert ws["C2"].value == 1e-9, ws["C2"].value
        assert ws["D2"].value == 123456789.25, ws["D2"].value
        assert ws["A3"].value is True, ws["A3"].value
        assert ws["B3"].value is False, ws["B3"].value
        assert ws["E1"].value == "line1\r\nline2\tend", repr(ws["E1"].value)
        assert ws["E2"].value == "a\rb", repr(ws["E2"].value)
        assert ws["E3"].value == " \r ", repr(ws["E3"].value)
        assert ws["E7"].value == "#REF!", ws["E7"].value
        ws2 = wb["隐藏表"]
        assert ws2.sheet_state == "hidden", ws2.sheet_state
        assert ws2["A1"].value == "x", ws2["A1"].value
        assert ws2["A2"].value == 42, ws2["A2"].value
    print("xlsx write cross-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
