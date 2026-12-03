#pragma once
// Visualization (minimal form): page + elements + variable bindings + online preview.
//
// Position (see inventory doc §2.2): this product does not follow WebVisu - there is no
// "page service on the device", so visualization is an **editor-side monitor panel**.
// With a runtime connected it polls the bound variables every 500 ms and repaints;
// a button click writes a value once (SetVars, not a force).
//
// Element kinds: label / lamp / button / numeric / bar, plus alarmTable / alarmBanner.
// The alarm elements do not bind variables: with online preview on they poll LA1
// GetAlarms and draw the live state or the history, filtered by their group string.
// Elements can be dragged (4 px grid); size/text/variable/range are edited in the property
// panel on the right.
// Several pages are supported: a page combo switches the canvas, and new / rename /
// delete act on the selected page. New pages start at 800x480; pages loaded from a file
// keep their own size (there is no size editor yet).
#include <QDialog>
#include <QHash>
#include <QPolygonF>
#include <QRect>
#include <QSet>
#include <QSize>
#include <QStringList>
#include <QWidget>

#include <optional>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QColor;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QJsonObject;
class QLabel;
class QLineEdit;
class QListWidget;
class QPainter;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;
class DeviceManager;

// One row of GetAlarms: live state and history events share this shape (history leaves
// active/acked empty and fills event/wallClock). Parsed once, drawn by HmiCanvas and
// selected/filtered by the pure helpers below - the dialog itself only polls.
struct HmiAlarmItem {
    QString name;
    QString message;
    QStringList messages; // 全部消息（主消息 + 附加消息，与 GetAlarms 的 messages 数组同序）
    QString className;
    QString group;
    QString wallClock;    // history: event time
    QString event;        // history: raised / cleared / ack / autoack
    int priority = 100;
    double value = 0.0;
    bool readable = false;
    bool active = false;
    bool unacked = false;
    bool shadowed = false;
    qint64 activeSinceMs = 0;
    qint64 clearedSinceMs = 0;
    qint64 ackedSinceMs = 0;
    QString ackUser;
    QString ackComment;
    QStringList latchValues;
    QString displayFg;
    QString displayBg;
    QString displayFontName;
    int displayFontSize = 0;
    bool displayBold = false;
    bool displayItalic = false;
    QString displayBitmap;
    bool displayTransparent = false;
    QString displayTransparentColor;
};

// GetAlarms reply -> live rows + history events. false = the reply shape is wrong,
// never "silently draw an empty table" (that reads as "no alarms" on the shop floor).
// 按 CODESYS 风格格式串（%.2f / %04d / %04X 等）格式化数值；空串或无有效占位符时回退默认格式。
QString FormatHmiValue(double value, const std::string& format);

bool ParseHmiAlarmData(const QJsonObject& reply, std::vector<HmiAlarmItem>& live,
                       std::vector<HmiAlarmItem>& events, QString* why = nullptr);
// Current alarms (active or still unacknowledged) passing the element's filters
// (group string + class list + priority window); GetAlarms order (priority then name)
// is kept.
std::vector<HmiAlarmItem> HmiVisibleAlarms(const std::vector<HmiAlarmItem>& live,
                                           const ladderapp::HmiElement& element);
// History events passing the element's filters, newest first.
std::vector<HmiAlarmItem> HmiVisibleEvents(const std::vector<HmiAlarmItem>& events,
                                           const ladderapp::HmiElement& element);
// The banner's one alarm: Newest = newest activation / latest event, MostImportant =
// lowest priority number (ties pick the newer one). nullptr = nothing to show.
const HmiAlarmItem* HmiPickBanner(const std::vector<HmiAlarmItem>& live,
                                  const std::vector<HmiAlarmItem>& events,
                                  const ladderapp::HmiElement& element);

// Effective column list: the element's own columns, or the built-in default set for the
// mode when it has none (live: state/name/message/priority/group, history:
// timestamp/event/name/message - the reviewed AU layout; the opposite side's default is
// "timestamp + information" only, see inventory doc §44).
std::vector<ladderapp::HmiAlarmColumn> EffectiveAlarmColumns(
    const ladderapp::HmiElement& element);
// Runtime sorting variables (the opposite side's "current sort column" = integer
// variable, value = VisuEnumAlarmDataType / our published HmiAlarmColumnType numbering;
// "variable for the sorting direction" = BOOL, TRUE ascending / FALSE descending -
// official help page verbatim). false = either variable is unset or unreadable, so the
// rows keep the GetAlarms order; an unreadable direction variable means ascending.
bool ResolveAlarmSort(const ladderapp::HmiElement& element,
                      const QHash<QString, double>& values, const QSet<QString>& missing,
                      ladderapp::HmiAlarmColumnType& column, bool& ascending);
// Stable sort by one column type. Priority/value/timestamps compare numerically (row
// values that are not readable stay at the end in both directions), every other type
// compares as case-insensitive text; ties keep the input order.
std::vector<HmiAlarmItem> SortAlarmRows(std::vector<HmiAlarmItem> rows,
                                        ladderapp::HmiAlarmColumnType column, bool ascending,
                                        bool history);

// 报警表的可视布局（纯函数，判据直接测）。行高、行表头宽、列标题与滚动条都是元素级
// 显示属性（对侧 VisuFbElemAlarmTable 的"显示"面），这里一次算清：
//   · titleH = 标题行高（恒 24：对侧没有"隐藏标题"这个属性）；
//   · headerH = 列标题高（showColumnHeader ? 20 : 0）；
//   · rowH = rowHeight；rowHeaderW = showRowHeader ? rowHeaderWidth : 0；
//   · 只有 scrollBarSize > 0 且行数装不下时才留滚动条，宽度 = scrollBarSize；
//   · bodyW = 列区可用宽（扣掉左右边线、行表头与滚动条，保底 1）。
struct AlarmTableMetrics {
    int titleH = 24;
    int headerH = 20;
    int rowH = 20;
    int rowHeaderW = 28;
    int scrollBarW = 0;
    int visibleRows = 0;
    int maxScrollRow = 0;
    int bodyW = 0;
};
AlarmTableMetrics AlarmTableLayoutOf(const ladderapp::HmiElement& element, int width,
                                     int height, int rowCount);
// 时间戳列的文字（对侧的"日期格式 / 时间格式"两个属性）：两段各按格式串出，
// 空串 = 那一段不写。默认 MM-dd + HH:mm:ss 与改造前写死的 "MM-dd HH:mm:ss" 一致。
QString AlarmStampText(qint64 msSinceEpoch, const QString& dateFormat,
                       const QString& timeFormat);
// 滚轮后的首行下标：每格 3 行，夹在 0..maxScrollRow（纯函数）。
int AlarmScrollRow(int current, int wheelSteps, int maxScrollRow);
// 列对齐 → Qt 对齐标志（0 左 / 1 中 / 2 右，越界按左）。
Qt::Alignment AlarmColumnAlignment(const ladderapp::HmiAlarmColumn& column);
// 报警表里点在哪个数据行上（纯函数，判据直接测）：返回**绝对行号**（进 rows 的
// 下标），-1 = 不在数据行上（标题/列标题/滚动条/表格外/超出可见行）。
// `firstRow` 是当前滚动出来的首行，`rowCount` 是过滤后总行数 —— 用"画的时候那组
// 行"来判命中，才不会出现"看到第 3 行、点到的却是第 1 行"。
int AlarmRowHitTest(const ladderapp::HmiElement& element, const QRect& box,
                    const QPoint& pos, int rowCount, int firstRow);

// 图片在元素框内的目标矩形（纯函数，判据直接测）。四档与 HmiImageMode 对齐：
//   · Stretch(0) → 就是整个框（允许变形）；
//   · Center(1)  → 原始像素尺寸居中（超出框的部分由绘制方裁掉）；
//   · Fit(3)     → 等比缩放到装得下，居中留边；
//   · Tile(2)    → 返回空矩形：平铺没有单一目标矩形，由绘制方按原始尺寸铺。
QRect HmiImageTargetRect(const QRect& box, const QSize& imageSize, int mode);
// 趋势折线在框内的坐标：`samples` 是 (毫秒, 值) 序列，按 `windowSec`（秒）滑动窗口与
// [min, max] 映射到 `plot` 矩形（y 轴向下，值大在上）。超出量程的点夹在边界上
// （画出去会被裁掉，夹住至少能看出"满了"）。空/单点返回空多边形。
QPolygonF HmiTrendPolyline(const QVector<QPointF>& samples, qint64 nowMs, int windowSec,
                           double min, double max, const QRect& plot);

// Page canvas: draws and handles hit-testing/dragging only; it knows nothing about the
// project or the device.
class HmiCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit HmiCanvas(QWidget* parent = nullptr);

    void setPage(const ladderapp::HmiPage& page);
    // 工程图片表（元素/页面背景按名字查）。名字与数据都没变时不清缓存 —— 每次 commit
    // 都会调到这里，重复解码 1 MB 图会明显掉帧。
    void setImages(const std::vector<ladderapp::HmiImage>& images);
    void setEditing(bool editing);
    void setValues(const QHash<QString, double>& values, const QSet<QString>& missing);
    void setAlarmData(const std::vector<HmiAlarmItem>& live,
                      const std::vector<HmiAlarmItem>& events, bool valid);
    void setSelected(int index);
    void setSelectedIndices(const QSet<int>& indices, int primary);
    int Selected() const { return m_selected; }
    QSet<int> SelectedIndices() const;
    int ElementCount() const { return static_cast<int>(m_page.elements.size()); }
    void setZoom(double zoom);
    double Zoom() const { return m_zoom; }
    void setSnapToGrid(bool snap);
    bool SnapToGrid() const { return m_snapToGrid; }
    bool IsElementHidden(int index) const;
    bool IsElementDisabled(int index) const;
    QRect EffectiveElementRect(int index) const;
    QString ElementTooltipAt(const QPoint& canvasPos) const;

    QSize sizeHint() const override;

signals:
    void elementSelected(int index);
    void elementMoved(int index, const QRect& rect);
    void elementsMoved(const QHash<int, QPoint>& positions);
    void zoomChanged(double zoom);
    void zOrderRequested(int action);
    void groupRequested();
    void ungroupRequested();
    void toggleLockRequested();
    // live mode: a toggle button was clicked; nextValue = inverted current value
    void buttonClicked(const QString& var, bool nextValue);
    // live mode: a two-state button (buttonToggle = false) went down / up.
    void buttonHeld(const QString& var, bool down);
    // live mode: a numeric input box or slider committed a new numeric value.
    void valueWriteRequested(const QString& var, double value);
    // live mode: a button with a page target was clicked ("切换画面"动作).
    void pageJumpRequested(const QString& page);
    // live mode: 双击报警表的一行 → 确认这条报警；右键菜单"确认全部"走另一条。
    void alarmAckRequested(const QStringList& names);
    void alarmAckAllRequested();
    // edit mode: 键盘快捷操作（Ctrl+C / Ctrl+V / Del / 方向键微调）
    void copyRequested();
    void pasteRequested();
    void deleteRequested();
    void nudgeRequested(int dx, int dy);

protected:
    bool event(QEvent* ev) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    enum class ResizeHandle { None, NW, N, NE, E, SE, S, SW, W };
    ResizeHandle HitHandle(const QPoint& pos) const;
    static Qt::CursorShape CursorForHandle(ResizeHandle h);
    int HitTest(const QPoint& pos) const;
    // 画布里当前显示的报警行（元素下标 → 那次绘制实际用的行）。命中测试直接用这份
    // 缓存：排序变量在轮询，重算一遍可能得到另一组行，就成了"看到的和点到的不是同一条"。
    int AlarmRowAt(int index, const QPoint& pos) const;
    QPoint ToCanvasPos(const QPoint& widgetPos) const;
    bool IsElementHiddenLive(const ladderapp::HmiElement& e) const;
    bool IsElementDisabledLive(const ladderapp::HmiElement& e) const;
    QPoint LiveOffset(const ladderapp::HmiElement& e) const;
    int EffectiveColorIndex(const ladderapp::HmiElement& e) const;
    void showAlarmMenu(int index, const QPoint& globalPos);
    void showEditMenu(const QPoint& globalPos);
    QRect ElementRect(const ladderapp::HmiElement& e) const;
    // 页面背景色决定文字/网格的明暗：背景为空时用主题 Text，深色背景反白。
    QColor InkColor() const;
    void DrawAlarmTable(QPainter& p, const ladderapp::HmiElement& e, const QRect& r,
                        int index) const;
    void DrawAlarmBanner(QPainter& p, const ladderapp::HmiElement& e, const QRect& r) const;
    // 解码并缓存一张工程图片；名字不存在/数据解不出来都返回空 pixmap（画占位框）。
    QPixmap PixmapFor(const std::string& name) const;
    void DrawImage(QPainter& p, const ladderapp::HmiElement& e, const QRect& r) const;
    void DrawTrend(QPainter& p, const ladderapp::HmiElement& e, const QRect& r) const;
    // 每次 setValues 追加一个采样点（按元素绑定的变量），并按窗口裁掉老点。
    void SampleTrends();

    ladderapp::HmiPage m_page;
    std::vector<int> m_drawOrder;
    std::vector<ladderapp::HmiImage> m_imagesSrc;
    mutable QHash<QString, QPixmap> m_pixmaps;
    bool m_editing{true};
    double m_zoom{1.0};
    bool m_snapToGrid{true};
    int m_selected{-1};
    QSet<int> m_multiSelected;
    int m_dragIndex{-1};
    ResizeHandle m_resizeHandle{ResizeHandle::None};
    int m_pressed{-1};   // live mode: 按下中的两段按钮（-1 = 没有）
    int m_sliderDrag{-1}; // live mode: 拖拽中的滑块元素下标（-1 = 没有）
    double m_sliderDragVal{0.0};
    QPoint m_dragOffset;
    QPoint m_resizeOriginPos;
    QRect m_resizeOrigRect;
    QRect m_dragRect;
    bool m_marqueeActive{false};
    bool m_marqueeAdditive{false};
    QPoint m_marqueeOrigin;
    QRect m_marqueeRect;
    bool m_multiDrag{false};
    bool m_multiDragMoved{false};
    QPoint m_multiDragDelta;
    int m_guideX{-1};    // 拖拽智能对齐竖直参考线（-1 = 无）
    int m_guideY{-1};    // 拖拽智能对齐水平参考线（-1 = 无）
    // 报警表的滚动位置（元素下标 → 首行下标）。只是看的状态，不进工程文件。
    mutable QHash<int, int> m_scroll;
    // 报警表的选中行（元素下标 → **报警名**，不是行号）。存名字不存行号：报警随时
    // 增删排序，行号下一拍就可能指向另一条报警，而"我选的是哪条"不能跟着漂。
    mutable QHash<int, QString> m_alarmSel;
    // 上一次绘制实际用到的行与首行（命中测试照这份走，见 AlarmRowAt）。
    mutable QHash<int, std::vector<HmiAlarmItem>> m_drawnRows;
    mutable QHash<int, int> m_drawnFirstRow;
    mutable QHash<int, std::pair<ladderapp::HmiAlarmColumnType, bool>> m_alarmClickSort;
    QHash<QString, double> m_values;
    QSet<QString> m_missing;
    std::vector<HmiAlarmItem> m_liveAlarms;
    std::vector<HmiAlarmItem> m_events;
    bool m_alarmsValid{false};
    // 趋势采样（变量名 → (毫秒, 值)）。只是看的状态：不进工程、不跨会话保留。
    QHash<QString, QVector<QPointF>> m_trend;
    // 趋势交互：悬停游标位置（画布坐标）与缩放倍率（元素下标 -> 倍率 0.25..4.0）
    QPoint m_trendHoverPos{-1, -1};
    QHash<int, double> m_trendZoom;
    // 在线闪烁相位（由 VisualizationDialog 500ms 节拍翻转）
    bool m_blinkPhase{true};
    bool IsElementBlinkingOff(const ladderapp::HmiElement& e) const;
public:
    void toggleBlinkPhase()
    {
        m_blinkPhase = !m_blinkPhase;
        // 仅当页面上存在配置了 blinkVar 的元素时才触发整画布重绘
        bool hasBlink = false;
        for (const auto& e : m_page.elements) {
            if (!e.blinkVar.empty()) { hasBlink = true; break; }
        }
        if (hasBlink) update();
    }
};

class VisualizationDialog : public QDialog
{
    Q_OBJECT
public:
    explicit VisualizationDialog(const ladderapp::ProjectDoc& doc, DeviceManager* device,
                                 QWidget* parent = nullptr, bool embedded = false);

    void Reload(const ladderapp::ProjectDoc& doc);
    int ElementCount() const;
    bool HasUnappliedEdits() const { return m_invalid; }
    void Undo();
    void Redo();
    bool CanUndo() const { return !m_undoStack.empty(); }
    bool CanRedo() const { return !m_redoStack.empty(); }

signals:
    void visualizationChanged(const ladderapp::VisualizationConfig& cfg);

private:
    ladderapp::HmiPage& Page();
    void rebuild(const ladderapp::ProjectDoc& doc);
    void refreshPages(int select);
    void updatePageHint();
    void addPage();
    void duplicatePage();
    void renamePage();
    void removePage();
    void refreshProperties();
    void refreshElementList();
    void refreshJumpPages();   // 按钮"跳转画面"下拉：本页以外的画面（自己跳自己是坏按钮）
    void applyProperties();
    void applyPageProperties();
    void alignSelected(ladderapp::HmiPageAlign how);
    void distributeSelected(bool horizontal);
    void matchSelectedSize(bool width);
    void groupSelected();
    void ungroupSelected();
    void toggleLockSelected();
    void changeElementZ(int action);   // 0 置顶 / 1 上移 / 2 下移 / 3 置底
    void refreshColumnTable();
    void appendColumnRow(const ladderapp::HmiAlarmColumn& column);
    void setColumnRows(const std::vector<ladderapp::HmiAlarmColumn>& columns);
    std::vector<ladderapp::HmiAlarmColumn> columnRows() const;
    void applyColumnTable(ladderapp::HmiElement& element);
    void addElement();
    void removeElement();
    void copyElement();
    void pasteElement();
    void nudgeSelected(int dx, int dy);
    // 图片资源：导入（解码校验 → 统一转 PNG → base64 进工程图片表）、删除（连同
    // 引用它的元素/页面一起改干净 —— 不允许留下指向不存在图片的引用）。
    void importImage();
    void removeImage();
    void manageImages();
    void fitImageToOriginalSize();
    void refreshImageCombos();
    void commit();
    void pollValues();
    void pollAlarms();
    // 按钮跳转到目标画面（按名字找，大小写不敏感）；找不到就报错不切页。
    void jumpToPage(const QString& page);
    // 确认报警：names 非空 = 这几条，all = 全部。
    void ackAlarms(const QStringList& names, bool all);
    void setStatus(const QString& text, bool error);
    void updateUndoButtons();
    void applySnapshot(const ladderapp::VisualizationConfig& snap);

    ladderapp::VisualizationConfig m_cfg;
    ladderapp::VisualizationConfig m_committedSnap;
    std::vector<ladderapp::VisualizationConfig> m_undoStack;
    std::vector<ladderapp::VisualizationConfig> m_redoStack;
    std::vector<ladderapp::HmiElement> m_clipboard;
    bool m_applyingUndo{false};
    QPushButton* m_undoBtn{nullptr};
    QPushButton* m_redoBtn{nullptr};
    int m_page{0};             // selected page inside m_cfg.pages
    int m_selected{-1};
    bool m_loading{false};
    bool m_invalid{false};
    QStringList m_candidates;

    HmiCanvas* m_canvas{nullptr};
    QComboBox* m_pages{nullptr};
    QSpinBox* m_pageW{nullptr};
    QSpinBox* m_pageH{nullptr};
    QLineEdit* m_pageBg{nullptr};
    QPushButton* m_pageBgPick{nullptr};
    QLineEdit* m_pageBg2{nullptr};
    QPushButton* m_pageBg2Pick{nullptr};
    QComboBox* m_pageGradient{nullptr};
    QCheckBox* m_pageShowGrid{nullptr};
    QSpinBox* m_pageGridSize{nullptr};
    QCheckBox* m_snapGrid{nullptr};
    QComboBox* m_zoomCombo{nullptr};
    QComboBox* m_pageBgImage{nullptr};
    QComboBox* m_pageBgImageMode{nullptr};
    QComboBox* m_pageLanguage{nullptr};
    QStringList m_alarmLanguages;
    QCheckBox* m_live{nullptr};
    QComboBox* m_type{nullptr};
    QFormLayout* m_form{nullptr};
    QLineEdit* m_text{nullptr};
    QLineEdit* m_var{nullptr};
    QSpinBox* m_x{nullptr};
    QSpinBox* m_y{nullptr};
    QSpinBox* m_w{nullptr};
    QSpinBox* m_h{nullptr};
    QSpinBox* m_z{nullptr};
    QWidget* m_zBox{nullptr};
    QComboBox* m_rotation{nullptr};
    QCheckBox* m_locked{nullptr};
    QLineEdit* m_invisibleVar{nullptr};
    QLineEdit* m_blinkVar{nullptr};
    QLineEdit* m_colorVar{nullptr};
    QLineEdit* m_disableVar{nullptr};
    QLineEdit* m_xOffsetVar{nullptr};
    QLineEdit* m_yOffsetVar{nullptr};
    QSpinBox* m_fontSize{nullptr};
    QCheckBox* m_fontBold{nullptr};
    QComboBox* m_textAlign{nullptr};
    QLineEdit* m_tooltip{nullptr};
    QLineEdit* m_format{nullptr};
    QLineEdit* m_fgColor{nullptr};
    QLineEdit* m_bgColor{nullptr};
    QSpinBox* m_borderWidth{nullptr};
    QComboBox* m_borderStyle{nullptr};
    QSpinBox* m_cornerRadius{nullptr};
    QDoubleSpinBox* m_min{nullptr};
    QDoubleSpinBox* m_max{nullptr};
    QComboBox* m_color{nullptr};
    QLineEdit* m_alarmFilter{nullptr};
    QComboBox* m_alarmMode{nullptr};
    QComboBox* m_bannerCriterion{nullptr};
    QLineEdit* m_alarmClasses{nullptr};
    QWidget* m_alarmPrioBox{nullptr};
    QSpinBox* m_alarmPrioFrom{nullptr};
    QSpinBox* m_alarmPrioTo{nullptr};
    QLineEdit* m_alarmSortColumnVar{nullptr};
    QLineEdit* m_alarmSortDirVar{nullptr};
    // 元素级显示属性（只有报警表用；横幅忽略但行照样隐藏）
    QCheckBox* m_showRowHeader{nullptr};
    QSpinBox* m_rowHeaderWidth{nullptr};
    QCheckBox* m_showColumnHeader{nullptr};
    QSpinBox* m_rowHeight{nullptr};
    QSpinBox* m_scrollBarSize{nullptr};
    QCheckBox* m_wrapMessages{nullptr};
    QLineEdit* m_dateFormat{nullptr};
    QLineEdit* m_timeFormat{nullptr};
    // 图片元素（类型 = image）与按钮动作、趋势窗口
    QWidget* m_imageBox{nullptr};
    QComboBox* m_image{nullptr};
    QComboBox* m_imageMode{nullptr};
    QPushButton* m_imageImport{nullptr};
    QPushButton* m_imageRemove{nullptr};
    QPushButton* m_imageManage{nullptr};
    QPushButton* m_imageNativeSize{nullptr};
    QComboBox* m_imagePressed{nullptr};
    QCheckBox* m_buttonToggle{nullptr};
    QComboBox* m_jumpPage{nullptr};
    QSpinBox* m_trendWindow{nullptr};
    QLineEdit* m_trendVars{nullptr};
    QTableWidget* m_alarmColumns{nullptr};
    QWidget* m_alarmColumnsBox{nullptr};
    // false = 元素没有显式列（表格里展示的是默认列），写回时保持"空 = 默认"。
    bool m_columnsExplicit{false};
    QLabel* m_status{nullptr};
    QLabel* m_pageHint{nullptr};
    QLineEdit* m_elementFilter{nullptr};
    QListWidget* m_elementList{nullptr};
    bool m_syncingElementList{false};
    QTimer* m_poll{nullptr};
    bool m_varsBusy{false};
    bool m_alarmsBusy{false};
    DeviceManager* m_device{nullptr};
};
