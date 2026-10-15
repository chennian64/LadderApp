# docs/refs —— 外部规范基准（IEC 61131-10 / PLCopen TC6）

本目录存放**外部规范的原始副本**，是相关代码实现的**唯一判定基准**。实现代码里的
schema 约束注释（如 `PlcOpenLd.cpp` / `PlcOpenSfc.cpp` 头部与逐条注释）都以本目录文件
为准核对过；**不要**凭记忆改这些文件的解释，要改先改这里（连同 sha1）。

## 文件清单与来源

| 文件 | 大小 | sha1 | 来源 |
|------|------|------|------|
| `tc6_xml_v201.xsd` | 85,975 B | `65587a0e3704f71bffcd59819941a5f69bf9c5ce` | PLCopen TC6 XML v2.01 官方 schema（`http://www.plcopen.org/xml/tc6_0201`） |
| `TC6_XML_V101.pdf` | 693,723 B | `1ceb9d9368e9fd0f0b645d3ccb06a7ac0ff5d2a8` | PLCopen TC6 XML v1.01 官方规范文档（PDF，含对 schema 的说明性文字） |

> 两个文件均为只读基准：**不要编辑**。若对规范理解有变，先在这里换版本（并更新 sha1），
> 再改代码注释与实现。本目录文件不进构建，仅作文档基准。

## 使用者

- `ieccore/src/PlcOpen{Ld,Sfc,Xml}.cpp`（LD/SFC/FBD 图形交换）—— 2026-10-14 按
  `tc6_xml_v201.xsd` 逐条核对落地，记录见
  `docs/IEC61131-10-LD-SFC图形交换落地记录-2026-10-14.md` §2（9 条 schema 硬约束表）。
- v2.01 与 v1.01 的差异以 v2.01 为准（v2.01 是 v1.01 的修订版；本仓库代码按 v2.01 写）。
