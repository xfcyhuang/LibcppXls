# libxml2

libxml2 2.16.0 最小化裁剪拷贝，仅用于 xlsx 部件的 XML 流式解析
（`xmlReaderForMemory`，经 `src/core/xmllib.cpp` 桥接 TU 隔离）。

- 拷贝范围（相对上游树）：
  - 基础 19 个 `.c` + `xmlreader.c` + `xmlsave.c`
  - `include/libxml`（公共头）、`include/private`（私有头）
  - `libxml.h`、`timsort.h`、`codegen/*.inc`（chvalid/encoding 的字符表）
  - `config.h.cmake.in`、`include/libxml/xmlversion.h.in`（模板）
  - `Copyright`（MIT）
- 特性裁剪：由项目 `CMakeLists.txt` 复刻上游两个 `configure_file` 生成
  `config.h` 与 `libxml/xmlversion.h`；开启 READER/PUSH/THREADS/ISO8859X/
  OUTPUT，关闭 ICONV/ICU/MODULES/SCHEMAS/XPATH/RELAXNG/HTML/CATALOG/C14N/
  XINCLUDE/XPTR/WRITER/VALID/REGEXPS/PATTERN/DEBUG/LEGACY/HTTP/ZLIB/SAX1
- 构建：`cppxls_xml` 静态库（C），`-w`，定义 `LIBXML_STATIC`（PUBLIC，
  静态消费 TU 必须可见），WIN32 链接 `bcrypt`（getentropy 后端）
- 升级方法：从上游 2.16.x 树按上述清单原样覆盖；若上游模板变量有增减，
  同步修改 `CMakeLists.txt` 中 `WITH_*` 集合与两个 `configure_file`
- 许可：MIT，见 `Copyright`（`dict.c`/`list.c` 头部附带各自版权声明）
