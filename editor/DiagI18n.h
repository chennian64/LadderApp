#pragma once
// 无 Qt 底层（stengine/ieccore/irvm/runtime/common）的拼接式中文诊断，
// 在显示端（MessagePanel::AddMessage）做短语级英文化（i18n 方案 B）。
// 译文经 QCoreApplication::translate("Diag", <中文短语>) 查表：
// en 模式命中条目逐短语替换（最长优先）；zh/其它语言查不到 → 空表直通，
// 原串原样返回（恒等零影响）。后续做语义级模板化（方案 A）时，
// 本词表可直接复用为素材（build/diag_frags.tsv + build/gen_diag_i18n.py）。
#include <QString>

namespace DiagI18n {
QString Translate(const QString& msg);
}
