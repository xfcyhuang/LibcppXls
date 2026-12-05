# XML 解析换自研 tag 级流式扫描器，放弃「零手写解析」原则

> 深度上限、有意分歧清单、libxml2 回滚路径与内存安全约束由 ADR-0008 定稿。

`core::xml_*`（`src/core/xml.{hpp,cpp}`）的内部实现由 libxml2 xmlReader 换为自研 OOXML 子集 tag 级流式扫描器：拉取事件语义（ElemOpen 自闭合单事件/EndElem/Text/End/Error；注释·PI·decl 跳过；CDATA 归 Text；根外文本不产事件）与原实现逐点对齐。`XmlCursor` 内部状态即扫描器状态，公共 API 签名冻结——`src/xlsx/seq.cpp`、`src/xlsx/reader.cpp`、`src/core/ooxml_crypt.cpp` 三个消费方零改动。

## Considered Options

- 保留 libxml2（现状）：拒绝——分层基准定谳 libxml 逐节点步进占 xlsx 读总耗 46–77%，是第一热点；扫描器原型对拍（事件流逐字节一致 + 截断模糊判集零分歧）实测 1.87–2.70×（#3 验收门 1.5×）
- 扫描器 + libxml 错误路径回落：拒绝——流式游标中途回落需重放已消费事件，消费方结构无法支持；预扫一遍校验再走真扫则使净收益折半
- 整体替换（本 ADR）：接受——libxml2 vendored 副本与 `cppxls_xml` 目标保留在树（`src/core/xmllib.cpp` 桥接 TU 不再被引用，回滚 = revert 本提交）

## Consequences

- **有意子集分歧（接受面收窄，唯一一类）**：带 DOCTYPE（含内部子集）的部件、UTF-16 编码部件——libxml 收、扫描器拒（`kParse`）。ECMA-376 部件规范不携带 DOCTYPE；错误码面不变，消息文本由 libxml 文案换为 `xml: parse error at offset N`
- 扫描器硬化面（对拍即判集对齐依据）：重复限定名属性拒、闭标签与开标签栈匹配校验拒、文本 `]]>`/非法控制字符拒、根后杂质/根前非空白拒、未定义实体拒、名字符 XML 1.0 表校验、EOL 规范化（CRLF/CR→LF，文本与 CDATA）、属性值原始空白折算空格（§3.3.3 无条件阶段）、嵌套深度上限 100 万封 int 溢出 UB
- 语义凭证：156 用例（含 `xml_scan_gates` 门用例、加密 KAT、openpyxl/xlrd 对拍）三编排全绿；`XmlCursor` 删拷贝构造（视图指向 `vec_data`，拷贝即悬垂）；`-Wunsafe-buffer-usage` 探针对新 TU 零诊断
- 实测收益（分层基准 L 档，同机同态 A/B，KDF 计时为机器状态对照）：xlsx 完整管线 dense −35% / sst −41% / rich −45%；seq 流式 dense −43% / sst −44% / rich −47%；稀疏远端 seq 提速比升至 91×
- libxml2 仍在构建产物中链接（死重 ~1MB）；若确认无回滚诉求，后续批次可下架 `cppxls_xml` 目标与 `src/core/xmllib.cpp`
