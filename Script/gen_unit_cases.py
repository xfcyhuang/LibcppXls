#!/usr/bin/env python3
"""从单元测试注册表取用例名，供 CTest 逐例登记。

注册表是 Test/unit.cpp 里的函数封装器表，一行一个用例（80 列放不下的折成两行）。
输出用例名，每行一个。注册表、Test/unit_cases.hpp 里的原型与 Test/case_*.cpp 里的
用例定义三者有任何脱节，都以退出码 1 拒绝，配置随之失败——CTest 的逐例清单
不会再与注册表漂移。

usage: gen_unit_cases.py <source root>
"""

import re
import sys
from pathlib import Path

ROW = re.compile(r'\{"([a-z0-9_]+)",\s*\[\] \{ return (case_[a-z0-9_]+)\(\); \}\},')
DEFINITION = re.compile(r"^auto (case_[a-z0-9_]+)\(\) -> int \{", re.M)
PROTOTYPE = re.compile(r"^auto (case_[a-z0-9_]+)\(\) -> int;$", re.M)
TABLE_OPEN = "const CaseEntry karr_cases[]{"
TABLE_CLOSE = "};"


def table_names(registry: str) -> list[str]:
    lines = registry.splitlines()
    if lines.count(TABLE_OPEN) != 1:
        raise ValueError("registry table not found exactly once")
    names = []
    number = lines.index(TABLE_OPEN) + 1
    while number < len(lines):
        first = number
        text = lines[number].strip()
        if text == TABLE_CLOSE:
            break
        if text and not text.endswith("},"):
            if number + 1 >= len(lines):
                raise ValueError(
                    f"unterminated registry row {first + 1}: {text}")
            number += 1
            text += " " + lines[number].strip()
        match = ROW.fullmatch(text) if text else None
        if text and match is None:
            raise ValueError(f"unrecognized registry line {first + 1}: {text}")
        if match is not None:
            if match.group(1) in names:
                raise ValueError(f"duplicate case: {match.group(1)}")
            if match.group(2) != "case_" + match.group(1):
                raise ValueError(
                    f"row {match.group(1)} calls {match.group(2)}")
            names.append(match.group(1))
        number += 1
    else:
        raise ValueError("registry table not closed")
    if not names:
        raise ValueError("registry table is empty")
    return names


def case_names(registry: str, sources: list[str], decls: str) -> list[str]:
    names = table_names(registry)
    defined = []
    for source in sources:
        defined += DEFINITION.findall(source)
    declared = PROTOTYPE.findall(decls)
    registered = {"case_" + name for name in names}
    unregistered = sorted(set(defined) - registered)
    undefined = sorted(registered - set(defined))
    undeclared = sorted(set(defined) - set(declared))
    without_definition = sorted(set(declared) - set(defined))
    if unregistered:
        raise ValueError("defined but unregistered: " + " ".join(unregistered))
    if undefined:
        raise ValueError("registered but undefined: " + " ".join(undefined))
    if undeclared:
        raise ValueError("defined but undeclared: " + " ".join(undeclared))
    if without_definition:
        raise ValueError(
            "declared but undefined: " + " ".join(without_definition))
    return names


def registry_names(root: Path) -> list[str]:
    registry = (root / "Test" / "unit.cpp").read_text(encoding="utf-8")
    decls = (root / "Test" / "unit_cases.hpp").read_text(encoding="utf-8")
    sources = [
        path.read_text(encoding="utf-8")
        for path in sorted((root / "Test").glob("case_*.cpp"))]
    return case_names(registry, sources, decls)


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: gen_unit_cases.py <source root>", file=sys.stderr)
        return 2
    try:
        names = registry_names(Path(sys.argv[1]))
    except ValueError as exc:
        print(f"unit case registry invalid: {exc}", file=sys.stderr)
        return 1
    print("\n".join(names))
    return 0


if __name__ == "__main__":
    sys.exit(main())
