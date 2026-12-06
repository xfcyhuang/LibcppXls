#!/usr/bin/env python3
"""加密读写交叉对拍。

1. C++ 写加密 demo（RC4 FILEPASS），msoffcrypto-tool 独立解密 Workbook 流，
   与未加密 demo 的 Workbook 流逐字节对比（仅 FILEPASS 记录本身除外）。
2. 真实 Excel 加密样本（msoffcrypto 仓库 XOR + RC4 CryptoAPI）：
   csv_dump --password 输出必须与 csv_dump 解密后明文逐行一致；错误路径必须报错。

依赖 msoffcrypto-tool 与 olefile（缺失返回 77 跳过）。

usage: check_encrypted.py <xls_write_demo> <xls_csv_dump>
"""

import io
import os
import subprocess
import sys
import tempfile

SRC_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(SRC_DIR)
ENC_DIR = os.path.join(ROOT_DIR, "Test", "files", "enc")

SAMPLES = [
    ("rc4cryptoapi_password.xls", "Password1234_"),
    ("xor_password_123456789012345.xls", "123456789012345"),
]


def die(msg: str) -> None:
    print(f"FAIL: {msg}")
    sys.exit(1)


def run_dump(dump: str, path: str, password: str | None,
             fast: bool = False) -> subprocess.CompletedProcess:
    cmd = [dump]
    if fast:
        cmd.append("--fast")
    if password is not None:
        cmd.append(f"--password={password}")
    cmd.append(path)
    return subprocess.run(cmd, capture_output=True, text=True,
                          encoding="utf-8")


def decrypt_to_file(src: str, password: str, dst: str) -> None:
    import msoffcrypto

    with open(src, "rb") as fh:
        office = msoffcrypto.OfficeFile(fh)
        office.load_key(password=password)
        with open(dst, "wb") as out:
            office.decrypt(out)


def workbook_stream(path: str) -> bytes:
    import olefile

    with olefile.OleFileIO(path) as ole:
        return ole.openstream("Workbook").read()


def main() -> int:
    try:
        import msoffcrypto  # noqa: F401
        import olefile  # noqa: F401
    except ImportError as exc:
        print(f"skip: {exc}")
        return 77
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    demo, dump = sys.argv[1], sys.argv[2]

    with tempfile.TemporaryDirectory() as tmp:
        plain = os.path.join(tmp, "plain.xls")
        enc = os.path.join(tmp, "enc.xls")
        filler = os.path.join(tmp, "filler.xls")
        res = subprocess.run([demo, plain, filler, filler, enc],
                             capture_output=True, text=True,
                             encoding="utf-8")
        if res.returncode != 0:
            die(f"write_demo failed: {res.stdout}{res.stderr}")

        import olefile  # noqa: F401

        stream_plain = workbook_stream(plain)
        stream_enc = workbook_stream(enc)

        decrypt_to_file(enc, "Password1234_", os.path.join(tmp, "dec.xls"))
        stream_dec = workbook_stream(os.path.join(tmp, "dec.xls"))

        if stream_dec[:8] != stream_plain[:8]:
            die("decrypted BOF differs from plain BOF")
        if stream_enc[8:10] != b"\x2f\x00":
            die("FILEPASS record not second in stream")
        fp_len = int.from_bytes(stream_enc[10:12], "little")
        file_pass = stream_enc[8:8 + 4 + fp_len]
        if len(file_pass) != 58:
            die(f"FILEPASS record size {len(file_pass)} != 58")
        # msoffcrypto zeroes the FILEPASS record id + payload in its output.
        if stream_dec[8:10] != b"\x00\x00" or stream_dec[10:12] != b"\x36\x00" \
                or any(stream_dec[12:66]):
            die("decrypted FILEPASS region not zero-padded as expected")
        # Decrypted stream == plain stream + FILEPASS record inserted after
        # the globals BOF; only other legitimate difference is BOUNDSHEET
        # lbPlyPos values, which keep their absolute (shifted) positions.
        pos = 0
        shift = 0
        while pos + 4 <= len(stream_plain):
            rid = int.from_bytes(stream_plain[pos:pos + 2], "little")
            rlen = int.from_bytes(stream_plain[pos + 2:pos + 4], "little")
            if pos + 4 + rlen > len(stream_plain):
                die(f"malformed plain stream record at {pos}")
            if rid == 0x0085 and shift == 58:
                got = int.from_bytes(stream_dec[pos + 62:pos + 66], "little")
                want = int.from_bytes(stream_plain[pos + 4:pos + 8], "little")
                if got != want + 58:
                    die(f"BOUNDSHEET lbPlyPos at {pos}: {got} != {want}+58")
                if stream_dec[pos + 66:pos + 4 + rlen + 58] != \
                        stream_plain[pos + 8:pos + 4 + rlen]:
                    die(f"BOUNDSHEET tail at {pos} differs")
            elif stream_dec[pos + shift:pos + 4 + rlen + shift] != \
                    stream_plain[pos:pos + 4 + rlen]:
                die(f"record at {pos} (id {rid:#x}) differs after decrypt")
            pos += 4 + rlen
            if pos == 8:
                shift = 58
        if len(stream_dec) != len(stream_plain) + 58:
            die("decrypted stream length mismatch")

        bad = run_dump(dump, enc, None)
        if bad.returncode == 0 or "requires password" not in bad.stdout:
            die(f"missing password not rejected: {bad.stdout}")
        bad = run_dump(dump, enc, "WrongPassword")
        if bad.returncode == 0 or "wrong password" not in bad.stdout:
            die(f"wrong password not rejected: {bad.stdout}")
        good = run_dump(dump, enc, "Password1234_")
        if good.returncode != 0:
            die(f"encrypted demo dump failed: {good.stdout}")
        if good.stdout != run_dump(dump, plain, None).stdout:
            die("encrypted demo dump differs from plain dump")
        if good.stdout != run_dump(dump, enc, "Password1234_",
                                   fast=True).stdout:
            die("fast-mode encrypted dump differs from full dump")

        for name, password in SAMPLES:
            src = os.path.join(ENC_DIR, name)
            if not os.path.isfile(src):
                die(f"sample missing: {src}")
            dec_path = os.path.join(tmp, name + ".dec.xls")
            decrypt_to_file(src, password, dec_path)
            expect = run_dump(dump, dec_path, None)
            if expect.returncode != 0:
                die(f"decrypted sample {name} dump failed: {expect.stdout}")
            for fast in (False, True):
                got = run_dump(dump, src, password, fast=fast)
                if got.returncode != 0:
                    die(f"sample {name} dump failed: {got.stdout}")
                if got.stdout != expect.stdout:
                    die(f"sample {name} dump differs from decrypted dump")
            bad = run_dump(dump, src, "not-the-passwd")
            if bad.returncode == 0 or "wrong password" not in bad.stdout:
                die(f"sample {name} wrong password not rejected")
            bad = run_dump(dump, src, "not-the-password")
            want = "invalid argument" if "xor" in name else "wrong password"
            if bad.returncode == 0 or want not in bad.stdout:
                die(f"sample {name} 16-unit password: want {want}: {bad.stdout}")

    print("ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
