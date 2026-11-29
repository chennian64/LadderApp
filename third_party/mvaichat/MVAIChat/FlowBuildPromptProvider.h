#ifndef FLOWBUILDPROMPTPROVIDER_H
#define FLOWBUILDPROMPTPROVIDER_H

#ifndef STANDALONE_AI

#include <QString>
#include <QStringList>
#include <QList>
#include "FlowReferenceExtractor.h"
class INodeToolEngine;

class FlowBuildPromptProvider
{
public:
    /// 组合流程构建 system prompt
    /// @param projectDir 项目根目录（用于查找 .flow 参考文件）
    /// @return 增强后的完整 system prompt
    static QString composeFlowBuildPrompt(INodeToolEngine* engine, const QString& projectDir = QString(),
                                          bool flowToolsEnabled = true);

    /// 判断用户消息是否包含流程构建意图
    /// NOTE: currently unused. The node-editor window (AIChatDialog::WithNodeEditor) is the gate
    /// by itself now: this matcher produced measured false negatives on real requests
    /// ("帮我创建一个检测…" hit neither tier) and silently stripped every node tool for the whole
    /// round. Kept for entry points that cannot rely on the window mode.
    static bool isFlowBuildIntent(const QString& userMessage);

private:
    /// 构建参考流程示例章节
    /// @param references 参考流程结构列表
    /// @return 格式化的 markdown 章节（"## Reference Flow Examples"）
    static QString buildReferenceFlowSection(const QList<FlowReference>& references);

    /// 构建流程构建步骤引导章节
    /// @param flowToolsEnabled IR 工具(flow_*)是否已下发给模型: 关闭时不提这些工具, 免得模型去调不存在的名字
    /// @return 格式化的步骤序列描述
    static QString buildStepGuideSection(bool flowToolsEnabled);
};

#endif // STANDALONE_AI
#endif
