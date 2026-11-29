#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>
#include "FileToolEngine.h"   // ToolDef

// AI 工具侧的流程源码(IR)入口: .flowsrc <-> .flow。
// 与 flowc.exe 共用 FlowCLI 的 Catalog/FlowCompiler/FlowSrcParser, 只依赖 QtCore,
// 不碰场景、不实例化节点, 因此可以在任何线程调用, 也不会触发相机/PLC 初始化。
//
// 所有方法都返回可直接回给模型的 JSON, 失败时带 ok=false + error, 不抛异常。
class FlowSourceTools
{
public:
    // {keyword?, type?, include_params?}
    //   带 type: 返回该节点的端口与参数(替代让模型猜参数名/枚举值)
    //   不带:    返回匹配的节点清单(save_name/caption/category)
    static QJsonObject catalog(const QJsonObject& args);

    // {path} -> {ok, path, source, nodes, connections}
    // 把 .flow 反编译成 .flowsrc 文本, 模型改完再用 flow_build 编回去
    static QJsonObject read(const QJsonObject& args);

    // {source?, path?} -> {ok, diagnostics:[{path,code,message,allowed,warning}]}
    // 只校验不落盘, 与 flow_build 走同一条代码路径: check 通过 = build 能生成
    static QJsonObject check(const QJsonObject& args);

    // {source?, path?, out_path?, overwrite?} -> {ok, path, bytes, nodes, connections, warnings}
    // 有错误时不写文件; out_path 已存在且 overwrite 不为 true 时拒绝覆盖
    static QJsonObject build(const QJsonObject& args);

    // 4 个工具的定义(catalog/read/check/build)。节点编辑器从 NodeToolEngine 拿到同一份,
    // 独立 AI 助手没有节点引擎, 直接从这里取 —— 这类工具只碰文件, 不需要场景。
    static QVector<ToolDef> toolDefinitions();

    // 独立助手用的简短指南(没有场景, 只能走 .flowsrc 文本路线)
    static QString irGuide();
};
