#!/usr/bin/env python3
"""单元测试注册表的一致性检查。

生成脚本从 Test/unit.cpp 的注册表读出的用例名，必须与 xls_unit --list 的输出逐行一致；
注册表、Test/unit_cases.hpp 里的原型与 Test/case_*.cpp 里的用例定义有任何脱节，
生成脚本都必须拒绝，而且拒绝的理由要对得上。

usage: check_unit_cases.py <xls_unit>
"""

import subprocess
import sys
from pathlib import Path

import gen_unit_cases as GEN

ROOT_DIR = Path(__file__).resolve().parent.parent

ONE_LINE = '    {"alpha", [] { return case_alpha(); }},'
TWO_LINE = '    {"beta_one",\n     [] { return case_beta_one(); }},'
SOURCES = {
    "alpha": "auto case_alpha() -> int {\n  return 0;\n}\n",
    "beta_one": "auto case_beta_one() -> int {\n  return 0;\n}\n",
    "delta": "auto case_delta() -> int {\n  return 0;\n}\n",
}
DECLS = ("auto case_alpha() -> int;\n"
         "auto case_beta_one() -> int;\n")


def table(*rows: str) -> str:
    return "\n".join(("const CaseEntry karr_cases[]{", *rows, "};"))


GOOD = table(ONE_LINE, TWO_LINE)


def check(name: str, got, want) -> int:
    if got == want:
        return 0
    print(f"FAIL {name}: got {got!r} want {want!r}")
    return 1


def rejects(name: str, registry: str, sources: list[str], reason: str,
            decls: str = DECLS) -> int:
    try:
        GEN.case_names(registry, sources, decls)
    except ValueError as exc:
        if reason in str(exc):
            return 0
        print(f"FAIL {name}: rejected for another reason: {exc}")
        return 1
    print(f"FAIL {name}: accepted")
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: check_unit_cases.py <xls_unit>")
        return 2
    alpha = [SOURCES["alpha"]]
    both = alpha + [SOURCES["beta_one"]]
    fails = check("order", GEN.case_names(GOOD, both, DECLS),
                  ["alpha", "beta_one"])
    fails += check("blank lines and CRLF", GEN.case_names(
        table(ONE_LINE, "", TWO_LINE).replace("\n", "\r\n"), both, DECLS),
        ["alpha", "beta_one"])
    fails += rejects("two tables", GOOD + "\n\n" + GOOD, both,
                     "not found exactly once")
    fails += rejects("duplicate", table(ONE_LINE, ONE_LINE), alpha,
                     "duplicate case")
    fails += rejects("name vs function", table(
        ONE_LINE.replace("case_alpha", "case_beta_one"), TWO_LINE), both,
        "calls case_")
    fails += rejects("defined but unregistered", GOOD,
                     both + [SOURCES["delta"]], "defined but unregistered")
    fails += rejects("registered but undefined", GOOD, alpha,
                     "registered but undefined")
    fails += rejects("prototype without definition", GOOD, both,
                     "declared but undefined:",
                     decls=DECLS + "auto case_delta() -> int;\n")
    fails += rejects("definition without prototype", GOOD, both,
                     "defined but undeclared",
                     decls="auto case_alpha() -> int;\n")
    fails += rejects("unrecognized line in table", table(
        ONE_LINE, '    {"beta_one", unit::case_beta_one},'), alpha,
        "unrecognized registry line")
    fails += rejects("row without trailing comma", table(
        ONE_LINE, TWO_LINE.rstrip(",")), both, "unrecognized registry line")
    fails += rejects("table not closed", GOOD.rsplit("};", 1)[0], both,
                     "registry table not closed")
    fails += rejects("table not found", "int main() {}", [],
                     "registry table not found", "")
    fails += rejects("empty table", table(), [], "registry table is empty", "")
    if fails:
        return 1
    try:
        names = GEN.registry_names(ROOT_DIR)
    except ValueError as exc:
        print(f"FAIL registry: {exc}")
        return 1
    listed = subprocess.run(
        [sys.argv[1], "--list"], capture_output=True, text=True,
        encoding="utf-8")
    fails = check("xls_unit --list exit code", listed.returncode, 0)
    fails += check("xls_unit --list", listed.stdout.splitlines(), names)
    if fails:
        return 1
    print("unit case registry OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
