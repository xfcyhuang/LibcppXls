import io
import subprocess
import sys
import tempfile
from pathlib import Path

try:
    import openpyxl
    from msoffcrypto.method.ecma376_agile import ECMA376Agile
except ImportError:
    print("openpyxl/msoffcrypto not installed, skipping")
    sys.exit(77)

PASSWORD = "S3cret-Pw!"


def run_dump(dump_exe, path, extra=()):
    out = subprocess.run(
        [dump_exe, str(path), *extra],
        capture_output=True,
        text=True,
        encoding="utf-8",
    )
    return out.returncode, out.stdout, out.stderr


def build_workbook():
    wb = openpyxl.Workbook()
    ws = wb.active
    ws.title = "加密表"
    ws["A1"] = "secret"
    ws["B2"] = 99.5
    ws["C3"] = True
    ws.merge_cells("A5:B6")
    ws2 = wb.create_sheet("two")
    ws2["A1"] = "world"
    return wb


def main():
    if len(sys.argv) != 2:
        print("usage: check_xlsx_encrypted.py <xls_csv_dump.exe>")
        return 2
    dump = sys.argv[1]
    wb = build_workbook()
    with tempfile.TemporaryDirectory() as td:
        plain = Path(td) / "plain.xlsx"
        wb.save(plain)
        buf = io.BytesIO()
        wb.save(buf)
        encrypted = Path(td) / "enc.xlsx"
        encrypted.write_bytes(
            ECMA376Agile.encrypt(PASSWORD, io.BytesIO(buf.getvalue()))
        )

        rc, out_plain, _ = run_dump(dump, plain)
        if rc != 0:
            print("plain dump failed: " + out_plain)
            return 1

        rc, out_enc, err_enc = run_dump(dump, encrypted, ["--password=" + PASSWORD])
        if rc != 0:
            print("encrypted dump failed: " + out_enc + err_enc)
            return 1
        if out_enc != out_plain:
            print("encrypted vs plain mismatch")
            for a, b in zip(out_plain.splitlines(), out_enc.splitlines()):
                if a != b:
                    print("  plain: {!r}".format(a))
                    print("  enc:   {!r}".format(b))
            return 1

        rc_fast, out_fast, _ = run_dump(
            dump, encrypted, ["--password=" + PASSWORD, "--fast"]
        )
        if rc_fast != 0 or out_fast != out_enc:
            print("fast/full mismatch on encrypted file")
            return 1

        rc_bad, out_bad, _ = run_dump(dump, encrypted, ["--password=WRONG"])
        if rc_bad == 0 or "wrong password" not in out_bad:
            print("wrong password accepted: " + out_bad)
            return 1

        rc_none, out_none, _ = run_dump(dump, encrypted)
        if rc_none == 0 or "password required" not in out_none:
            print("missing password accepted: " + out_none)
            return 1

    print("encrypted xlsx cross-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
