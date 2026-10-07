#pragma once
// 本地高速IO 配置页（GX Works 的 LocalHSIO 页签对应物）：左侧导航
// （基本配置 / I/O映射 / IEC对象 / 状态 / 信息）+ 右侧内容。
//
// 基本配置：X/Y 端子轨（被高速通道占用的端子标"高速"）、高速计数器 0..3
// （固定占用 X0..X3）、PWM 输出 0..1（固定占用 Y0/Y2，带频率/占空比）、
// X0-X7 输入滤波参数、PLC 停止后输出状态（输出保持 / 输出预设值）。
//
// I/O映射：CPU 本体端子 → 过程映像的固定映射表（X0–X7 → %IX0.0–0.7，
// Y0–Y3 → %QX0.0–0.3），只读展示 —— 直线 1:1 是结构体注释里的固定约定。
//
// IEC对象：使能通道按固定名单派生的 IEC 变量（HSC0_CVNT 当前值 / HSC*_PV
// 预设 / PWM*_EN / PWM*_FREQ / PWM*_DUTY），只读展示"哪些变量属于高速IO"。
//
// 状态：运行开关（RUN/STOP）+ X 拨钮（预置输入电平）+ 各通道实时值
// （计数、频率/占空比、Y 电平）。数据由宿主（EditorWindow）推进的
// LocalHsioSim 提供 —— 本页不拥有仿真器，只按句柄刷新/操作。
//
// 工程文件 localHsio 段的注释说明了各字段的归属。
#include <QWidget>
#include <QSignalBlocker>
// 下面几个控件在**内联成员函数体**里被解引用（setChecked/setCurrentRow），
// 只前置声明不够用：包含本头的 TU 得能看见完整类型，这里自己带上。
#include <QCheckBox>
#include <QListWidget>
#include <QTableWidget>
#include <QToolButton>

#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QRadioButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QToolButton;

namespace ladderapp { class LocalHsioSim; }

class LocalHsioPanel : public QWidget
{
    Q_OBJECT
public:
    explicit LocalHsioPanel(QWidget* parent = nullptr);

    void Load(const ladderapp::LocalHsioConfig& cfg);
    ladderapp::LocalHsioConfig Result() const;

    // 状态页的数据源（宿主在调试会话启动时挂上、结束时摘下；可空 = 未仿真，
    // 状态页显示"未连接"）。面板不持有所有权。
    void AttachSim(ladderapp::LocalHsioSim* sim) { m_sim = sim; }
    // 状态页运行按钮置位（重开页签时与既有仿真态对齐；不触发 runToggled）
    void SetRunButton(bool on)
    {
        if (m_runBtn == nullptr) return;
        const QSignalBlocker block(m_runBtn);
        m_runBtn->setChecked(on);
        m_runBtn->setText(on ? QStringLiteral("STOP") : QStringLiteral("RUN"));
    }
    // 状态页的 X 拨钮（自动化/探针用：走信号链 = FeedX + 状态刷新，与手点一致）
    void SetXToggle(int x, bool on)
    {
        if (m_xToggle[x & 7] != nullptr) m_xToggle[x & 7]->setChecked(on);
    }
    // 左侧导航切页（自动化/探针用）
    void ShowNavRow(int row) { m_nav->setCurrentRow(row); }

    // 状态页刷新（宿主在每帧快照/定时器里调；无仿真句柄时是 no-op）。
    // X 电平变化由拨钮直接写仿真器，这里只做回读展示。
    void RefreshStatus();

signals:
    // 任一组态项被改（宿主据此置脏；真正的落盘走 syncEditorsToDoc 汇总）
    void changed();
    // 状态页的运行开关被扳动（宿主据此启停 HSIO 仿真）
    void runToggled(bool on);

private:
    void buildUi();
    QWidget* buildBasicPage();
    QWidget* buildMapPage();
    QWidget* buildIecPage();
    QWidget* buildStatusPage();
    QWidget* buildStubPage(const QString& title, const QString& text) const;
    // 端子轨按通道占用刷新"一般输入/高速输入""一般输出/PWM输出"标注
    void refreshTerminals();
    // 基本配置页 PWM 通道 j 的参数行使能态（没勾通道就置灰）
    void refreshPwmParams();
    // 状态页的通道行表（勾选组态变了要重排）
    void rebuildStatusRows();

    bool m_loading = false;

    QListWidget* m_nav{nullptr};
    QStackedWidget* m_stack{nullptr};

    // ---- 基本配置页控件 ----
    QCheckBox* m_hsc[ladderapp::LocalHsioConfig::kHscCount];
    QCheckBox* m_pwm[ladderapp::LocalHsioConfig::kPwmCount];
    QSpinBox* m_pwmFreq[ladderapp::LocalHsioConfig::kPwmCount]{};
    QSpinBox* m_pwmDuty[ladderapp::LocalHsioConfig::kPwmCount]{};
    QSpinBox* m_generalFilter{nullptr};      // 一般输入滤波（ms）
    QSpinBox* m_hsFilter{nullptr};           // 高速输入滤波（200ns 档数）
    QRadioButton* m_holdOnStop{nullptr};     // 输出保持
    QRadioButton* m_presetOnStop{nullptr};   // 输出预设值
    QCheckBox* m_yPreset[ladderapp::LocalHsioConfig::kYCount];
    // 端子轨标签（refreshTerminals 只改文字/颜色，构造时建好）
    QLabel* m_xRail[ladderapp::LocalHsioConfig::kXCount];
    QLabel* m_yRail[ladderapp::LocalHsioConfig::kYCount];

    // ---- 状态页控件 ----
    QToolButton* m_runBtn{nullptr};
    QLabel* m_runState{nullptr};
    QCheckBox* m_xToggle[ladderapp::LocalHsioConfig::kXCount]{};
    QLabel* m_xState[ladderapp::LocalHsioConfig::kXCount]{};
    QLabel* m_yState[ladderapp::LocalHsioConfig::kYCount]{};
    QLabel* m_hscCount[ladderapp::LocalHsioConfig::kHscCount]{};
    QLabel* m_hscRise[ladderapp::LocalHsioConfig::kHscCount]{};
    QLabel* m_hscFall[ladderapp::LocalHsioConfig::kHscCount]{};
    QLabel* m_pwmState[ladderapp::LocalHsioConfig::kPwmCount]{};
    ladderapp::LocalHsioSim* m_sim{nullptr};
};
