#pragma once
// 内置标准库目录（CODESYS "输入助手"里那棵 库 → 分组 → 条目 树的底料）。
//
// 我们没有一个真正的"库"子系统（TON/CTU/RS 这些都是各自硬编码的 ELEM_* 常量
// 加专属对话框），所以这里用一张静态表把它们按 CODESYS Standard 库的分组口径
// 归置出来：条目带类型、版本串、文档正文、形参接口，以及落地的 MNU_* 命令码。
// stengine 认识的内建函数（ABS/MIN/MAX/SQRT/SEL…）没有对应的梯形图元件，
// insertCmd 留 0，由输入助手生成一个 ST_CALL 调用盒落地。
#include <QList>

struct StCallPouInfo;

// 内置标准库全部条目（不依赖工程）
QList<StCallPouInfo> StandardLibraryCatalog();

// 从 POU 源码开头抽一段注释当文档（(* ... *) 或连续 // 行）；没有则返回空
QString LeadingCommentToDoc(const QString& stSource);
