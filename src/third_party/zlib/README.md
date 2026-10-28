# zlib

zlib 1.3.2.1（upstream 开发版标签 "-motley"，非 fork）最小化拷贝，仅用于 xlsx
ZIP 容器的 DEFLATE 解压（`inflateInit2` 裸流模式）与 CRC32 校验。

- 来源：zlib 1.3.2.1 官方源码树，`zlib.h` 内 `ZLIB_VERSION` 可查证
- 拷贝范围：全部 15 个 `.c` + 11 个 `.h` + `LICENSE`（约 1 MB，未裁剪
  deflate/gzwrite 等写出侧，为将来 xlsx 写出预留）
- `zconf.h` 树内已预生成，无需配置步骤
- 构建：`cppxls_zlib` 静态库（C），`-w` 关告警，与 `cppxls_botan` 同一模式
  （ASan/硬化编排镜像 botan 块）；对 `import std;` 翻译单元不可见
- 许可：zlib license，见 `LICENSE`
- 升级方法：从上游树原样覆盖本目录全部文件
