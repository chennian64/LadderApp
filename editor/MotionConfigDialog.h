#pragma once
// 运动组态（轴组 + 凸轮表）：编辑 EtherCatConfig::groups / camTables。
//
// 为什么是独立页签：这两块数据在运行期是真被消费的（motion 层按 ethercat.groups
// 建组、按 camTables 做主轴插补），但原来只有工程文件里能手写 —— 组态改了没生效
// 这类问题会一直查到现场。本页只做编辑与就地校验，落库仍走 ProjectDoc。
//
// 校验只有一份口径：common 的 ValidateEtherCatConfig（装载期同一函数），
// 所以这里"校验通过"就等于"runtime 装载得进去"，不会出现两套规则各判各的。
//
// 两种用法（与 EtherCatConfigDialog 一致）：
//   1) 弹窗（默认）：确定/取消；
//   2) 中央页签（embedded=true）：无按钮框，"应用到工程"立即生效，保存/检查前
//      主窗口也会自动应用（changed/applyRequested 信号）。
#include <QDialog>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class CamPreview;

class MotionConfigDialog : public QDialog
{
    Q_OBJECT
public:
    // cfg 取当前工程的 ethercat 段：轴表用于成员轴解析与命名冲突判定
    explicit MotionConfigDialog(const ladderapp::EtherCatConfig& cfg,
                                QWidget* parent = nullptr, bool embedded = false);

    std::vector<ladderapp::AxisGroupConfig> Groups() const;      // 表格 -> 轴组
    std::vector<ladderapp::CamTableConfig> CamTables() const;    // 页内模型 -> 凸轮表

    // 合法返回 true；否则 why 给出可直读的原因（"轴名 XXX 不存在"等）
    bool Validate(QString* why) const;
    // 内容指纹（任何编辑都会改变它；主窗口据此判断是否需要应用）
    QString Fingerprint() const;

signals:
    void changed();          // 页签模式：内容被编辑（防抖由主窗口负责）
    void applyRequested();   // 页签模式：点击"应用到工程"

private:
    // ---- 轴组（表格即模型：行序 = groups 顺序）----
    void addGroupRow(const ladderapp::AxisGroupConfig& g);
    void addGroup();
    void removeGroup();
    void moveGroup(int delta);
    // 成员轴文本 "AX0, AX1" -> 0 基轴号；无法解析的名字跳过（Validate 会报出来）
    std::vector<int> ParseMembers(const QString& text) const;
    QString MembersText(const ladderapp::AxisGroupConfig& g) const;
    // 轴名（大小写不敏感）-> 0 基下标；找不到 -1
    int AxisIndexByName(const QString& name) const;

    // ---- 凸轮表（左列表 + 右明细，模型在 m_cams）----
    void rebuildCamList(int selectRow);
    void loadCamDetail();       // m_cams[m_curCam] -> 右侧控件
    void commitCamDetail();     // 右侧控件 -> m_cams[m_curCam]
    void rebuildCamPoints();    // 点表按模型重画
    void addCam();
    void removeCam();
    void addPoint();
    void removePoint();
    void movePoint(int delta);
    void refreshCamButtons();
    void updatePreview();

    void notifyChanged();       // 页签模式的变更通知（含指纹去重）
    QString CamNameText(int row) const;

    ladderapp::EtherCatConfig m_cfg;                  // 轴表快照（校验/解析用）
    std::vector<ladderapp::CamTableConfig> m_cams;    // 凸轮表模型（UI 只读它渲染）
    int m_curCam{-1};                                 // 明细当前编辑的表（-1 = 无）
    bool m_loading{false};
    bool m_embedded{false};
    QString m_lastFp;

    QTableWidget* m_groups{nullptr};
    QLabel* m_groupHint{nullptr};
    QListWidget* m_camList{nullptr};
    QLineEdit* m_camName{nullptr};
    QCheckBox* m_camPeriodic{nullptr};
    QTableWidget* m_points{nullptr};
    CamPreview* m_preview{nullptr};
    QPushButton* m_addPointBtn{nullptr};
    QPushButton* m_delPointBtn{nullptr};
    QPushButton* m_upPointBtn{nullptr};
    QPushButton* m_downPointBtn{nullptr};
    QLabel* m_hint{nullptr};        // 页签模式的提示行（校验失败原因）
};

// 凸轮曲线预览：把当前选的表画成主/从位置折线（纯展示，不参与校验）。
// 放在页里是因为点表的数字看不出"这条曲线长什么样" —— 单调性/回程错一眼就能发现。
class CamPreview : public QWidget
{
    Q_OBJECT
public:
    explicit CamPreview(QWidget* parent = nullptr);
    void SetPoints(const std::vector<ladderapp::CamPoint>& points, bool periodic);
    QSize sizeHint() const override { return QSize(260, 150); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<ladderapp::CamPoint> m_points;
    bool m_periodic{false};
};
