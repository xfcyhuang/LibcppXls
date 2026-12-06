# 全库迁到 C++ 命名模块，每目录一个模块

自有代码从「`.hpp` + `#pragma once`」整体迁到命名模块：`cppxls.core`、`cppxls.ole`、`cppxls.formula`、`cppxls.xls`、`cppxls.xlsx`，每个模块一个接口单元（只放导出声明）加若干实现单元。`cpp26.md` 现行条文是「自有代码优先命名模块、`.hpp` 过渡期渐退」，本项目不再留过渡期。已由 issue #31 落实——五个接口单元 `src/<目录>/<目录>.cppm` 以 `export namespace cppxls::<目录>` 整体导出各目录原先公开头的声明，`src` 下 19 个首方头删除，18 个实现单元与 8 个测试翻译单元在同一提交切换；`src/core/botan.hpp` 的 Botan C ABI 垫层声明并入 `core.cppm` 导出，Botan 头只出现在实现单元 `src/core/botan.cpp` 的全局模块片段；`Test` 下三个夹具头（`args.hpp`、`synth.hpp`、`xml_fixtures.hpp`）保留头文件形态，用到的模块在头内自带 `import`（自包含，不依赖包含方），「不留首方 `.hpp`」以 `src` 为界，测试夹具成为模块留给后续决策；构建为一个静态库 `cppxls` 装五个接口单元与全部实现单元。原头里只供模块内部与测试使用的声明（如 `xlsx::detail::zip_pack`、`core::botanc`）照旧导出，收导出面不在本决策的落实范围内。

## 依赖方向

- `core` 不依赖其他模块；`ole` 与 `formula` 只依赖 `core`
- `xls` 与 `xlsx` 各自依赖 `core`、`ole`、`formula`；两个引擎互不 `import`

## Considered Options

- 维持 `.hpp`：拒绝——规范已转向命名模块，且库无仓库外调用方需要头文件
- 每个头文件一个模块（约 20 个）：拒绝——粒度过细，与「目录即格式」不一致
- 单一模块 `cppxls`：拒绝——接口单元过大，引擎间边界消失

## Consequences

- 不留头文件兼容层
- 五个模块须在同一提交一次切换：同一份声明不能一部分翻译单元 `#include`、另一部分 `import`（跨翻译单元 `undefined symbol`，同翻译单元声明冲突）
- CMake 最低版本升到 3.28（CMP0155）；std PCM 挂为每个翻译单元的 `OBJECT_DEPENDS`——std PCM 内容变了而模块 BMI 未重建时，clang 不给诊断直接崩溃。接口单元是文件集成员，不在目标的 `SOURCES` 属性里，只靠遍历源文件挂依赖会漏掉它们，五个接口单元须显式点名；此前记的「须在文件进入文件集之前设置」不准确，CMake 4.3.2 实测与设置顺序无关（issue #31 落实时更正）
- 硬化编排下模块 BMI 必须带 `-fstack-protector-strong`；三编排本是独立构建树
- 导出的 `constexpr` 实体全程序唯一（头文件模式下每个翻译单元一份）
