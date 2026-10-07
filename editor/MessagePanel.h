#pragma once
// 消息输出面板：编译/检查诊断列表（严重度图标 + 消息 + 定位）。
// 双击带定位的消息可跳转到对应编辑器行（ST/IL），SFC 则按 element 定位到画布图元
//（SFC 没有"源码行"，行号恒 0）。
#include <QTreeWidget>

class MessagePanel : public QTreeWidget
{
    Q_OBJECT
public:
    enum Severity { Info, Warning, Error };

    explicit MessagePanel(QWidget* parent = nullptr);

    // element：SFC 画布元素 id（步 id/步名、转换 id）；其它语言恒空
    void AddMessage(Severity sev, const QString& text, const QString& pou = QString(),
                    int line = 0, const QString& element = QString());
    void Clear();

    // CODESYS 的"后一个消息 F4 / 前一个消息 Shift+F4"：把选中项移到下一个
    // （backward=false）/ 上一个（true）可定位消息并发出 jumpRequested。
    // 游标环形走，所以按到底还会回到第一条；无可定位消息时返回 false。
    bool StepToNext(bool backward);

    // 按严重度统计条数（"编译完成：N 条错误"这类汇总用）
    int CountBySeverity(Severity sev) const;

  signals:
    // pou 非空且（line>0 或 element 非空）时请求跳转
    void jumpRequested(const QString& pou, int line, const QString& element);

private:
    // 第 i 项能不能定位（与双击跳转同一判据）
    bool navigable(int i) const;

    int m_navRow{-1};   // F4 游标；-1 = 还没开始走，下一次从首/末条起
};
