# 全库迁到 C++ 命名模块，每目录一个模块

自有代码从「`.hpp` + `#pragma once`」整体迁到命名模块：`cppxls.core`、`cppxls.ole`、`cppxls.formula`、`cppxls.xls`、`cppxls.xlsx`，每个模块一个接口单元（放导出声明，以及在 `export` 块之外、供同模块多个实现单元共用的内部声明，不放函数定义）加若干按职责划分的实现单元。`cpp26.md` 现行条文是「自有代码优先命名模块、`.hpp` 过渡期渐退」，本项目不再留过渡期。已由 issue #31 落实——五个接口单元 `src/<目录>/<目录>.cppm` 以 `export namespace cppxls::<目录>` 整体导出各目录原先公开头的声明，`src` 下 19 个首方头删除，18 个实现单元与 8 个测试翻译单元在同一提交切换；`src/core/botan.hpp` 的 Botan C ABI 垫层声明并入 `core.cppm` 导出，Botan 头只出现在实现单元 `src/core/botan.cpp` 的全局模块片段；`Test` 下三个夹具头（`args.hpp`、`synth.hpp`、`xml_fixtures.hpp`）当时保留头文件形态，用到的模块在头内自带 `import`（自包含，不依赖包含方），「不留首方 `.hpp`」以 `src` 为界；测试夹具成为模块一事其后由 issue #33 落实——合成器 `synth.hpp` 拆成两个测试模块 `cppxls.test.fixture`（手工夹具）与 `cppxls.test.corpus`（基准语料生成器），各由接口单元 `Test/fixture.cppm`、`Test/corpus.cppm` 与同名实现单元组成，由静态库 `cppxls_test_support` 承载，实现不再放在头文件里，`args.hpp` 与 `xml_fixtures.hpp` 仍保留头文件形态；构建为一个静态库 `cppxls` 装五个接口单元与全部实现单元。原头里只供模块内部与测试使用的声明（如 `xlsx::detail::zip_pack`）照旧导出，收导出面不在本决策的落实范围内；原先并举的另一个例子 `core::botanc`（Botan C ABI 垫层）其后已在 issue #34 撤下。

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
- 接口单元有非导出段（issue #33 落实）：实现单元按职责拆开后，被多个实现单元共用的内部类型与函数在接口单元里、`export` 块之外声明，对同模块的实现单元可见、对导入方不可见；只被一个实现单元用的仍留在该单元的匿名命名空间里。非导出段只放声明与类型定义，函数定义在实现单元。导出的函数模板是「接口单元不放函数定义」的例外：模板要在导入方实例化，定义必须对导入方可见，而 `src` 下没有首方头文件；目前只有 `cppxls::xlsx::readonly_consume` 一处，记在 ADR-0009。同名的内部函数不能靠匿名命名空间遮蔽——同一模块的另一个实现单元里若有同名同签名的匿名函数，对它的调用会与接口单元的声明并入同一重载集而二义，这时两份只能留一份
