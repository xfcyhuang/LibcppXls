# Botan（按需裁剪副本）

本目录存放 [Botan](https://botan.randombit.net/) 3.14.0 的最小化 amalgamation 副本，
仅包含本库 `.xls` 文件加密（FILEPASS：RC4 / RC4 CryptoAPI / XOR 验证）所需的
MD5、SHA-1、RC4 三个算法及其基类依赖。

生成方式（上游源码树 `../botan`，commit `5bec1c894afde19f54e4a254150a5b1e491872a8`）：

```sh
python configure.py --minimized-build --enable-modules=md5,sha1,rc4 \
    --amalgamation --cc=clang --os=windows
# 产物：botan_all.h + botan_all.cpp（加载模块：base hash hex md5 mdx_hash rc4 rng sha1 stream utils）
```

- 许可证：Simplified BSD License，见 `license.txt`（原样保留）
- 以普通 C++20 翻译单元编译（`-w`，不参与 `import std;` 模块构建）
- 上游升级时按上述命令重新生成并整体替换本目录三个文件
