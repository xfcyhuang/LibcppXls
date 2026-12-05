# 全库迁到 C++ 命名模块，每目录一个模块

自有代码从「`.hpp` + `#pragma once`」整体迁到命名模块：`cppxls.core`、`cppxls.ole`、`cppxls.formula`、`cppxls.xls`、`cppxls.xlsx`，每个模块一个接口单元（只放导出声明）加若干实现单元。`cpp26.md` 现行条文是「自有代码优先命名模块、`.hpp` 过渡期渐退」，本项目不再留过渡期。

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
- CMake 最低版本升到 3.28（CMP0155）；std PCM 挂为每个翻译单元的 `OBJECT_DEPENDS`——std PCM 内容变了而模块 BMI 未重建时，clang 不给诊断直接崩溃
- 硬化编排下模块 BMI 必须带 `-fstack-protector-strong`；三编排本是独立构建树
- 导出的 `constexpr` 实体全程序唯一（头文件模式下每个翻译单元一份）
