#include "VisualizationDialog.h"

#include <QBitmap>
#include <QCheckBox>
#include <QBuffer>
#include <QColorDialog>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHelpEvent>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadialGradient>
#include <QScrollArea>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <utility>

#include "DeviceManager.h"
#include "Theme.h"

using ladderapp::HmiElement;
using ladderapp::HmiElementType;
using ladderapp::HmiPage;
using ladderapp::VisualizationConfig;

// 报警表的两个固定高度：标题行（对侧没有"隐藏标题"属性）与列标题行。
// 画布与 AlarmTableLayoutOf 共用同一对常量，判据里的数就是画出来的数。
constexpr int kAlarmTitleH = 24;
constexpr int kAlarmHeaderH = 20;

namespace {

QColor PaletteColor(int index)
{
    switch (index) {
        case 1: return QColor(QStringLiteral("#d05050"));
        case 2: return QColor(QStringLiteral("#3c78d8"));
        case 3: return QColor(QStringLiteral("#909090"));
        default: return QColor(QStringLiteral("#3ca03c"));
    }
}

QString NumberText(double v)
{
    if (std::floor(v) == v && std::fabs(v) < 1e15)
        return QString::number(static_cast<qint64>(v));
    return QString::number(v, 'g', 8);
}

QString TypeLabel(HmiElementType t)
{
    switch (t) {
        case HmiElementType::Label:   return QObject::tr("标签");
        case HmiElementType::Lamp:    return QObject::tr("指示灯");
        case HmiElementType::Button:  return QObject::tr("按钮");
        case HmiElementType::Numeric: return QObject::tr("数值");
        case HmiElementType::Bar:     return QObject::tr("棒图");
        case HmiElementType::AlarmTable:  return QObject::tr("报警表");
        case HmiElementType::AlarmBanner: return QObject::tr("报警横幅");
        case HmiElementType::Image:       return QObject::tr("图片");
        case HmiElementType::Trend:       return QObject::tr("趋势");
        case HmiElementType::Input:       return QObject::tr("数值输入");
        case HmiElementType::Slider:      return QObject::tr("滑块");
        case HmiElementType::Switch:      return QObject::tr("开关");
        case HmiElementType::Combo:       return QObject::tr("下拉选择");
        case HmiElementType::GroupBox:    return QObject::tr("分组框");
        case HmiElementType::Gauge:       return QObject::tr("仪表盘");
        case HmiElementType::Rectangle:   return QObject::tr("矩形");
        case HmiElementType::Ellipse:     return QObject::tr("椭圆");
        case HmiElementType::Line:        return QObject::tr("线段");
    }
    return QObject::tr("标签");
}

struct ComboOption {
    long long value = 0;
    QString label;
};

std::vector<ComboOption> ParseComboOptions(const std::string& raw)
{
    std::vector<ComboOption> out;
    const QString text = QString::fromStdString(raw);
    const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    long long nextVal = 0;
    for (const QString& p : parts) {
        const QString item = p.trimmed();
        if (item.isEmpty()) continue;
        const int colon = item.indexOf(QLatin1Char(':'));
        if (colon > 0) {
            bool ok = false;
            const long long v = item.left(colon).trimmed().toLongLong(&ok);
            if (ok) {
                const QString lbl = item.mid(colon + 1).trimmed();
                out.push_back({v, lbl.isEmpty() ? QString::number(v) : lbl});
                nextVal = v + 1;
                continue;
            }
        }
        out.push_back({nextVal, item});
        ++nextVal;
    }
    if (out.empty()) {
        out.push_back({0, QStringLiteral("0")});
        out.push_back({1, QStringLiteral("1")});
    }
    return out;
}

QColor AlarmPriorityColor(int priority)
{
    if (priority <= 10) return QColor(QStringLiteral("#c0392b"));
    if (priority <= 30) return QColor(QStringLiteral("#d68910"));
    return QColor(QStringLiteral("#2e6da4"));
}

QString AlarmStateText(const HmiAlarmItem& a)
{
    if (a.active && a.shadowed) return HmiCanvas::tr("活动·已自动确认");
    if (a.active && a.unacked) return HmiCanvas::tr("活动·未确认");
    if (a.active) return HmiCanvas::tr("活动");
    if (a.unacked) return HmiCanvas::tr("待确认");
    return HmiCanvas::tr("正常");
}

QString AlarmEventText(const QString& event)
{
    if (event == QLatin1String("raised")) return HmiCanvas::tr("报警发生");
    if (event == QLatin1String("cleared")) return HmiCanvas::tr("原因消失");
    if (event == QLatin1String("ack")) return HmiCanvas::tr("已确认");
    if (event == QLatin1String("autoack")) return HmiCanvas::tr("上级自动确认");
    return event;
}

bool IsCurrentAlarm(const HmiAlarmItem& a)
{
    return a.active || a.unacked;
}

bool MatchesFilter(const HmiAlarmItem& a, const QString& filter)
{
    return ladderapp::AlarmGroupFilterMatches(a.group.toStdString(), filter.toStdString());
}

// 报警表元素的整组过滤：组（字符串）+ 类（列表，空 = 全部）+ 优先级窗口（含两端）。
// 类过滤与优先级窗口是报警表的属性（横幅只有组过滤 + 取一条的准则）。
bool MatchesElementFilter(const HmiAlarmItem& a, const HmiElement& e)
{
    if (!ladderapp::AlarmGroupFilterMatches(a.group.toStdString(), e.alarmFilter))
        return false;
    if (!ladderapp::AlarmClassFilterMatches(a.className.toStdString(), e.alarmClasses))
        return false;
    return a.priority >= e.alarmPriorityFrom && a.priority <= e.alarmPriorityTo;
}

QString AlarmBodyText(const HmiAlarmItem& a)
{
    return a.message.isEmpty() ? a.name : a.message;
}

// 排序键三向比较：优先事项/价值/时间戳按数值，其余按大小写不敏感的文本。时间戳：
// 活动行 = 激活毫秒，历史行 = wallClock 文本（运行期格式 "YYYY-MM-DD HH:MM:SS.mmm"，
// 字典序即时序）；历史行没有激活时刻，活动行没有事件词，按各自的显示内容比。
int CompareAlarmKey(const HmiAlarmItem& a, const HmiAlarmItem& b,
                    ladderapp::HmiAlarmColumnType column, bool history)
{
    const auto textCmp = [](const QString& x, const QString& y) {
        const int c = QString::compare(x, y, Qt::CaseInsensitive);
        return c < 0 ? -1 : (c > 0 ? 1 : 0);
    };
    switch (column) {
        case ladderapp::HmiAlarmColumnType::Priority:
            return a.priority < b.priority ? -1 : (a.priority > b.priority ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::Value:
            return a.value < b.value ? -1 : (a.value > b.value ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::Timestamp:
            if (history) return textCmp(a.wallClock, b.wallClock);
            return a.activeSinceMs < b.activeSinceMs
                       ? -1
                       : (a.activeSinceMs > b.activeSinceMs ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::State:
            return textCmp(AlarmStateText(a), AlarmStateText(b));
        case ladderapp::HmiAlarmColumnType::Event:
            return textCmp(AlarmEventText(a.event), AlarmEventText(b.event));
        case ladderapp::HmiAlarmColumnType::Name:
            return textCmp(a.name, b.name);
        case ladderapp::HmiAlarmColumnType::Message:
            return textCmp(AlarmBodyText(a), AlarmBodyText(b));
        case ladderapp::HmiAlarmColumnType::Class:
            return textCmp(a.className, b.className);
        case ladderapp::HmiAlarmColumnType::Group:
            return textCmp(a.group, b.group);
        case ladderapp::HmiAlarmColumnType::TimestampActive:
            return a.activeSinceMs < b.activeSinceMs ? -1 : (a.activeSinceMs > b.activeSinceMs ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::TimestampInactive:
            return a.clearedSinceMs < b.clearedSinceMs ? -1 : (a.clearedSinceMs > b.clearedSinceMs ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::TimestampAck:
            return a.ackedSinceMs < b.ackedSinceMs ? -1 : (a.ackedSinceMs > b.ackedSinceMs ? 1 : 0);
        case ladderapp::HmiAlarmColumnType::AckComment:
            return textCmp(a.ackComment, b.ackComment);
        case ladderapp::HmiAlarmColumnType::AckUser:
            return textCmp(a.ackUser, b.ackUser);
        case ladderapp::HmiAlarmColumnType::LatchVar1:
            return textCmp(a.latchValues.size() > 0 ? a.latchValues[0] : QString(),
                           b.latchValues.size() > 0 ? b.latchValues[0] : QString());
        case ladderapp::HmiAlarmColumnType::LatchVar2:
            return textCmp(a.latchValues.size() > 1 ? a.latchValues[1] : QString(),
                           b.latchValues.size() > 1 ? b.latchValues[1] : QString());
        case ladderapp::HmiAlarmColumnType::MessageN:
            return textCmp(a.messages.size() > 1 ? a.messages[1] : QString(),
                           b.messages.size() > 1 ? b.messages[1] : QString());
    }
    return 0;
}

// 列标题：显式标题优先，否则按列类型给内置词。
QString AlarmColumnHeader(const ladderapp::HmiAlarmColumn& c)
{
    if (!c.header.empty()) return QString::fromStdString(c.header);
    using ladderapp::HmiAlarmColumnType;
    switch (c.type) {
        case HmiAlarmColumnType::State:     return HmiCanvas::tr("状态");
        case HmiAlarmColumnType::Name:      return HmiCanvas::tr("名称");
        case HmiAlarmColumnType::Message:   return HmiCanvas::tr("消息");
        case HmiAlarmColumnType::Priority:  return HmiCanvas::tr("等级");
        case HmiAlarmColumnType::Class:     return HmiCanvas::tr("类");
        case HmiAlarmColumnType::Group:     return HmiCanvas::tr("组");
        case HmiAlarmColumnType::Value:     return HmiCanvas::tr("数值");
        case HmiAlarmColumnType::Timestamp: return HmiCanvas::tr("时间");
        case HmiAlarmColumnType::Event:     return HmiCanvas::tr("事件");
        case HmiAlarmColumnType::TimestampActive:   return HmiCanvas::tr("激活时间");
        case HmiAlarmColumnType::TimestampInactive: return HmiCanvas::tr("失效时间");
        case HmiAlarmColumnType::TimestampAck:      return HmiCanvas::tr("确认时间");
        case HmiAlarmColumnType::AckComment:        return HmiCanvas::tr("确认备注");
        case HmiAlarmColumnType::AckUser:           return HmiCanvas::tr("确认用户");
        case HmiAlarmColumnType::LatchVar1:         return HmiCanvas::tr("锁存 1");
        case HmiAlarmColumnType::LatchVar2:         return HmiCanvas::tr("锁存 2");
        case HmiAlarmColumnType::MessageN:          return HmiCanvas::tr("消息 %1").arg(c.messageIndex);
    }
    return QString();
}

// 自动列宽的权重：宽内容（消息）分得多，状态/等级/组这类短列分得少。
double AlarmColumnWeight(ladderapp::HmiAlarmColumnType t)
{
    using ladderapp::HmiAlarmColumnType;
    switch (t) {
        case HmiAlarmColumnType::State:     return 1.0;
        case HmiAlarmColumnType::Name:      return 1.1;
        case HmiAlarmColumnType::Message:   return 2.4;
        case HmiAlarmColumnType::Priority:  return 0.9;
        case HmiAlarmColumnType::Class:     return 0.9;
        case HmiAlarmColumnType::Group:     return 0.9;
        case HmiAlarmColumnType::Value:     return 0.8;
        case HmiAlarmColumnType::Timestamp: return 1.6;
        case HmiAlarmColumnType::Event:     return 0.8;
        case HmiAlarmColumnType::TimestampActive:   return 1.5;
        case HmiAlarmColumnType::TimestampInactive: return 1.5;
        case HmiAlarmColumnType::TimestampAck:      return 1.5;
        case HmiAlarmColumnType::AckComment:        return 1.4;
        case HmiAlarmColumnType::AckUser:           return 1.0;
        case HmiAlarmColumnType::LatchVar1:         return 1.0;
        case HmiAlarmColumnType::LatchVar2:         return 1.0;
        case HmiAlarmColumnType::MessageN:          return 1.8;
    }
    return 1.0;
}

QString AlarmCellText(const HmiAlarmItem& a, const ladderapp::HmiAlarmColumn& col,
                      bool history, const ladderapp::HmiElement& e)
{
    using ladderapp::HmiAlarmColumnType;
    switch (col.type) {
        case HmiAlarmColumnType::State:
            return history ? QString() : AlarmStateText(a);
        case HmiAlarmColumnType::Event:
            return history ? AlarmEventText(a.event) : QString();
        case HmiAlarmColumnType::Name:
            return a.name;
        case HmiAlarmColumnType::Message:
            return AlarmBodyText(a);
        case HmiAlarmColumnType::Priority:
            return QStringLiteral("%1 (%2)").arg(a.className).arg(a.priority);
        case HmiAlarmColumnType::Class:
            return a.className;
        case HmiAlarmColumnType::Group:
            return a.group;
        case HmiAlarmColumnType::Value:
            return a.readable ? NumberText(a.value) : QStringLiteral("—");
        case HmiAlarmColumnType::Timestamp:
            // 历史行的时间由设备按自己的格式给（wallClock 是文本），元素上的
            // 日期/时间格式只作用于活动行的激活时刻。
            return history ? a.wallClock
                           : AlarmStampText(a.activeSinceMs,
                                            QString::fromStdString(e.dateFormat),
                                            QString::fromStdString(e.timeFormat));
        case HmiAlarmColumnType::TimestampActive:
            return a.activeSinceMs > 0
                       ? AlarmStampText(a.activeSinceMs, QString::fromStdString(e.dateFormat),
                                        QString::fromStdString(e.timeFormat))
                       : QStringLiteral("—");
        case HmiAlarmColumnType::TimestampInactive:
            return a.clearedSinceMs > 0
                       ? AlarmStampText(a.clearedSinceMs, QString::fromStdString(e.dateFormat),
                                        QString::fromStdString(e.timeFormat))
                       : QStringLiteral("—");
        case HmiAlarmColumnType::TimestampAck:
            return a.ackedSinceMs > 0
                       ? AlarmStampText(a.ackedSinceMs, QString::fromStdString(e.dateFormat),
                                        QString::fromStdString(e.timeFormat))
                       : QStringLiteral("—");
        case HmiAlarmColumnType::AckComment:
            return a.ackComment;
        case HmiAlarmColumnType::AckUser:
            return a.ackUser;
        case HmiAlarmColumnType::LatchVar1:
            return a.latchValues.size() > 0 ? a.latchValues[0] : QStringLiteral("—");
        case HmiAlarmColumnType::LatchVar2:
            return a.latchValues.size() > 1 ? a.latchValues[1] : QStringLiteral("—");
        case HmiAlarmColumnType::MessageN: {
            const int idx = col.messageIndex - 1;
            if (idx >= 0 && idx < a.messages.size()) return a.messages[idx];
            if (col.messageIndex == 1) return AlarmBodyText(a);
            return QString();
        }
    }
    return QString();
}

// 列类型下拉框里的词（与表头词分开：表头是表里的列名，下拉要能区分"等级/类"）。
QString AlarmColumnTypeLabel(ladderapp::HmiAlarmColumnType t)
{
    using ladderapp::HmiAlarmColumnType;
    switch (t) {
        case HmiAlarmColumnType::State:     return HmiCanvas::tr("状态");
        case HmiAlarmColumnType::Name:      return HmiCanvas::tr("名称");
        case HmiAlarmColumnType::Message:   return HmiCanvas::tr("消息（信息）");
        case HmiAlarmColumnType::Priority:  return HmiCanvas::tr("等级（类+优先级）");
        case HmiAlarmColumnType::Class:     return HmiCanvas::tr("类");
        case HmiAlarmColumnType::Group:     return HmiCanvas::tr("组");
        case HmiAlarmColumnType::Value:     return HmiCanvas::tr("数值（价值）");
        case HmiAlarmColumnType::Timestamp: return HmiCanvas::tr("时间戳");
        case HmiAlarmColumnType::Event:     return HmiCanvas::tr("事件");
        case HmiAlarmColumnType::TimestampActive:   return HmiCanvas::tr("激活时间戳");
        case HmiAlarmColumnType::TimestampInactive: return HmiCanvas::tr("失效时间戳");
        case HmiAlarmColumnType::TimestampAck:      return HmiCanvas::tr("确认时间戳");
        case HmiAlarmColumnType::AckComment:        return HmiCanvas::tr("确认备注");
        case HmiAlarmColumnType::AckUser:           return HmiCanvas::tr("确认用户");
        case HmiAlarmColumnType::LatchVar1:         return HmiCanvas::tr("锁存变量 1");
        case HmiAlarmColumnType::LatchVar2:         return HmiCanvas::tr("锁存变量 2");
        case HmiAlarmColumnType::MessageN:          return HmiCanvas::tr("第 n 条消息");
    }
    return QString();
}

// 类过滤文本框 → 列表：逗号分隔，去掉空项与空白（对侧是选择对话框，没有空项这回事）。
std::vector<std::string> ParseAlarmClassList(const QString& text)
{
    std::vector<std::string> out;
    for (const QString& part : text.split(QLatin1Char(','))) {
        const QString name = part.trimmed();
        if (!name.isEmpty()) out.push_back(name.toStdString());
    }
    return out;
}

// 列宽：默认列集沿用 AU 批复核过的布局（宽表按文字带宽给足）；其余按显式宽度 +
// 自动列按权重分剩余宽度，整体超宽再按比例缩（保底 12px）。
std::vector<int> AlarmColumnWidths(const std::vector<ladderapp::HmiAlarmColumn>& columns,
                                   bool history, int contentW)
{
    const std::size_t n = columns.size();
    std::vector<int> w(n, 0);
    const bool allAuto = std::all_of(
        columns.begin(), columns.end(),
        [](const ladderapp::HmiAlarmColumn& c) { return c.width == 0; });
    ladderapp::HmiElement probe;
    probe.alarmHistory = history;
    const auto defaults = EffectiveAlarmColumns(probe);
    const bool isDefaultSet =
        columns.size() == defaults.size() &&
        std::equal(columns.begin(), columns.end(), defaults.begin(),
                   [](const ladderapp::HmiAlarmColumn& a,
                      const ladderapp::HmiAlarmColumn& b) { return a.type == b.type; });
    if (allAuto && isDefaultSet && contentW >= 340) {
        if (history) {
            const int timeW = std::min(190, std::max(120, contentW * 32 / 100));
            const int eventW = std::min(100, std::max(60, contentW * 16 / 100));
            const int nameW = std::min(120, std::max(70, contentW * 18 / 100));
            w = {timeW, eventW, nameW,
                 std::max(20, contentW - timeW - eventW - nameW)};
        } else {
            const int stateW = std::min(110, std::max(88, contentW * 19 / 100));
            const int nameW = std::min(120, std::max(70, contentW * 18 / 100));
            const int classW = std::min(120, std::max(88, contentW * 21 / 100));
            const int groupW = std::min(90, std::max(60, contentW * 15 / 100));
            w = {stateW, nameW,
                 std::max(20, contentW - stateW - nameW - classW - groupW), classW,
                 groupW};
        }
        return w;
    }
    int explicitUsed = 0;
    int zeroCnt = 0;
    int lastZero = -1;
    double weightSum = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        if (columns[i].width > 0) {
            w[i] = columns[i].width;
            explicitUsed += w[i];
        } else {
            ++zeroCnt;
            weightSum += AlarmColumnWeight(columns[i].type);
            lastZero = static_cast<int>(i);
        }
    }
    if (zeroCnt > 0) {
        const int need = explicitUsed + 16 * zeroCnt;
        if (need >= contentW) {
            for (std::size_t i = 0; i < n; ++i)
                w[i] = columns[i].width > 0 ? columns[i].width : 16;
        } else {
            const int remaining = contentW - explicitUsed;
            int used = 0;
            for (std::size_t i = 0; i < n; ++i) {
                if (columns[i].width > 0) continue;
                int share = std::max(16, static_cast<int>(remaining *
                                                          AlarmColumnWeight(columns[i].type) /
                                                          weightSum));
                if (static_cast<int>(i) == lastZero)
                    share = std::max(16, remaining - used);
                w[i] = share;
                used += share;
            }
        }
    }
    long long sum = 0;
    for (int x : w) sum += x;
    if (sum > contentW && sum > 0) {
        int used = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if (i + 1 == n) {
                w[i] = std::max(12, contentW - used);
                break;
            }
            w[i] = std::max(12, static_cast<int>(static_cast<double>(w[i]) * contentW /
                                                 static_cast<double>(sum)));
            used += w[i];
        }
    }
    return w;
}

}  // namespace

QString FormatHmiValue(double value, const std::string& format)
{
    if (format.empty()) return NumberText(value);
    QString out;
    bool matched = false;
    const std::size_t n = format.size();
    for (std::size_t i = 0; i < n; ) {
        if (format[i] != '%') {
            out += QChar::fromLatin1(format[i++]);
            continue;
        }
        if (i + 1 < n && format[i + 1] == '%') {
            out += QLatin1Char('%');
            i += 2;
            continue;
        }
        if (matched) {
            out += QChar::fromLatin1(format[i++]);
            continue;
        }
        std::size_t j = i + 1;
        bool zeroPad = false;
        if (j < n && format[j] == '0') { zeroPad = true; ++j; }
        int width = 0;
        while (j < n && std::isdigit(static_cast<unsigned char>(format[j]))) {
            width = std::min(12, width * 10 + (format[j] - '0'));
            ++j;
        }
        int prec = -1;
        if (j < n && format[j] == '.') {
            ++j;
            prec = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(format[j]))) {
                prec = std::min(6, prec * 10 + (format[j] - '0'));
                ++j;
            }
        }
        if (j < n) {
            const char spec = format[j];
            if (spec == 'f' || spec == 'F') {
                const int p = prec >= 0 ? prec : 2;
                QString num = QString::number(value, 'f', p);
                if (width > num.size())
                    num = QString(width - num.size(), zeroPad ? QLatin1Char('0') : QLatin1Char(' ')) + num;
                out += num;
                matched = true;
                i = j + 1;
                continue;
            }
            if (spec == 'd' || spec == 'i' || spec == 'x' || spec == 'X') {
                const qint64 iv = static_cast<qint64>(std::llround(value));
                const int base = (spec == 'x' || spec == 'X') ? 16 : 10;
                QString num = (base == 16 && iv >= 0)
                                  ? QString::number(static_cast<quint64>(iv), 16)
                                  : QString::number(iv, base);
                if (spec == 'X') num = num.toUpper();
                if (width > num.size())
                    num = QString(width - num.size(), zeroPad ? QLatin1Char('0') : QLatin1Char(' ')) + num;
                out += num;
                matched = true;
                i = j + 1;
                continue;
            }
        }
        out += QChar::fromLatin1(format[i++]);
    }
    return matched ? out : NumberText(value);
}

bool ParseHmiAlarmData(const QJsonObject& reply, std::vector<HmiAlarmItem>& live,
                       std::vector<HmiAlarmItem>& events, QString* why)
{
    live.clear();
    events.clear();
    const auto parseArray = [](const QJsonValue& value, std::vector<HmiAlarmItem>& out,
                               bool history, QString* err) {
        if (value.isUndefined() || value.isNull()) return true;
        if (!value.isArray()) {
            if (err) *err = history ? QStringLiteral("events 不是数组")
                                    : QStringLiteral("alarms 不是数组");
            return false;
        }
        for (const QJsonValue& v : value.toArray()) {
            if (!v.isObject()) {
                if (err) *err = history ? QStringLiteral("events 里有非对象项")
                                        : QStringLiteral("alarms 里有非对象项");
                return false;
            }
            const QJsonObject o = v.toObject();
            HmiAlarmItem it;
            it.name = o.value(QStringLiteral("name")).toString();
            it.message = o.value(QStringLiteral("message")).toString();
            const QJsonArray msgs = o.value(QStringLiteral("messages")).toArray();
            for (const QJsonValue& mv : msgs) it.messages << mv.toString();
            if (it.messages.isEmpty() && !it.message.isEmpty()) it.messages << it.message;
            it.className = o.value(QStringLiteral("class")).toString();
            it.group = o.value(QStringLiteral("group")).toString();
            it.priority = o.value(QStringLiteral("priority")).toInt(100);
            const QJsonValue valueField = o.value(QStringLiteral("value"));
            it.readable = o.value(QStringLiteral("readable")).toBool(false) &&
                          !valueField.isNull();
            it.value = valueField.toDouble(0.0);
            it.ackUser = o.value(QStringLiteral("ackUser")).toString();
            it.ackComment = o.value(QStringLiteral("ackComment")).toString();
            const QJsonObject lvo = o.value(QStringLiteral("latchValues")).toObject();
            for (auto lit = lvo.begin(); lit != lvo.end(); ++lit) {
                const QString lvStr = lit.value().isString()
                                          ? lit.value().toString()
                                          : NumberText(lit.value().toDouble(0.0));
                it.latchValues << QStringLiteral("%1=%2").arg(lit.key(), lvStr);
            }
            if (history) {
                it.event = o.value(QStringLiteral("event")).toString();
                it.wallClock = o.value(QStringLiteral("wallClock")).toString();
            } else {
                it.active = o.value(QStringLiteral("active")).toBool(false);
                // 协议里 acked = "当前没有未确认记录"；缺省当成已确认（不虚报红点）。
                it.unacked = !o.value(QStringLiteral("acked")).toBool(true);
                it.shadowed = o.value(QStringLiteral("shadowed")).toBool(false);
                it.activeSinceMs = static_cast<qint64>(
                    o.value(QStringLiteral("activeSinceMs")).toDouble(0.0));
                it.clearedSinceMs = static_cast<qint64>(
                    o.value(QStringLiteral("clearedSinceMs")).toDouble(0.0));
                it.ackedSinceMs = static_cast<qint64>(
                    o.value(QStringLiteral("ackedSinceMs")).toDouble(0.0));
                const QJsonObject disp = o.value(QStringLiteral("display")).toObject();
                if (!disp.isEmpty()) {
                    it.displayFg = disp.value(QStringLiteral("fgColor")).toString();
                    it.displayBg = disp.value(QStringLiteral("bgColor")).toString();
                    it.displayFontName = disp.value(QStringLiteral("fontName")).toString();
                    it.displayFontSize = disp.value(QStringLiteral("fontSize")).toInt(0);
                    it.displayBold = disp.value(QStringLiteral("bold")).toBool(false);
                    it.displayItalic = disp.value(QStringLiteral("italic")).toBool(false);
                    it.displayBitmap = disp.value(QStringLiteral("bitmap")).toString();
                    it.displayTransparent = disp.value(QStringLiteral("transparent")).toBool(false);
                    it.displayTransparentColor = disp.value(QStringLiteral("transparentColor")).toString();
                }
            }
            out.push_back(std::move(it));
        }
        return true;
    };
    if (!parseArray(reply.value(QStringLiteral("alarms")), live, false, why)) return false;
    if (!parseArray(reply.value(QStringLiteral("events")), events, true, why)) return false;
    return true;
}

std::vector<HmiAlarmItem> HmiVisibleAlarms(const std::vector<HmiAlarmItem>& live,
                                           const ladderapp::HmiElement& element)
{
    std::vector<HmiAlarmItem> out;
    for (const auto& a : live)
        if (IsCurrentAlarm(a) && MatchesElementFilter(a, element)) out.push_back(a);
    return out;
}

std::vector<HmiAlarmItem> HmiVisibleEvents(const std::vector<HmiAlarmItem>& events,
                                           const ladderapp::HmiElement& element)
{
    std::vector<HmiAlarmItem> out;
    for (auto it = events.rbegin(); it != events.rend(); ++it)
        if (MatchesElementFilter(*it, element)) out.push_back(*it);   // newest first
    return out;
}

const HmiAlarmItem* HmiPickBanner(const std::vector<HmiAlarmItem>& live,
                                  const std::vector<HmiAlarmItem>& events,
                                  const ladderapp::HmiElement& element)
{
    const bool history = element.alarmHistory;
    const auto& source = history ? events : live;
    const HmiAlarmItem* best = nullptr;
    for (const auto& a : source) {
        if (!history && !IsCurrentAlarm(a)) continue;
        if (!MatchesFilter(a, QString::fromStdString(element.alarmFilter))) continue;
        if (best == nullptr) {
            best = &a;
            continue;
        }
        if (element.bannerCriterion == ladderapp::HmiAlarmBannerCriterion::Newest) {
            // 历史事件数组是旧→新，后出现的更新；活动行按激活时刻。
            if (history || a.activeSinceMs >= best->activeSinceMs) best = &a;
        } else if (a.priority < best->priority ||
                   (a.priority == best->priority &&
                    (history || a.activeSinceMs >= best->activeSinceMs))) {
            best = &a;
        }
    }
    return best;
}

std::vector<ladderapp::HmiAlarmColumn> EffectiveAlarmColumns(const HmiElement& element)
{
    using ladderapp::HmiAlarmColumnType;
    const auto col = [](HmiAlarmColumnType t) {
        ladderapp::HmiAlarmColumn c;
        c.type = t;
        return c;
    };
    if (!element.alarmColumns.empty()) return element.alarmColumns;
    // 默认列 = AU 批人工复核过的固定列。对侧默认列是"时间戳 + 信息"两列；不改成
    // 对侧默认是有意差异（会丢掉状态/等级/组这些现场要看的列），见盘点 §44。
    if (element.alarmHistory)
        return {col(HmiAlarmColumnType::Timestamp), col(HmiAlarmColumnType::Event),
                col(HmiAlarmColumnType::Name), col(HmiAlarmColumnType::Message)};
    return {col(HmiAlarmColumnType::State), col(HmiAlarmColumnType::Name),
            col(HmiAlarmColumnType::Message), col(HmiAlarmColumnType::Priority),
            col(HmiAlarmColumnType::Group)};
}

QString AlarmStampText(qint64 msSinceEpoch, const QString& dateFormat,
                       const QString& timeFormat)
{
    if (msSinceEpoch <= 0) return QStringLiteral("—");
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(msSinceEpoch);
    const QString date = dateFormat.trimmed();
    const QString time = timeFormat.trimmed();
    // 两段都可关：只写日期、只写时间、或两段都不写（此时给一个空串而不是"—"，
    // "没配格式"和"没有戳"是两件事）。
    if (date.isEmpty() && time.isEmpty()) return QString();
    if (date.isEmpty()) return t.toString(time);
    if (time.isEmpty()) return t.toString(date);
    return t.toString(date) + QLatin1Char(' ') + t.toString(time);
}

AlarmTableMetrics AlarmTableLayoutOf(const HmiElement& element, int width, int height,
                                     int rowCount)
{
    AlarmTableMetrics m;
    m.titleH = kAlarmTitleH;
    m.headerH = element.showColumnHeader ? kAlarmHeaderH : 0;
    m.rowH = std::clamp(element.rowHeight, 12, 80);
    // 行表头：开关关掉与"宽 0"同义（两个字段都留，是因为对侧也是开关 + 宽度）。
    m.rowHeaderW = element.showRowHeader ? std::clamp(element.rowHeaderWidth, 0, 240) : 0;
    const int rowsTop = m.titleH + m.headerH;
    const int availH = std::max(0, height - rowsTop - 2);
    m.visibleRows = m.rowH > 0 ? availH / m.rowH : 0;
    // 滚动条只在"配了大小 + 真的装不下"时出现：装得下还画一条灰槽只是噪声。
    const bool needScroll = element.scrollBarSize > 0 && rowCount > m.visibleRows &&
                            m.visibleRows > 0;
    m.scrollBarW = needScroll ? std::clamp(element.scrollBarSize, 8, 40) : 0;
    m.maxScrollRow = std::max(0, rowCount - m.visibleRows);
    m.bodyW = std::max(1, width - 2 - m.rowHeaderW - m.scrollBarW);
    return m;
}

int AlarmScrollRow(int current, int wheelSteps, int maxScrollRow)
{
    if (maxScrollRow <= 0) return 0;
    return std::clamp(current + wheelSteps * 3, 0, maxScrollRow);
}

Qt::Alignment AlarmColumnAlignment(const ladderapp::HmiAlarmColumn& column)
{
    const Qt::Alignment base = Qt::AlignVCenter;
    switch (column.align) {
        case 1:  return base | Qt::AlignHCenter;
        case 2:  return base | Qt::AlignRight;
        default: return base | Qt::AlignLeft;
    }
}

int AlarmRowHitTest(const HmiElement& element, const QRect& box, const QPoint& pos,
                    int rowCount, int firstRow)
{
    if (rowCount <= 0 || box.isEmpty()) return -1;
    const AlarmTableMetrics m =
        AlarmTableLayoutOf(element, box.width(), box.height(), rowCount);
    if (m.visibleRows <= 0) return -1;
    const int rowsTop = box.y() + m.titleH + m.headerH;
    // 行表头（行号格）也算这一行：对侧就是点行号选行。
    const int left = box.x() + 1;
    const int right = left + m.rowHeaderW + std::max(1, m.bodyW);
    if (pos.x() < left || pos.x() >= right) return -1;
    if (pos.y() < rowsTop || pos.y() >= rowsTop + m.visibleRows * m.rowH) return -1;
    const int row = (pos.y() - rowsTop) / m.rowH;
    if (row < 0 || row >= m.visibleRows) return -1;
    const int absolute = firstRow + row;
    if (absolute < 0 || absolute >= rowCount) return -1;
    return absolute;
}

QRect HmiImageTargetRect(const QRect& box, const QSize& imageSize, int mode)
{
    if (box.isEmpty() || imageSize.width() <= 0 || imageSize.height() <= 0) return QRect();
    switch (mode) {
        case 0:  // Stretch：整个框
            return box;
        case 1:  // Center：原尺寸居中（超出部分由绘制方裁）
            return QRect(box.center().x() - imageSize.width() / 2,
                         box.center().y() - imageSize.height() / 2,
                         imageSize.width(), imageSize.height());
        case 2:  // Tile：没有单一目标矩形
            return QRect();
        case 3: {  // Fit：等比缩放到装得下，居中
            const double sx = double(box.width()) / double(imageSize.width());
            const double sy = double(box.height()) / double(imageSize.height());
            const double s = std::min(sx, sy);
            // 至少 1 像素：极端长条图缩放后四舍五入到 0 会什么都看不见。
            const int w = std::max(1, int(std::lround(imageSize.width() * s)));
            const int h = std::max(1, int(std::lround(imageSize.height() * s)));
            return QRect(box.center().x() - w / 2, box.center().y() - h / 2, w, h);
        }
        default:
            return box;
    }
}

QPolygonF HmiTrendPolyline(const QVector<QPointF>& samples, qint64 nowMs, int windowSec,
                           double min, double max, const QRect& plot)
{
    QPolygonF poly;
    if (samples.isEmpty() || plot.isEmpty() || windowSec <= 0 || !(max > min)) return poly;
    const qint64 spanMs = qint64(windowSec) * 1000;
    const qint64 from = nowMs - spanMs;
    const double span = max - min;
    for (const QPointF& s : samples) {
        const qint64 t = qint64(s.x());
        if (t < from || t > nowMs) continue;   // 窗口外的老点/未来点不画
        const double ratio = std::clamp((s.y() - min) / span, 0.0, 1.0);
        // 左端是窗口起点、右端是"现在"：用 [left, left+width] 的连续映射（不用
        // right()/bottom()：QRect 的那两个值是 width-1，会把两端各缩进 1 px）。
        const double x = plot.left() +
                         (1.0 - double(nowMs - t) / double(spanMs)) * plot.width();
        const double y = plot.top() + (1.0 - ratio) * plot.height();
        poly << QPointF(x, y);
    }
    return poly;
}

bool ResolveAlarmSort(const HmiElement& element, const QHash<QString, double>& values,
                      const QSet<QString>& missing, ladderapp::HmiAlarmColumnType& column,
                      bool& ascending)
{
    if (element.alarmSortColumnVar.empty()) return false;
    const QString colVar = QString::fromStdString(element.alarmSortColumnVar);
    if (missing.contains(colVar) || !values.contains(colVar)) return false;
    const long long raw = std::llround(values.value(colVar));
    if (raw < 0 || raw > static_cast<long long>(ladderapp::HmiAlarmColumnType::MessageN))
        return false;
    column = static_cast<ladderapp::HmiAlarmColumnType>(raw);
    ascending = true;   // 方向变量没配/读不到 = 升序（对侧 TRUE 升序、FALSE 降序）
    if (!element.alarmSortDirVar.empty()) {
        const QString dirVar = QString::fromStdString(element.alarmSortDirVar);
        if (!missing.contains(dirVar) && values.contains(dirVar))
            ascending = values.value(dirVar) > 0.5;
    }
    return true;
}

std::vector<HmiAlarmItem> SortAlarmRows(std::vector<HmiAlarmItem> rows,
                                        ladderapp::HmiAlarmColumnType column, bool ascending,
                                        bool history)
{
    std::stable_sort(
        rows.begin(), rows.end(),
        [&](const HmiAlarmItem& a, const HmiAlarmItem& b) {
            if (column == ladderapp::HmiAlarmColumnType::Value && a.readable != b.readable)
                return a.readable;   // 值列：读不到的行恒在末尾（与方向无关）
            const int c = CompareAlarmKey(a, b, column, history);
            return ascending ? c < 0 : c > 0;
        });
    return rows;
}

// ===========================================================================
// HmiCanvas
// ===========================================================================
HmiCanvas::HmiCanvas(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAutoFillBackground(false);
    setFocusPolicy(Qt::ClickFocus);
}

QSize HmiCanvas::sizeHint() const
{
    return QSize(std::max(1, int(std::lround(m_page.width * m_zoom))),
                 std::max(1, int(std::lround(m_page.height * m_zoom))));
}

void HmiCanvas::setZoom(double zoom)
{
    const double clamped = std::clamp(zoom, 0.5, 2.0);
    if (std::abs(clamped - m_zoom) < 1e-6) return;
    m_zoom = clamped;
    setFixedSize(sizeHint());
    emit zoomChanged(m_zoom);
    update();
}

void HmiCanvas::setSnapToGrid(bool snap)
{
    m_snapToGrid = snap;
}

QPoint HmiCanvas::ToCanvasPos(const QPoint& widgetPos) const
{
    if (std::abs(m_zoom - 1.0) < 1e-6) return widgetPos;
    return QPoint(int(std::lround(widgetPos.x() / m_zoom)),
                  int(std::lround(widgetPos.y() / m_zoom)));
}

bool HmiCanvas::IsElementHiddenLive(const HmiElement& e) const
{
    if (m_editing || e.invisibleVar.empty()) return false;
    const QString var = QString::fromStdString(e.invisibleVar);
    if (m_missing.contains(var) || !m_values.contains(var)) return false;
    return m_values.value(var, 0.0) > 0.5;
}

bool HmiCanvas::IsElementHidden(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_page.elements.size())) return false;
    return IsElementHiddenLive(m_page.elements[std::size_t(index)]);
}

bool HmiCanvas::IsElementDisabledLive(const HmiElement& e) const
{
    if (m_editing || e.disableVar.empty()) return false;
    const QString var = QString::fromStdString(e.disableVar);
    if (m_missing.contains(var) || !m_values.contains(var)) return false;
    return m_values.value(var, 0.0) > 0.5;
}

bool HmiCanvas::IsElementDisabled(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_page.elements.size())) return false;
    return IsElementDisabledLive(m_page.elements[std::size_t(index)]);
}

bool HmiCanvas::IsElementBlinkingOff(const HmiElement& e) const
{
    if (m_editing || m_blinkPhase || e.blinkVar.empty()) return false;
    const QString var = QString::fromStdString(e.blinkVar);
    if (m_missing.contains(var) || !m_values.contains(var)) return false;
    return m_values.value(var, 0.0) > 0.5;
}

QPoint HmiCanvas::LiveOffset(const HmiElement& e) const
{
    if (m_editing) return QPoint(0, 0);
    int dx = 0;
    int dy = 0;
    if (!e.xOffsetVar.empty()) {
        const QString vx = QString::fromStdString(e.xOffsetVar);
        if (!m_missing.contains(vx) && m_values.contains(vx))
            dx = static_cast<int>(std::lround(m_values.value(vx, 0.0)));
    }
    if (!e.yOffsetVar.empty()) {
        const QString vy = QString::fromStdString(e.yOffsetVar);
        if (!m_missing.contains(vy) && m_values.contains(vy))
            dy = static_cast<int>(std::lround(m_values.value(vy, 0.0)));
    }
    return QPoint(dx, dy);
}

QRect HmiCanvas::EffectiveElementRect(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_page.elements.size())) return QRect();
    return ElementRect(m_page.elements[std::size_t(index)]);
}

QString HmiCanvas::ElementTooltipAt(const QPoint& canvasPos) const
{
    const int hit = HitTest(canvasPos);
    if (hit < 0 || hit >= static_cast<int>(m_page.elements.size())) return QString();
    return QString::fromStdString(m_page.elements[std::size_t(hit)].tooltip);
}

bool HmiCanvas::event(QEvent* ev)
{
    if (ev != nullptr && ev->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(ev);
        const QString tip = ElementTooltipAt(ToCanvasPos(he->pos()));
        if (!tip.isEmpty())
            QToolTip::showText(he->globalPos(), tip, this);
        else
            QToolTip::hideText();
        ev->accept();
        return true;
    }
    return QWidget::event(ev);
}

int HmiCanvas::EffectiveColorIndex(const HmiElement& e) const
{
    if (m_editing || e.colorVar.empty()) return e.color;
    const QString var = QString::fromStdString(e.colorVar);
    if (m_missing.contains(var) || !m_values.contains(var)) return e.color;
    const long long cv = std::llround(m_values.value(var, 0.0));
    if (cv == 0) return e.color;
    if (cv == 1 && e.color == 1) return 0;   // 原色已是红时 BOOL=TRUE 切绿以示区分
    return std::clamp<int>(static_cast<int>(cv), 0, 3);
}

void HmiCanvas::setPage(const HmiPage& page)
{
    // 滚动位置的下标是"本页第几个元素"：换页面时同一个下标指的是另一张表，
    // 必须清掉（同一页内的属性编辑要保留滚动位置，所以按页名判而不是每次清）。
    if (m_page.name != page.name) {
        m_scroll.clear();
        m_alarmSel.clear();
        m_drawnRows.clear();
        m_drawnFirstRow.clear();
        m_pressed = -1;
        // 趋势采样也按页清：不同页面的同名变量不是同一条曲线（窗口/量程都可能不同）。
        m_trend.clear();
    }
    m_page = page;
    m_drawOrder = ladderapp::HmiDrawOrder(m_page.elements);
    if (m_selected >= static_cast<int>(m_page.elements.size())) m_selected = -1;
    setFixedSize(sizeHint());
    update();
}

void HmiCanvas::setImages(const std::vector<ladderapp::HmiImage>& images)
{
    if (images.size() == m_imagesSrc.size()) {
        bool same = true;
        for (std::size_t i = 0; i < images.size(); ++i) {
            if (images[i].name != m_imagesSrc[i].name ||
                images[i].data != m_imagesSrc[i].data) {
                same = false;
                break;
            }
        }
        if (same) return;
    }
    m_imagesSrc = images;
    m_pixmaps.clear();   // 图片表变了才重新解码
    update();
}

QPixmap HmiCanvas::PixmapFor(const std::string& name) const
{
    const QString key = QString::fromStdString(name).trimmed().toLower();
    if (key.isEmpty()) return QPixmap();
    auto it = m_pixmaps.find(key);
    if (it != m_pixmaps.end()) return it.value();
    QPixmap pm;
    const ladderapp::HmiImage* img = ladderapp::FindHmiImage(m_imagesSrc, name);
    if (img != nullptr && !img->data.empty()) {
        QImage decoded;
        const QByteArray raw = QByteArray::fromStdString(img->data);
        if (decoded.loadFromData(QByteArray::fromBase64(raw))) pm = QPixmap::fromImage(decoded);
        // 解不出来也缓存空 pixmap：每帧重试 1 MB 的坏数据会把界面拖死。
    }
    m_pixmaps.insert(key, pm);
    return pm;
}

void HmiCanvas::DrawImage(QPainter& p, const HmiElement& e, const QRect& r) const
{
    const QPixmap pm = PixmapFor(e.image);
    const QRect inner = r.adjusted(1, 1, -1, -1);
    if (pm.isNull()) {
        // 占位框：没选图/图不在表里/解码失败都画成同一个样子，属性面板会给出原因。
        p.setPen(QPen(palette().color(QPalette::Mid), 1, Qt::DashLine));
        p.setBrush(palette().color(QPalette::AlternateBase));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        p.setPen(palette().color(QPalette::Text));
        p.drawText(r, Qt::AlignCenter,
                   e.image.empty() ? QObject::tr("（未选图片）")
                                   : QObject::tr("（图片缺失）"));
        return;
    }
    p.save();
    p.setClipRect(r);
    if (e.imageMode == int(ladderapp::HmiImageMode::Tile)) {
        // 平铺：从框左上角开始按原始像素铺，超出部分靠 clip 裁掉。
        for (int y = inner.top(); y <= inner.bottom(); y += pm.height())
            for (int x = inner.left(); x <= inner.right(); x += pm.width())
                p.drawPixmap(x, y, pm);
    } else {
        const QRect target = HmiImageTargetRect(
            inner, pm.size(), e.imageMode);
        if (!target.isEmpty()) p.drawPixmap(target, pm);
    }
    p.restore();
}

void HmiCanvas::SampleTrends()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool any = false;
    auto sampleOne = [&](const QString& var, int winSec) {
        if (var.isEmpty() || m_missing.contains(var) || !m_values.contains(var)) return;
        QVector<QPointF>& samples = m_trend[var];
        const double v = m_values.value(var);
        if (samples.isEmpty() || samples.constLast().x() < double(now))
            samples.append(QPointF(double(now), v));
        const qint64 from = now - qint64(std::max(5, winSec)) * 4000;
        int drop = 0;
        while (drop < samples.size() && qint64(samples[drop].x()) < from) ++drop;
        if (drop > 0) samples.remove(0, drop);
        any = true;
    };
    for (const HmiElement& e : m_page.elements) {
        if (e.type != HmiElementType::Trend) continue;
        sampleOne(QString::fromStdString(e.var).trimmed(), e.trendWindow);
        for (const std::string& tv : e.trendVars)
            sampleOne(QString::fromStdString(tv).trimmed(), e.trendWindow);
    }
    if (any) update();
}

void HmiCanvas::setEditing(bool editing)
{
    m_editing = editing;
    if (editing) {
        m_pressed = -1;
    } else {
        m_marqueeActive = false;
        m_marqueeRect = QRect();
        m_multiDrag = false;
        m_multiDragMoved = false;
        m_multiDragDelta = QPoint();
    }
    update();
}

void HmiCanvas::setValues(const QHash<QString, double>& values, const QSet<QString>& missing)
{
    m_values = values;
    m_missing = missing;
    SampleTrends();
    update();
}

void HmiCanvas::setAlarmData(const std::vector<HmiAlarmItem>& live,
                             const std::vector<HmiAlarmItem>& events, bool valid)
{
    m_liveAlarms = live;
    m_events = events;
    m_alarmsValid = valid;
    update();
}

void HmiCanvas::setSelected(int index)
{
    m_selected = index;
    m_multiSelected.clear();
    if (index >= 0 && index < static_cast<int>(m_page.elements.size()))
        m_multiSelected.insert(index);
    update();
}

void HmiCanvas::setSelectedIndices(const QSet<int>& indices, int primary)
{
    m_multiSelected.clear();
    const int n = static_cast<int>(m_page.elements.size());
    for (int idx : indices) {
        if (idx >= 0 && idx < n) m_multiSelected.insert(idx);
    }
    if (primary >= 0 && primary < n) {
        m_selected = primary;
        m_multiSelected.insert(primary);
    } else if (!m_multiSelected.isEmpty()) {
        m_selected = *m_multiSelected.constBegin();
    } else {
        m_selected = -1;
    }
    update();
}

QSet<int> HmiCanvas::SelectedIndices() const
{
    QSet<int> out;
    const int n = static_cast<int>(m_page.elements.size());
    for (int idx : m_multiSelected) {
        if (idx >= 0 && idx < n) out.insert(idx);
    }
    if (m_selected >= 0 && m_selected < n) out.insert(m_selected);
    return out;
}

QRect HmiCanvas::ElementRect(const HmiElement& e) const
{
    const QPoint off = LiveOffset(e);
    return QRect(e.x + off.x(), e.y + off.y(), e.w, e.h);
}

HmiCanvas::ResizeHandle HmiCanvas::HitHandle(const QPoint& pos) const
{
    if (!m_editing || m_selected < 0 ||
        m_selected >= static_cast<int>(m_page.elements.size()))
        return ResizeHandle::None;
    if (m_page.elements[std::size_t(m_selected)].locked) return ResizeHandle::None;
    QRect r = ElementRect(m_page.elements[std::size_t(m_selected)]);
    if (m_selected == m_dragIndex && !m_dragRect.isNull()) r = m_dragRect;
    const QRect outer = r.adjusted(-2, -2, 2, 2);
    const int cx = outer.center().x();
    const int cy = outer.center().y();
    struct HandlePt { ResizeHandle id; QPoint pt; };
    const HandlePt pts[] = {
        {ResizeHandle::NW, outer.topLeft()},
        {ResizeHandle::N,  QPoint(cx, outer.top())},
        {ResizeHandle::NE, outer.topRight()},
        {ResizeHandle::E,  QPoint(outer.right(), cy)},
        {ResizeHandle::SE, outer.bottomRight()},
        {ResizeHandle::S,  QPoint(cx, outer.bottom())},
        {ResizeHandle::SW, outer.bottomLeft()},
        {ResizeHandle::W,  QPoint(outer.left(), cy)},
    };
    for (const auto& h : pts) {
        if (QRect(h.pt.x() - 5, h.pt.y() - 5, 11, 11).contains(pos))
            return h.id;
    }
    return ResizeHandle::None;
}

Qt::CursorShape HmiCanvas::CursorForHandle(ResizeHandle h)
{
    switch (h) {
        case ResizeHandle::NW:
        case ResizeHandle::SE: return Qt::SizeFDiagCursor;
        case ResizeHandle::NE:
        case ResizeHandle::SW: return Qt::SizeBDiagCursor;
        case ResizeHandle::N:
        case ResizeHandle::S:  return Qt::SizeVerCursor;
        case ResizeHandle::E:
        case ResizeHandle::W:  return Qt::SizeHorCursor;
        default:               return Qt::ArrowCursor;
    }
}

int HmiCanvas::HitTest(const QPoint& pos) const
{
    // Topmost first: the element painted last wins, which is what the eye expects.
    // 用与绘制同一份次序（z 升序）逆着找，避免"看到的在上面、点到的却是下面那个"。
    for (auto it = m_drawOrder.rbegin(); it != m_drawOrder.rend(); ++it) {
        const HmiElement& e = m_page.elements[std::size_t(*it)];
        if (IsElementHiddenLive(e)) continue;
        if (ElementRect(e).contains(pos)) return *it;
    }
    return -1;
}

int HmiCanvas::AlarmRowAt(int index, const QPoint& pos) const
{
    if (index < 0 || index >= static_cast<int>(m_page.elements.size())) return -1;
    const auto rows = m_drawnRows.constFind(index);
    if (rows == m_drawnRows.constEnd()) return -1;   // 还没画过（没数据）
    const HmiElement& e = m_page.elements[std::size_t(index)];
    return AlarmRowHitTest(e, ElementRect(e), pos, static_cast<int>(rows->size()),
                           m_drawnFirstRow.value(index, 0));
}

QColor HmiCanvas::InkColor() const
{
    const QString bg1 = QString::fromStdString(m_page.background);
    const QString bg2 = QString::fromStdString(m_page.background2);
    if (bg1.isEmpty() && bg2.isEmpty()) return palette().color(QPalette::Text);
    const QColor c1(bg1);
    const QColor c2(bg2);
    if (!c1.isValid() && !c2.isValid()) return palette().color(QPalette::Text);
    // 深色背景反白、浅色背景用黑：页面背景是用户选的，元素颜色仍是固定值（对侧同）。
    // 渐变按两色平均亮度判（`HmiBackgroundIsDark` 与画布同一口径）。
    return ladderapp::HmiBackgroundIsDark(m_page.background, m_page.background2)
               ? QColor(255, 255, 255)
               : QColor(0, 0, 0);
}

void HmiCanvas::paintEvent(QPaintEvent* event)
{
    const QRect pageRect(0, 0, m_page.width, m_page.height);
    QRect dirty = pageRect;
    if (event != nullptr) {
        const QRect wDirty = event->rect();
        if (std::abs(m_zoom - 1.0) < 1e-6) {
            dirty = wDirty;
        } else {
            dirty = QRect(int(std::floor(wDirty.left() / m_zoom)) - 2,
                          int(std::floor(wDirty.top() / m_zoom)) - 2,
                          int(std::ceil(wDirty.width() / m_zoom)) + 4,
                          int(std::ceil(wDirty.height() / m_zoom)) + 4);
        }
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (std::abs(m_zoom - 1.0) >= 1e-6) p.scale(m_zoom, m_zoom);
    p.fillRect(pageRect, palette().color(QPalette::Base));
    const bool customBg = !m_page.background.empty() || !m_page.background2.empty();
    const QString bg1 = QString::fromStdString(m_page.background);
    const QString bg2 = QString::fromStdString(m_page.background2);
    if (m_page.gradient != 0 && !bg2.isEmpty()) {
        // 第一色为空时用主题底色，第二色由用户给：渐变两端都得有颜色才画得出。
        QColor from = bg1.isEmpty() ? palette().color(QPalette::Base) : QColor(bg1);
        if (!from.isValid()) from = palette().color(QPalette::Base);
        const QColor to(bg2);
        if (to.isValid()) {
            QLinearGradient g;
            switch (m_page.gradient) {
                case 2:  g = QLinearGradient(0, 0, 0, m_page.height); break;      // 垂直
                case 3:  g = QLinearGradient(0, 0, m_page.width, m_page.height); break;  // 对角
                default: g = QLinearGradient(0, 0, m_page.width, 0); break;      // 水平
            }
            g.setColorAt(0.0, from);
            g.setColorAt(1.0, to);
            p.fillRect(pageRect, g);
        }
    } else if (!bg1.isEmpty()) {
        const QColor bg(bg1);
        if (bg.isValid()) p.fillRect(pageRect, bg);
    }
    // 背景图在底色/渐变之上、网格之下：网格是编辑参考线，被图盖住就白做了。
    if (!m_page.backgroundImage.empty()) {
        const QPixmap pm = PixmapFor(m_page.backgroundImage);
        if (!pm.isNull()) {
            const QRect box(0, 0, m_page.width, m_page.height);
            if (m_page.backgroundImageMode == int(ladderapp::HmiImageMode::Tile)) {
                p.save();
                p.setClipRect(box);
                for (int y = box.top(); y <= box.bottom(); y += pm.height())
                    for (int x = box.left(); x <= box.right(); x += pm.width())
                        p.drawPixmap(x, y, pm);
                p.restore();
            } else {
                const QRect target = HmiImageTargetRect(box, pm.size(),
                                                       m_page.backgroundImageMode);
                if (!target.isEmpty()) p.drawPixmap(target, pm);
            }
        }
    }
    const QColor ink = InkColor();

    // Grid: a light guide for dragging; not part of the saved page.
    if (m_page.showGrid) {
        const QRect gridBounds = dirty.intersected(QRect(0, 0, m_page.width, m_page.height));
        if (!gridBounds.isEmpty()) {
            QColor gridColor = palette().color(QPalette::Midlight);
            if (customBg) {
                gridColor = ink;
                gridColor.setAlpha(50);
            }
            QPen grid(gridColor);
            grid.setWidth(1);
            p.setPen(grid);
            const int step = std::clamp(m_page.gridSize, 2, 100);
            const int x0 = (gridBounds.left() / step) * step;
            const int x1 = std::min(m_page.width - 1, gridBounds.right());
            const int y0 = (gridBounds.top() / step) * step;
            const int y1 = std::min(m_page.height - 1, gridBounds.bottom());
            for (int x = x0; x <= x1; x += step)
                p.drawLine(x, gridBounds.top(), x, gridBounds.bottom());
            for (int y = y0; y <= y1; y += step)
                p.drawLine(gridBounds.left(), y, gridBounds.right(), y);
        }
    }

    for (int drawIndex = 0; drawIndex < static_cast<int>(m_drawOrder.size()); ++drawIndex) {
        const int i = m_drawOrder[std::size_t(drawIndex)];
        const HmiElement& e = m_page.elements[std::size_t(i)];
        if (IsElementHiddenLive(e)) continue;
        const int effColor = EffectiveColorIndex(e);
        const bool colorOverridden = (!m_editing && !e.colorVar.empty() && effColor != e.color);
        QRect r = ElementRect(e);
        if (m_multiDrag && m_multiSelected.contains(i))
            r.translate(m_multiDragDelta);
        else if (i == m_dragIndex && !m_dragRect.isNull())
            r = m_dragRect;
        // 与本次脏区不相交的元素直接跳过（留 8px 边距覆盖选中手柄与描边）
        if (!r.adjusted(-8, -8, 8, 8).intersects(dirty)) continue;
        const QString var = QString::fromStdString(e.var);
        const bool known = !var.isEmpty() && !m_missing.contains(var);
        const double value = m_values.value(var, 0.0);
        const bool on = value > 0.5;

        // 旋转只对普通元素生效：报警表/横幅是逐格排版的，转 90° 只会让人看不懂。
        // 包围盒不交换 w/h（矩形仍是元素框），所以命中与边界校验都不受影响。
        // 局部坐标系要以"转过去以后的可见区域"为准：90/270 时把局部矩形宽高交换
        // （文字沿框的竖直方向排、行高方向用框的宽度），否则长边会顶到框外被裁掉。
        const bool rotated = e.rotation != 0 && !IsAlarmHmiElement(e.type);
        p.save();
        if (IsElementBlinkingOff(e)) p.setOpacity(0.22);
        else if (IsElementDisabledLive(e)) p.setOpacity(0.45);
        if (e.fontSize > 0 || e.fontBold) {
            QFont ef = p.font();
            if (e.fontSize > 0) ef.setPointSize(std::clamp(e.fontSize, 8, 48));
            if (e.fontBold) ef.setBold(true);
            p.setFont(ef);
        }
        const auto hAlignFor = [&e](Qt::Alignment fallback) -> Qt::Alignment {
            switch (e.textAlign) {
                case 1: return Qt::AlignLeft;
                case 2: return Qt::AlignHCenter;
                case 3: return Qt::AlignRight;
                default: return fallback;
            }
        };
        const QColor customFg = e.fgColor.empty() ? QColor() : QColor(QString::fromStdString(e.fgColor));
        const QColor customBg = e.bgColor.empty() ? QColor() : QColor(QString::fromStdString(e.bgColor));
        const QColor elemInk = customFg.isValid() ? customFg : ink;
        if (rotated) {
            const int rw = r.width();
            const int rh = r.height();
            p.translate(r.center());
            p.rotate(e.rotation);
            if (e.rotation == 90 || e.rotation == 270)
                r = QRect(-rh / 2, -rw / 2, rh, rw);
            else
                r = QRect(-rw / 2, -rh / 2, rw, rh);
        }

        switch (e.type) {
            case HmiElementType::Label: {
                if (customBg.isValid()) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(customBg);
                    p.drawRoundedRect(r, 4, 4);
                }
                p.setPen(colorOverridden ? PaletteColor(effColor) : elemInk);
                p.drawText(r, hAlignFor(Qt::AlignLeft) | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(QString::fromStdString(e.text),
                                                      Qt::ElideRight, r.width()));
                break;
            }
            case HmiElementType::Lamp: {
                const QColor onColor = PaletteColor(effColor);
                const int d = std::min(r.width(), r.height());
                const QRect circle(r.center().x() - d / 2, r.center().y() - d / 2, d, d);
                // 外圈金属感微描边 + 径向光泽渐变（亮态通透、灭态沉稳）
                QRadialGradient grad(circle.center() - QPointF(d * 0.18, d * 0.18), d * 0.65);
                if (known && on) {
                    grad.setColorAt(0.0, onColor.lighter(155));
                    grad.setColorAt(0.65, onColor);
                    grad.setColorAt(1.0, onColor.darker(145));
                    p.setPen(QPen(onColor.darker(175), 1.8));
                } else {
                    grad.setColorAt(0.0, QColor(0x58, 0x60, 0x6E));
                    grad.setColorAt(0.7, QColor(0x38, 0x3E, 0x48));
                    grad.setColorAt(1.0, QColor(0x28, 0x2C, 0x34));
                    p.setPen(QPen(QColor(0x6E, 0x76, 0x81), 1.5));
                }
                p.setBrush(grad);
                p.drawEllipse(circle);
                break;
            }
            case HmiElementType::Button: {
                const QColor c = (!colorOverridden && customBg.isValid()) ? customBg : PaletteColor(effColor);
                // 按下态：两段按钮按下时框内缩 1 px、底色压暗（文字位置不变，避免抖动）。
                const bool pressed = (i == m_pressed);
                const bool activeState = pressed || (e.buttonToggle && known && on);
                const QRect br = pressed ? r.adjusted(1, 1, -1, -1) : r;
                const std::string& btnImgName =
                    (activeState && !e.imagePressed.empty()) ? e.imagePressed : e.image;
                const QPixmap btnPm = btnImgName.empty() ? QPixmap() : PixmapFor(btnImgName);
                if (!btnPm.isNull()) {
                    p.save();
                    p.setClipRect(br);
                    const QRect target = HmiImageTargetRect(br, btnPm.size(), int(ladderapp::HmiImageMode::Fit));
                    if (!target.isEmpty()) p.drawPixmap(target, btnPm);
                    p.restore();
                    p.setPen(QPen(c.darker(pressed ? 200 : 155), 1.2));
                    p.setBrush(Qt::NoBrush);
                    p.drawRoundedRect(br, 6, 6);
                } else {
                    QLinearGradient bg(br.topLeft(), br.bottomLeft());
                    if (pressed) {
                        bg.setColorAt(0.0, c.darker(135));
                        bg.setColorAt(1.0, c.darker(115));
                    } else {
                        bg.setColorAt(0.0, c.lighter(115));
                        bg.setColorAt(1.0, c.darker(110));
                    }
                    p.setPen(QPen(c.darker(pressed ? 200 : 155), 1.5));
                    p.setBrush(bg);
                    p.drawRoundedRect(br, 6, 6);
                }
                p.setPen(customFg.isValid() ? customFg : Qt::white);
                const QString caption = QString::fromStdString(e.text).isEmpty()
                                            ? var
                                            : QString::fromStdString(e.text);
                p.drawText(r.adjusted(5, 0, -5, 0), hAlignFor(Qt::AlignHCenter) | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(caption, Qt::ElideRight, r.width() - 10));
                // 编辑期给跳转按钮加个角标：不然它和普通按钮长得一模一样，
                // 想找"谁能回主页"只能一个个点属性面板。
                if (m_editing && !e.page.empty()) {
                    QFont f = font();
                    f.setPointSizeF(std::max(6.0, font().pointSizeF() - 2));
                    p.setFont(f);
                    p.setPen(Qt::white);
                    p.drawText(r.adjusted(0, 2, -4, 0), Qt::AlignRight | Qt::AlignTop,
                               QStringLiteral("▸"));
                    p.setFont(font());
                }
                break;
            }
            case HmiElementType::Numeric: {
                p.setPen(QPen(palette().color(QPalette::Mid), 1.2));
                p.setBrush(customBg.isValid() ? customBg : palette().color(QPalette::AlternateBase));
                p.drawRoundedRect(r, 5, 5);
                p.setPen(elemInk);
                QString text = known ? FormatHmiValue(value, e.format) : QStringLiteral("—");
                if (!e.text.empty()) text += QString::fromStdString(e.text);
                p.drawText(r.adjusted(8, 0, -8, 0), hAlignFor(Qt::AlignLeft) | Qt::AlignVCenter, text);
                break;
            }
            case HmiElementType::Bar: {
                p.setPen(QPen(palette().color(QPalette::Mid), 1.2));
                p.setBrush(customBg.isValid() ? customBg : palette().color(QPalette::AlternateBase));
                p.drawRoundedRect(r, 4, 4);
                double ratio = 0.0;
                if (known && e.max > e.min)
                    ratio = (value - e.min) / (e.max - e.min);
                ratio = std::clamp(ratio, 0.0, 1.0);
                QRect fill = r.adjusted(2, 2, -2, -2);
                fill.setWidth(static_cast<int>(fill.width() * ratio));
                p.setPen(Qt::NoPen);
                p.setBrush(PaletteColor(effColor));
                if (fill.width() > 0) p.drawRoundedRect(fill, 3, 3);
                p.setPen(elemInk);
                p.drawText(r.adjusted(6, 0, -6, 0), hAlignFor(Qt::AlignLeft) | Qt::AlignVCenter,
                           known ? FormatHmiValue(value, e.format) : QStringLiteral("—"));
                break;
            }
            case HmiElementType::AlarmTable:
                DrawAlarmTable(p, e, r, i);
                break;
            case HmiElementType::AlarmBanner:
                DrawAlarmBanner(p, e, r);
                break;
            case HmiElementType::Image:
                DrawImage(p, e, r);
                break;
            case HmiElementType::Trend:
                DrawTrend(p, e, r);
                break;
            case HmiElementType::Input: {
                const QColor border = m_editing ? palette().color(QPalette::Mid)
                                                : palette().color(QPalette::Highlight);
                p.setPen(QPen(border, 1.4));
                p.setBrush(customBg.isValid() ? customBg : palette().color(QPalette::Base));
                p.drawRoundedRect(r, 5, 5);
                p.setPen(customFg.isValid() ? customFg : palette().color(QPalette::Text));
                QString text = known ? FormatHmiValue(value, e.format) : QStringLiteral("—");
                if (!e.text.empty()) text += QStringLiteral(" ") + QString::fromStdString(e.text);
                p.drawText(r.adjusted(8, 0, -24, 0), hAlignFor(Qt::AlignLeft) | Qt::AlignVCenter, text);
                p.setPen(palette().color(QPalette::PlaceholderText));
                p.drawText(r.adjusted(0, 0, -6, 0), Qt::AlignRight | Qt::AlignVCenter,
                           QStringLiteral("✎"));
                break;
            }
            case HmiElementType::Slider: {
                const bool dragging = (!m_editing && m_sliderDrag == i);
                const bool hasVal = dragging || known;
                const double curVal = dragging ? m_sliderDragVal : value;
                double ratio = 0.0;
                if (hasVal && e.max > e.min)
                    ratio = std::clamp((curVal - e.min) / (e.max - e.min), 0.0, 1.0);
                const QColor accent = PaletteColor(effColor);
                const int padX = 10;
                const int trackW = std::max(8, r.width() - padX * 2);
                const int trackY = r.top() + std::max(18, r.height() * 2 / 3);
                const QRect track(r.left() + padX, trackY - 3, trackW, 6);
                p.setPen(Qt::NoPen);
                p.setBrush(palette().color(QPalette::Mid));
                p.drawRoundedRect(track, 3, 3);
                const int fillW = static_cast<int>(trackW * ratio);
                if (fillW > 0) {
                    p.setBrush(accent);
                    p.drawRoundedRect(QRect(track.left(), track.top(), fillW, track.height()), 3, 3);
                }
                const int thumbX = track.left() + fillW;
                p.setPen(QPen(accent, 2.0));
                p.setBrush(palette().color(QPalette::Base));
                p.drawEllipse(QPoint(thumbX, trackY), 7, 7);
                p.setPen(elemInk);
                QString label = e.text.empty() ? QString() : QString::fromStdString(e.text) + QStringLiteral(": ");
                label += hasVal ? FormatHmiValue(curVal, e.format) : QStringLiteral("—");
                p.drawText(QRect(r.left() + 6, r.top() + 2, r.width() - 12, std::max(14, trackY - r.top() - 6)),
                           Qt::AlignLeft | Qt::AlignVCenter, label);
                break;
            }
            case HmiElementType::Switch: {
                const int trackH = std::clamp(r.height() - 8, 16, 26);
                const int trackW = std::min(r.width() - 4, trackH * 2);
                const QRect track(r.left() + 2, r.center().y() - trackH / 2, trackW, trackH);
                const QColor fill = (known && on) ? PaletteColor(effColor)
                                                  : QColor(0x6E, 0x76, 0x81);
                p.setPen(QPen(fill.darker(130), 1.2));
                p.setBrush(fill);
                p.drawRoundedRect(track, trackH / 2.0, trackH / 2.0);
                const int knobD = std::max(8, trackH - 4);
                const int knobX = (known && on) ? (track.right() - knobD - 2) : (track.left() + 2);
                p.setPen(Qt::NoPen);
                p.setBrush(Qt::white);
                p.drawEllipse(QRect(knobX, track.top() + 2, knobD, knobD));
                if (!e.text.empty() && r.width() > trackW + 16) {
                    p.setPen(ink);
                    p.drawText(QRect(track.right() + 8, r.top(), r.width() - trackW - 10, r.height()),
                               Qt::AlignLeft | Qt::AlignVCenter,
                               p.fontMetrics().elidedText(QString::fromStdString(e.text),
                                                          Qt::ElideRight,
                                                          std::max(1, r.width() - trackW - 10)));
                }
                break;
            }
            case HmiElementType::Combo: {
                const QColor border = m_editing ? palette().color(QPalette::Mid)
                                                : palette().color(QPalette::Highlight);
                p.setPen(QPen(border, 1.3));
                p.setBrush(palette().color(QPalette::Base));
                p.drawRoundedRect(r, 5, 5);
                const auto opts = ParseComboOptions(e.text);
                QString shown = QStringLiteral("—");
                if (known) {
                    const long long iv = std::llround(value);
                    shown = QString::number(iv);
                    for (const auto& o : opts) {
                        if (o.value == iv) {
                            shown = o.label;
                            break;
                        }
                    }
                } else if (m_editing && !opts.empty()) {
                    shown = opts.front().label;
                }
                p.setPen(palette().color(QPalette::Text));
                p.drawText(r.adjusted(8, 0, -22, 0), hAlignFor(Qt::AlignLeft) | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(shown, Qt::ElideRight,
                                                      std::max(1, r.width() - 30)));
                p.setPen(palette().color(QPalette::PlaceholderText));
                p.drawText(r.adjusted(0, 0, -6, 0), Qt::AlignRight | Qt::AlignVCenter,
                           QStringLiteral("▾"));
                break;
            }
            case HmiElementType::GroupBox: {
                const QString title = QString::fromStdString(e.text);
                const int topOff = title.isEmpty() ? 2 : 9;
                const QRect frame(r.left() + 1, r.top() + topOff,
                                  std::max(4, r.width() - 2), std::max(4, r.height() - topOff - 1));
                p.setPen(QPen(palette().color(QPalette::Mid), 1.4));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(frame, 6, 6);
                if (!title.isEmpty()) {
                    QFont bf = font();
                    bf.setBold(true);
                    p.setFont(bf);
                    const QFontMetrics bfm(bf);
                    const int tw = std::min(r.width() - 24, bfm.horizontalAdvance(title) + 8);
                    const QRect titleRect(r.left() + 10, r.top(), std::max(10, tw), 18);
                    QColor bg = m_page.background.empty()
                                    ? palette().color(QPalette::Base)
                                    : QColor(QString::fromStdString(m_page.background));
                    if (!bg.isValid()) bg = palette().color(QPalette::Base);
                    p.fillRect(titleRect, bg);
                    p.setPen(ink);
                    p.drawText(titleRect.adjusted(4, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter,
                               bfm.elidedText(title, Qt::ElideRight, std::max(1, tw - 8)));
                    p.setFont(font());
                }
                break;
            }
            case HmiElementType::Gauge: {
                double ratio = 0.0;
                if (known && e.max > e.min)
                    ratio = std::clamp((value - e.min) / (e.max - e.min), 0.0, 1.0);
                const QColor accent = PaletteColor(effColor);
                const int side = std::max(36, std::min(r.width(), r.height()) - 12);
                const QRect arcRect(r.center().x() - side / 2, r.center().y() - side / 2,
                                    side, side);
                const int penW = std::clamp(side / 12, 4, 12);
                const QRectF drawArcRect = QRectF(arcRect).adjusted(penW / 2.0, penW / 2.0,
                                                                    -penW / 2.0, -penW / 2.0);
                QPen trackPen(palette().color(QPalette::Mid), penW, Qt::SolidLine, Qt::RoundCap);
                p.setPen(trackPen);
                p.setBrush(Qt::NoBrush);
                p.drawArc(drawArcRect, 225 * 16, -270 * 16);
                if (ratio > 0.001) {
                    QPen valPen(accent, penW, Qt::SolidLine, Qt::RoundCap);
                    p.setPen(valPen);
                    p.drawArc(drawArcRect, 225 * 16,
                              -static_cast<int>(std::lround(270.0 * ratio * 16.0)));
                }
                // 5 条主刻度线（0% / 25% / 50% / 75% / 100%）
                const QPointF ctr = drawArcRect.center();
                const double radOuter = drawArcRect.width() * 0.5 - penW * 0.65;
                const double radInner = std::max(4.0, radOuter - std::clamp(side * 0.08, 4.0, 9.0));
                constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
                p.setPen(QPen(palette().color(QPalette::Dark), 1.4));
                for (int t = 0; t <= 4; ++t) {
                    const double deg = 225.0 - 270.0 * (t / 4.0);
                    const double a = deg * kDegToRad;
                    p.drawLine(QPointF(ctr.x() + radInner * std::cos(a),
                                       ctr.y() - radInner * std::sin(a)),
                               QPointF(ctr.x() + radOuter * std::cos(a),
                                       ctr.y() - radOuter * std::sin(a)));
                }
                // 指针与中心轴帽
                const double needleDeg = 225.0 - 270.0 * ratio;
                const double needleRad = needleDeg * kDegToRad;
                const double needleLen = std::max(6.0, radInner - 3.0);
                p.setPen(QPen(accent.darker(120), 2.2, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(ctr, QPointF(ctr.x() + needleLen * std::cos(needleRad),
                                        ctr.y() - needleLen * std::sin(needleRad)));
                p.setPen(Qt::NoPen);
                p.setBrush(accent);
                p.drawEllipse(ctr, 4.0, 4.0);
                // 底部读数 + 单位/标题
                p.setPen(elemInk);
                QFont vf = font();
                vf.setBold(true);
                p.setFont(vf);
                const QString valStr = known ? FormatHmiValue(value, e.format) : QStringLiteral("—");
                const QRect valRect(r.left() + 4, static_cast<int>(ctr.y()) + 6,
                                    r.width() - 8, 18);
                p.drawText(valRect, Qt::AlignHCenter | Qt::AlignVCenter, valStr);
                p.setFont(font());
                if (!e.text.empty()) {
                    const QRect lblRect(r.left() + 4, valRect.bottom() + 1,
                                        r.width() - 8, std::max(14, r.bottom() - valRect.bottom()));
                    p.drawText(lblRect, Qt::AlignHCenter | Qt::AlignTop,
                               fontMetrics().elidedText(QString::fromStdString(e.text),
                                                        Qt::ElideRight,
                                                        std::max(1, r.width() - 8)));
                }
                break;
            }
            case HmiElementType::Rectangle: {
                const QColor stroke = (!colorOverridden && customFg.isValid()) ? customFg : PaletteColor(effColor);
                const int bw = std::clamp(e.borderWidth, 0, 12);
                const Qt::PenStyle ps = e.borderStyle == 1 ? Qt::DashLine
                                      : (e.borderStyle == 2 ? Qt::DotLine : Qt::SolidLine);
                p.setPen(bw > 0 ? QPen(stroke, bw, ps) : QPen(Qt::NoPen));
                QColor fill = customBg.isValid() ? customBg : QColor(stroke.red(), stroke.green(), stroke.blue(), 40);
                p.setBrush(fill);
                const int inset = bw / 2;
                const QRect boxRect = r.adjusted(inset, inset, -inset - 1, -inset - 1);
                const int rad = std::clamp(e.cornerRadius, 0, 40);
                if (rad > 0) p.drawRoundedRect(boxRect, rad, rad);
                else p.drawRect(boxRect);
                if (!e.text.empty()) {
                    p.setPen(elemInk);
                    p.drawText(r.adjusted(4, 2, -4, -2), hAlignFor(Qt::AlignHCenter) | Qt::AlignVCenter,
                               p.fontMetrics().elidedText(QString::fromStdString(e.text),
                                                          Qt::ElideRight, std::max(1, r.width() - 8)));
                }
                break;
            }
            case HmiElementType::Ellipse: {
                const QColor stroke = (!colorOverridden && customFg.isValid()) ? customFg : PaletteColor(effColor);
                const int bw = std::clamp(e.borderWidth, 0, 12);
                const Qt::PenStyle ps = e.borderStyle == 1 ? Qt::DashLine
                                      : (e.borderStyle == 2 ? Qt::DotLine : Qt::SolidLine);
                p.setPen(bw > 0 ? QPen(stroke, bw, ps) : QPen(Qt::NoPen));
                QColor fill = customBg.isValid() ? customBg : QColor(stroke.red(), stroke.green(), stroke.blue(), 40);
                p.setBrush(fill);
                const int inset = bw / 2;
                p.drawEllipse(r.adjusted(inset, inset, -inset - 1, -inset - 1));
                if (!e.text.empty()) {
                    p.setPen(elemInk);
                    p.drawText(r.adjusted(4, 2, -4, -2), hAlignFor(Qt::AlignHCenter) | Qt::AlignVCenter,
                               p.fontMetrics().elidedText(QString::fromStdString(e.text),
                                                          Qt::ElideRight, std::max(1, r.width() - 8)));
                }
                break;
            }
            case HmiElementType::Line: {
                const QColor stroke = (!colorOverridden && customFg.isValid()) ? customFg : PaletteColor(effColor);
                const int bw = std::clamp(e.borderWidth, 1, 12);
                const Qt::PenStyle ps = e.borderStyle == 1 ? Qt::DashLine
                                      : (e.borderStyle == 2 ? Qt::DotLine : Qt::SolidLine);
                p.setPen(QPen(stroke, bw, ps, Qt::RoundCap));
                p.drawLine(r.left() + 2, r.center().y(), r.right() - 2, r.center().y());
                break;
            }
        }
        p.restore();
        if (m_editing && e.locked) {
            const QRect lockBase(r.right() - 12, r.top() + 5, 9, 7);
            p.setPen(QPen(QColor(0x6E, 0x76, 0x81), 1.3));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRect(lockBase.left() + 2, lockBase.top() - 4, 5, 6), 0, 180 * 16);
            p.setBrush(QColor(0x6E, 0x76, 0x81));
            p.drawRoundedRect(lockBase, 1.5, 1.5);
        }
    }

    // 拖拽智能对齐参考线（青蓝色虚线贯穿画面，松手自动清除）
    if (m_editing && m_dragIndex >= 0 && (m_guideX >= 0 || m_guideY >= 0)) {
        QPen guidePen(QColor(0x06, 0xB6, 0xD4), 1.0, Qt::DashLine);
        p.setPen(guidePen);
        if (m_guideX >= 0) p.drawLine(m_guideX, 0, m_guideX, m_page.height);
        if (m_guideY >= 0) p.drawLine(0, m_guideY, m_page.width, m_guideY);
    }

    // 多选辅助外框（除主选中元素外的其余选中元素）
    if (m_editing && m_multiSelected.size() > 1) {
        const QColor accent = palette().color(QPalette::Highlight);
        QPen multiPen(accent, 1.5, Qt::DotLine);
        p.setPen(multiPen);
        p.setBrush(Qt::NoBrush);
        for (int idx : m_multiSelected) {
            if (idx == m_selected || idx < 0 || idx >= static_cast<int>(m_page.elements.size()))
                continue;
            QRect mr = ElementRect(m_page.elements[std::size_t(idx)]).adjusted(-2, -2, 2, 2);
            if (m_multiDrag) mr.translate(m_multiDragDelta);
            p.drawRect(mr);
        }
    }

    // 选中框 + 八向缩放手柄画在所有元素之上
    if (m_editing && m_selected >= 0 &&
        m_selected < static_cast<int>(m_page.elements.size())) {
        const bool isLocked = m_page.elements[std::size_t(m_selected)].locked;
        QRect r = ElementRect(m_page.elements[std::size_t(m_selected)]);
        if (m_multiDrag && m_multiSelected.contains(m_selected))
            r.translate(m_multiDragDelta);
        else if (m_selected == m_dragIndex && !m_dragRect.isNull())
            r = m_dragRect;
        const QRect outer = r.adjusted(-2, -2, 2, 2);
        const QColor accent = isLocked ? QColor(0x9E, 0x9E, 0x9E)
                                       : palette().color(QPalette::Highlight);
        QPen sel(accent, 1.5, Qt::DashLine);
        p.setPen(sel);
        p.setBrush(Qt::NoBrush);
        p.drawRect(outer);

        if (!isLocked) {
            const int cx = outer.center().x();
            const int cy = outer.center().y();
            const QPoint handles[8] = {
                outer.topLeft(),     QPoint(cx, outer.top()),    outer.topRight(),
                QPoint(outer.right(), cy),                       outer.bottomRight(),
                QPoint(cx, outer.bottom()), outer.bottomLeft(),  QPoint(outer.left(), cy),
            };
            p.setPen(QPen(accent, 1.4));
            p.setBrush(Qt::white);
            for (const QPoint& pt : handles)
                p.drawRect(QRect(pt.x() - 3, pt.y() - 3, 7, 7));
        }
    }

    // 空白区域拖拽框选（橡皮筋选框）
    if (m_editing && m_marqueeActive && !m_marqueeRect.isNull()) {
        const QColor accent = palette().color(QPalette::Highlight);
        QColor fill = accent;
        fill.setAlpha(45);
        p.setPen(QPen(accent, 1.0, Qt::DashLine));
        p.setBrush(fill);
        p.drawRect(m_marqueeRect);
    }
}

void HmiCanvas::DrawTrend(QPainter& p, const HmiElement& e, const QRect& r) const
{
    const QColor ink = InkColor();
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(palette().color(QPalette::Base));
    p.drawRect(r);

    // 标题行（`text` 当标题；空则不占高度）。
    const int titleH = e.text.empty() ? 0 : 18;
    if (titleH > 0) {
        p.setPen(ink);
        p.drawText(r.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignTop,
                   fontMetrics().elidedText(QString::fromStdString(e.text), Qt::ElideRight,
                                            std::max(1, r.width() - 12)));
    }
    // 绘图区留出左侧 6 px 与底部 2 px；量程标签直接压在左上/左下角（窄元素也放得下）。
    const QRect plot = r.adjusted(6, 4 + titleH, -6, -4);
    if (plot.width() < 8 || plot.height() < 8) return;

    // 三条参考线：上限 / 中值 / 下限（浅色，不抢曲线）。
    QColor guide = ink;
    guide.setAlpha(60);
    p.setPen(QPen(guide, 1, Qt::DotLine));
    for (int i = 0; i <= 2; ++i) {
        const int y = plot.top() + plot.height() * i / 2;
        p.drawLine(plot.left(), y, plot.right(), y);
    }

    const double now = double(QDateTime::currentMSecsSinceEpoch());
    int elemIdx = -1;
    for (int k = 0; k < static_cast<int>(m_page.elements.size()); ++k) {
        if (&m_page.elements[std::size_t(k)] == &e) { elemIdx = k; break; }
    }
    const double zoomFactor = elemIdx >= 0 ? m_trendZoom.value(elemIdx, 1.0) : 1.0;
    const int effWindow = std::clamp(int(std::lround(e.trendWindow * zoomFactor)), 2, 14400);

    QStringList curveVars;
    const QString mainVar = QString::fromStdString(e.var).trimmed();
    if (!mainVar.isEmpty()) curveVars << mainVar;
    for (const std::string& tv : e.trendVars) {
        const QString s = QString::fromStdString(tv).trimmed();
        if (!s.isEmpty() && !curveVars.contains(s)) curveVars << s;
    }
    const QColor extraPalette[5] = {
        PaletteColor(e.color), QColor(0x38, 0xBD, 0xF8), QColor(0xF5, 0x9E, 0x0B),
        QColor(0xA8, 0x55, 0xF7), QColor(0xEC, 0x48, 0x99)
    };
    for (int ci = 0; ci < curveVars.size(); ++ci) {
        const QColor penColor = extraPalette[ci % 5];
        const QVector<QPointF> samples = m_trend.value(curveVars[ci]);
        const QPolygonF poly = HmiTrendPolyline(samples, qint64(now), effWindow, e.min, e.max, plot);
        if (poly.size() >= 2) {
            p.setPen(QPen(penColor, 2));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(poly);
            p.setPen(Qt::NoPen);
            p.setBrush(penColor);
            p.drawEllipse(poly.constLast(), 2.5, 2.5);
        }
    }

    QString cursorReadout;
    if (!m_editing && plot.contains(m_trendHoverPos)) {
        const int cx = m_trendHoverPos.x();
        p.setPen(QPen(ink, 1, Qt::DashLine));
        p.drawLine(cx, plot.top(), cx, plot.bottom());
        const double ratioX = std::clamp(double(cx - plot.left()) / double(std::max(1, plot.width())), 0.0, 1.0);
        const qint64 targetMs = qint64(now) - qint64((1.0 - ratioX) * effWindow * 1000.0);
        QStringList parts;
        parts << QStringLiteral("-%1s").arg(QString::number((1.0 - ratioX) * effWindow, 'f', 1));
        for (int ci = 0; ci < curveVars.size() && ci < 3; ++ci) {
            const QVector<QPointF> samples = m_trend.value(curveVars[ci]);
            if (samples.isEmpty()) continue;
            double bestVal = samples.constLast().y();
            double bestDiff = 1e18;
            for (const QPointF& pt : samples) {
                const double d = std::abs(pt.x() - double(targetMs));
                if (d < bestDiff) { bestDiff = d; bestVal = pt.y(); }
            }
            parts << QStringLiteral("%1=%2").arg(curveVars[ci], NumberText(bestVal));
        }
        cursorReadout = parts.join(QStringLiteral(" "));
    }

    QFont small = font();
    small.setPointSizeF(std::max(6.0, font().pointSizeF() - 1.5));
    p.setFont(small);
    const QFontMetrics fm(small);
    const auto tag = [&](const QRect& anchor, const QString& text, Qt::Alignment al) {
        const QRect need = fm.boundingRect(anchor, al, text);
        QColor bg = ink.lightnessF() > 0.5 ? QColor(0, 0, 0) : QColor(255, 255, 255);
        bg.setAlpha(190);
        p.fillRect(need.adjusted(-2, 0, 2, 0), bg);
        p.setPen(ink);
        p.drawText(anchor, al, text);
    };
    tag(plot.adjusted(0, 0, 0, 0), NumberText(e.max), Qt::AlignLeft | Qt::AlignTop);
    tag(plot, NumberText(e.min), Qt::AlignLeft | Qt::AlignBottom);
    if (!cursorReadout.isEmpty()) {
        tag(plot, cursorReadout, Qt::AlignRight | Qt::AlignBottom);
    } else if (std::abs(zoomFactor - 1.0) > 0.05) {
        tag(plot, QStringLiteral("%1s").arg(effWindow), Qt::AlignRight | Qt::AlignBottom);
    }
    if (!curveVars.isEmpty()) {
        QStringList curVals;
        for (int ci = 0; ci < curveVars.size() && ci < 4; ++ci) {
            const QString& cv = curveVars[ci];
            const bool known = !m_missing.contains(cv) && m_values.contains(cv);
            if (curveVars.size() == 1)
                curVals << (known ? NumberText(m_values.value(cv)) : QStringLiteral("—"));
            else
                curVals << QStringLiteral("%1:%2").arg(cv, known ? NumberText(m_values.value(cv)) : QStringLiteral("—"));
        }
        tag(plot, curVals.join(QStringLiteral(" | ")), Qt::AlignRight | Qt::AlignTop);
    }
}

void HmiCanvas::DrawAlarmTable(QPainter& p, const HmiElement& e, const QRect& r,
                              int index) const
{
    using ladderapp::HmiAlarmColumnType;
    const bool customBg = !m_page.background.empty() || !m_page.background2.empty();
    const QColor ink = InkColor();
    // 自选背景时表格的分隔/斑马纹用文字色的半透明（主题灰在深底上看不见）。
    const QColor mid = customBg ? QColor(ink.red(), ink.green(), ink.blue(), 150)
                                : palette().color(QPalette::Mid);
    const QColor alt = customBg ? QColor(ink.red(), ink.green(), ink.blue(), 24)
                                : palette().color(QPalette::AlternateBase);
    const QColor disabled = customBg
                                ? QColor(ink.red(), ink.green(), ink.blue(), 130)
                                : palette().color(QPalette::Disabled, QPalette::Text);
    const bool history = e.alarmHistory;
    std::vector<HmiAlarmItem> rows =
        history ? HmiVisibleEvents(m_events, e) : HmiVisibleAlarms(m_liveAlarms, e);
    // 对侧"当前排序列 / 排序方向"是两个运行期变量（整数值 = 列类型编号，BOOL = 方向）：
    // 变量没配或读不到就不排序，保持 GetAlarms 的优先级序，不猜方向。
    bool hasActiveSort = false;
    HmiAlarmColumnType activeSortCol = HmiAlarmColumnType::State;
    bool activeSortAsc = true;
    {
        HmiAlarmColumnType sortColumn = HmiAlarmColumnType::State;
        bool ascending = true;
        if (ResolveAlarmSort(e, m_values, m_missing, sortColumn, ascending)) {
            rows = SortAlarmRows(std::move(rows), sortColumn, ascending, history);
            hasActiveSort = true;
            activeSortCol = sortColumn;
            activeSortAsc = ascending;
        } else if (m_alarmClickSort.contains(index)) {
            const auto clickSort = m_alarmClickSort.value(index);
            rows = SortAlarmRows(std::move(rows), clickSort.first, clickSort.second, history);
            hasActiveSort = true;
            activeSortCol = clickSort.first;
            activeSortAsc = clickSort.second;
        }
    }
    const std::vector<ladderapp::HmiAlarmColumn> columns = EffectiveAlarmColumns(e);
    const int cols = static_cast<int>(columns.size());

    const AlarmTableMetrics m =
        AlarmTableLayoutOf(e, r.width(), r.height(), static_cast<int>(rows.size()));
    QString title = QString::fromStdString(e.text);
    if (title.isEmpty()) title = tr("报警");
    p.setPen(ink);
    p.drawText(QRect(r.x() + 6, r.y() + 2, std::max(1, r.width() - 12), m.titleH - 2),
               Qt::AlignLeft | Qt::AlignVCenter,
               fontMetrics().elidedText(title, Qt::ElideRight, std::max(1, r.width() - 12)));
    p.setPen(QPen(mid, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);

    // 列区的横向起点：行表头（行号列）在最左，列标题与数据行都从它右边开始；
    // 滚动条在最右，占 bodyW 之外的宽度。
    const int bodyX = r.x() + 1 + m.rowHeaderW;
    const std::vector<int> colW = AlarmColumnWidths(columns, history, m.bodyW);
    const int headerTop = r.y() + m.titleH;
    if (m.headerH > 0)
        p.fillRect(QRect(bodyX, headerTop, m.bodyW, m.headerH), alt);
    const auto cellRect = [&](int col, int top, int height) {
        int x = bodyX;
        for (int c = 0; c < col; ++c) x += colW[std::size_t(c)];
        return QRect(x, top, colW[std::size_t(col)], height);
    };
    if (m.headerH > 0) {
        for (int c = 0; c < cols; ++c) {
            QRect cell = cellRect(c, headerTop, m.headerH);
            p.setPen(ink);
            QString hdr = AlarmColumnHeader(columns[std::size_t(c)]);
            if (hasActiveSort && columns[std::size_t(c)].type == activeSortCol) {
                hdr += activeSortAsc ? QStringLiteral(" ▲") : QStringLiteral(" ▼");
            }
            p.drawText(cell.adjusted(4, 0, -4, 0),
                       AlarmColumnAlignment(columns[std::size_t(c)]),
                       fontMetrics().elidedText(hdr,
                                                Qt::ElideRight, std::max(1, cell.width() - 8)));
        }
        // 行表头的那一格就是列标题行的空白处（对侧行号从数据行开始数）。
        p.setPen(QPen(mid, 1));
        p.drawLine(r.x() + 1, headerTop + m.headerH, r.right() - 1, headerTop + m.headerH);
    }
    const int rowsTop = headerTop + m.headerH;

    const int maxRows = m.visibleRows;
    const int shown = std::min<int>(static_cast<int>(rows.size()), maxRows);
    if (!m_alarmsValid) {
        m_drawnRows.remove(index);
        m_drawnFirstRow.remove(index);
        p.setPen(disabled);
        p.drawText(QRect(bodyX + 4, rowsTop, std::max(1, m.bodyW - 8),
                         std::max(1, r.bottom() - rowsTop - 2)),
                   Qt::AlignCenter | Qt::TextWordWrap,
                   tr("无报警数据（在线预览未连接）"));
        return;
    }
    if (shown == 0) {
        m_drawnRows.remove(index);
        m_drawnFirstRow.remove(index);
        p.setPen(disabled);
        p.drawText(QRect(bodyX + 4, rowsTop, std::max(1, m.bodyW - 8),
                         std::max(1, r.bottom() - rowsTop - 2)),
                   Qt::AlignCenter,
                   history ? tr("无报警事件") : tr("无活动报警"));
        return;
    }
    // 滚动位置：只有真出现滚动条时才夹（装得下时首行恒 0，调小高度后旧位置
    // 也不该把唯一一页顶出去）。
    const int firstRow = m.maxScrollRow > 0
                             ? std::clamp(m_scroll.value(index, 0), 0, m.maxScrollRow)
                             : 0;
    m_scroll[index] = firstRow;   // 画完顺手回写，别让下一次又用旧值
    // 命中测试照这份画出来的行走（排序变量在轮询，重算可能得到另一组行）。
    m_drawnRows[index] = rows;
    m_drawnFirstRow[index] = firstRow;
    const QString selName = m_alarmSel.value(index);
    const int selRow = selName.isEmpty() ? -1 : [&] {
        for (size_t k = 0; k < rows.size(); ++k)
            if (rows[k].name == selName) return static_cast<int>(k);
        return -1;
    }();
    for (int i = 0; i < shown; ++i) {
        const HmiAlarmItem& a = rows[std::size_t(firstRow + i)];
        const int top = rowsTop + i * m.rowH;
        const QColor dispBg = a.displayBg.isEmpty() ? QColor() : QColor(a.displayBg);
        const QColor dispFg = a.displayFg.isEmpty() ? QColor() : QColor(a.displayFg);
        if (dispBg.isValid()) {
            p.fillRect(QRect(bodyX, top, m.bodyW, m.rowH), dispBg);
        } else if (i % 2 != 0) {
            p.fillRect(QRect(bodyX, top, m.bodyW, m.rowH), alt);
        }
        if (firstRow + i == selRow) {
            // 选中行：整行淡色铺底（连行号格一起），文字仍按原色画 —— 反白会把
            // 状态色（等级色）吃掉，而等级色正是操作员最先要看的东西。
            QColor sel = palette().color(QPalette::Highlight);
            sel.setAlpha(70);
            p.fillRect(QRect(r.x() + 1, top, m.rowHeaderW + m.bodyW, m.rowH), sel);
        }
        QColor stateColor = dispFg.isValid() ? dispFg : ink;
        if (!dispFg.isValid()) {
            if (history) {
                if (a.event == QLatin1String("raised") || a.event == QLatin1String("autoack"))
                    stateColor = AlarmPriorityColor(a.priority);
            } else {
                if (a.unacked) stateColor = AlarmPriorityColor(a.priority);
                if (a.shadowed) stateColor = disabled;
            }
        }
        const QFont savedFont = p.font();
        const bool customFont = a.displayBold || a.displayItalic ||
                                !a.displayFontName.isEmpty() || a.displayFontSize > 0;
        if (customFont) {
            QFont rf = savedFont;
            if (!a.displayFontName.isEmpty()) rf.setFamily(a.displayFontName);
            if (a.displayFontSize > 0) rf.setPointSize(a.displayFontSize);
            if (a.displayBold) rf.setBold(true);
            if (a.displayItalic) rf.setItalic(true);
            p.setFont(rf);
        }
        auto resolveAlarmIcon = [&](const HmiAlarmItem& item) -> QPixmap {
            if (item.displayBitmap.isEmpty()) return QPixmap();
            QPixmap pm = PixmapFor(item.displayBitmap.toStdString());
            if (pm.isNull()) pm.load(item.displayBitmap);
            if (!pm.isNull() && item.displayTransparent && !item.displayTransparentColor.isEmpty()) {
                const QColor tc(item.displayTransparentColor);
                if (tc.isValid()) pm.setMask(pm.createMaskFromColor(tc));
            }
            return pm;
        };
        const QPixmap rowIcon = resolveAlarmIcon(a);
        if (m.rowHeaderW > 0) {
            // 行号列：1 基、右对齐、淡一档（对侧行表头就是行号，点它也是选行）。
            p.setPen(disabled);
            p.drawText(QRect(r.x() + 1, top, m.rowHeaderW - 4, m.rowH),
                       Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(firstRow + i + 1));
        }
        for (int c = 0; c < cols; ++c) {
            const ladderapp::HmiAlarmColumn& col = columns[std::size_t(c)];
            QRect cell = cellRect(c, top, m.rowH);
            if (c == 0 && !rowIcon.isNull()) {
                const int iconSz = std::max(10, std::min(16, m.rowH - 4));
                const QRect ir(cell.x() + 3, top + (m.rowH - iconSz) / 2, iconSz, iconSz);
                p.drawPixmap(ir, rowIcon.scaled(iconSz, iconSz, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                cell.setLeft(ir.right() + 2);
            }
            // 字色：列上显式配了颜色就用它，否则优先类 DisplayOptions 字色，再退状态色/墨色。
            const QColor fallbackFg = dispFg.isValid() ? dispFg : (c == 0 ? stateColor : ink);
            p.setPen(col.color >= 0 ? PaletteColor(col.color) : fallbackFg);
            const QString text = AlarmCellText(a, col, history, e);
            if (e.wrapMessages && col.type == ladderapp::HmiAlarmColumnType::Message) {
                // 自动换行：在行内折行，行高不变（行高是显式属性，不按内容撑）。
                p.drawText(cell.adjusted(4, 1, -4, -1),
                           AlarmColumnAlignment(col) | Qt::TextWordWrap, text);
            } else {
                p.drawText(cell.adjusted(4, 0, -4, 0), AlarmColumnAlignment(col),
                           p.fontMetrics().elidedText(text, Qt::ElideRight,
                                                      std::max(1, cell.width() - 8)));
            }
        }
        if (customFont) p.setFont(savedFont);
    }
    // 滚动条：只在有得滚时出现（AlarmTableLayoutOf 已经算好宽度），槽 + 滑块。
    if (m.scrollBarW > 0) {
        const QRect track(r.right() - 1 - m.scrollBarW, rowsTop, m.scrollBarW,
                          std::max(1, r.bottom() - rowsTop - 1));
        p.fillRect(track, alt);
        const int total = static_cast<int>(rows.size());
        const int thumbH = std::max(12, track.height() * shown / std::max(1, total));
        const int travel = std::max(0, track.height() - thumbH);
        const int thumbTop =
            track.y() + (m.maxScrollRow > 0 ? travel * firstRow / m.maxScrollRow : 0);
        p.fillRect(QRect(track.x() + 2, thumbTop, std::max(2, track.width() - 4), thumbH),
                   mid);
    }
}

void HmiCanvas::DrawAlarmBanner(QPainter& p, const HmiElement& e, const QRect& r) const
{
    const QString prefix = QString::fromStdString(e.text);
    const bool history = e.alarmHistory;
    const HmiAlarmItem* pick =
        m_alarmsValid ? HmiPickBanner(m_liveAlarms, m_events, e) : nullptr;
    QString text;
    QColor fill(QStringLiteral("#707070"));
    if (!m_alarmsValid) {
        text = prefix + tr("无报警数据（在线预览未连接）");
    } else if (pick == nullptr) {
        text = prefix + (history ? tr("无报警事件") : tr("无活动报警"));
    } else {
        const QString state = history ? AlarmEventText(pick->event) : AlarmStateText(*pick);
        text = prefix + state + QStringLiteral(" · ") + AlarmBodyText(*pick);
        if (!pick->className.isEmpty())
            text += QStringLiteral(" [") + pick->className + QLatin1Char(']');
        fill = AlarmPriorityColor(pick->priority);
        if (!history && pick->unacked) fill = fill.darker(110);
        if (!pick->displayBg.isEmpty()) {
            const QColor customBg(pick->displayBg);
            if (customBg.isValid()) fill = customBg;
        }
    }
    p.setPen(QPen(fill.darker(160), 2));
    p.setBrush(fill);
    p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 4, 4);
    QColor textPen = Qt::white;
    const QFont savedBannerFont = p.font();
    bool customBannerFont = false;
    int textLeftPad = 10;
    if (pick != nullptr) {
        if (!pick->displayFg.isEmpty()) {
            const QColor customFg(pick->displayFg);
            if (customFg.isValid()) textPen = customFg;
        }
        customBannerFont = pick->displayBold || pick->displayItalic ||
                           !pick->displayFontName.isEmpty() || pick->displayFontSize > 0;
        if (customBannerFont) {
            QFont bf = savedBannerFont;
            if (!pick->displayFontName.isEmpty()) bf.setFamily(pick->displayFontName);
            if (pick->displayFontSize > 0) bf.setPointSize(pick->displayFontSize);
            if (pick->displayBold) bf.setBold(true);
            if (pick->displayItalic) bf.setItalic(true);
            p.setFont(bf);
        }
        if (!pick->displayBitmap.isEmpty()) {
            QPixmap pm = PixmapFor(pick->displayBitmap.toStdString());
            if (pm.isNull()) pm.load(pick->displayBitmap);
            if (!pm.isNull()) {
                if (pick->displayTransparent && !pick->displayTransparentColor.isEmpty()) {
                    const QColor tc(pick->displayTransparentColor);
                    if (tc.isValid()) pm.setMask(pm.createMaskFromColor(tc));
                }
                const int iconSz = std::max(12, std::min(20, r.height() - 8));
                const QRect ir(r.x() + 8, r.y() + (r.height() - iconSz) / 2, iconSz, iconSz);
                p.drawPixmap(ir, pm.scaled(iconSz, iconSz, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                textLeftPad = iconSz + 14;
            }
        }
    }
    p.setPen(textPen);
    p.drawText(r.adjusted(textLeftPad, 0, -10, 0), Qt::AlignLeft | Qt::AlignVCenter,
               p.fontMetrics().elidedText(text, Qt::ElideRight,
                                          std::max(1, r.width() - textLeftPad - 10)));
    if (customBannerFont) p.setFont(savedBannerFont);
}

void HmiCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus(Qt::MouseFocusReason);
    const QPoint cpos = ToCanvasPos(event->pos());
    m_guideX = -1;
    m_guideY = -1;
    // 编辑态优先命中选中元素的八向缩放手柄
    if (m_editing && m_selected >= 0 &&
        m_selected < static_cast<int>(m_page.elements.size())) {
        const ResizeHandle h = HitHandle(cpos);
        if (h != ResizeHandle::None) {
            m_resizeHandle = h;
            m_dragIndex = m_selected;
            m_resizeOriginPos = cpos;
            m_resizeOrigRect = ElementRect(m_page.elements[std::size_t(m_selected)]);
            m_dragRect = m_resizeOrigRect;
            setCursor(CursorForHandle(h));
            update();
            return;
        }
    }
    m_resizeHandle = ResizeHandle::None;
    m_marqueeActive = false;
    m_marqueeRect = QRect();
    m_multiDrag = false;
    m_multiDragMoved = false;
    m_multiDragDelta = QPoint();
    const int hit = HitTest(cpos);
    auto expandGroup = [&](int idx) {
        QSet<int> out;
        if (idx < 0 || idx >= static_cast<int>(m_page.elements.size())) return out;
        out.insert(idx);
        const std::string& gid = m_page.elements[std::size_t(idx)].groupId;
        if (!gid.empty()) {
            for (int k = 0; k < static_cast<int>(m_page.elements.size()); ++k) {
                if (m_page.elements[std::size_t(k)].groupId == gid) out.insert(k);
            }
        }
        return out;
    };
    auto anyLocked = [&](const QSet<int>& set) {
        for (int idx : set) {
            if (idx >= 0 && idx < static_cast<int>(m_page.elements.size()) &&
                m_page.elements[std::size_t(idx)].locked)
                return true;
        }
        return false;
    };
    if (m_editing && (event->modifiers() & Qt::ControlModifier) && hit >= 0) {
        const QSet<int> grp = expandGroup(hit);
        if (m_multiSelected.contains(hit)) {
            for (int idx : grp) m_multiSelected.remove(idx);
            m_selected = m_multiSelected.isEmpty() ? -1 : *m_multiSelected.constBegin();
        } else {
            for (int idx : grp) m_multiSelected.insert(idx);
            m_selected = hit;
        }
        emit elementSelected(m_selected);
        update();
        return;
    }
    if (m_editing && hit < 0) {
        m_marqueeActive = true;
        m_marqueeAdditive = (event->modifiers() & Qt::ControlModifier) != 0;
        m_marqueeOrigin = cpos;
        m_marqueeRect = QRect(m_marqueeOrigin, m_marqueeOrigin);
        if (!m_marqueeAdditive) {
            m_selected = -1;
            m_multiSelected.clear();
            emit elementSelected(-1);
        }
        update();
        return;
    }
    if (m_editing && hit >= 0 && m_multiSelected.size() > 1 && m_multiSelected.contains(hit)) {
        m_selected = hit;
        emit elementSelected(hit);
        if (!anyLocked(m_multiSelected)) {
            const HmiElement& e = m_page.elements[std::size_t(hit)];
            m_multiDrag = true;
            m_multiDragMoved = false;
            m_multiDragDelta = QPoint();
            m_dragIndex = hit;
            m_dragRect = ElementRect(e);
            m_dragOffset = cpos - m_dragRect.topLeft();
            setCursor(Qt::ClosedHandCursor);
        }
        update();
        return;
    }
    if (m_editing && hit >= 0) {
        const QSet<int> grp = expandGroup(hit);
        if (grp.size() > 1) {
            setSelectedIndices(grp, hit);
            emit elementSelected(hit);
            if (!anyLocked(grp)) {
                const HmiElement& e = m_page.elements[std::size_t(hit)];
                m_multiDrag = true;
                m_multiDragMoved = false;
                m_multiDragDelta = QPoint();
                m_dragIndex = hit;
                m_dragRect = ElementRect(e);
                m_dragOffset = cpos - m_dragRect.topLeft();
                setCursor(Qt::ClosedHandCursor);
            }
            update();
            return;
        }
    }
    m_selected = hit;
    m_multiSelected.clear();
    if (hit >= 0) m_multiSelected.insert(hit);
    emit elementSelected(hit);
    if (hit < 0) {
        update();
        return;
    }
    const HmiElement& e = m_page.elements[std::size_t(hit)];
    if (m_editing && e.locked) {
        update();
        return;
    }
    if (!m_editing && IsElementDisabledLive(e)) {
        update();
        return;
    }
    if (!m_editing && e.type == HmiElementType::AlarmTable) {
        // 点击列头切换排序（同列翻转升降序，换列默认升序；CODESYS 报警表表头排序）
        const QRect r = ElementRect(e);
        const auto rowsIt = m_drawnRows.constFind(hit);
        const int rowCount = rowsIt == m_drawnRows.constEnd() ? 0 : int(rowsIt->size());
        const AlarmTableMetrics m = AlarmTableLayoutOf(e, r.width(), r.height(), rowCount);
        const int headerTop = r.y() + m.titleH;
        const int bodyX = r.x() + 1 + m.rowHeaderW;
        if (m.headerH > 0 && cpos.y() >= headerTop && cpos.y() < headerTop + m.headerH &&
            cpos.x() >= bodyX && cpos.x() < bodyX + m.bodyW) {
            const auto columns = EffectiveAlarmColumns(e);
            const auto colW = AlarmColumnWidths(columns, e.alarmHistory, m.bodyW);
            int x = bodyX;
            for (std::size_t c = 0; c < columns.size() && c < colW.size(); ++c) {
                if (cpos.x() >= x && cpos.x() < x + colW[c]) {
                    const auto colType = columns[c].type;
                    if (m_alarmClickSort.contains(hit) && m_alarmClickSort[hit].first == colType) {
                        m_alarmClickSort[hit].second = !m_alarmClickSort[hit].second;
                    } else {
                        m_alarmClickSort[hit] = {colType, true};
                    }
                    update();
                    return;
                }
                x += colW[c];
            }
        }
        // 选中行：只是看的状态（点一下高亮一行，双击确认）。点表格空白处 = 取消选择。
        const int row = AlarmRowAt(hit, cpos);
        const auto rows = m_drawnRows.constFind(hit);
        if (row < 0 || rows == m_drawnRows.constEnd() ||
            row >= static_cast<int>(rows->size())) {
            m_alarmSel.remove(hit);
        } else {
            m_alarmSel[hit] = (*rows)[std::size_t(row)].name;
        }
        update();
    }
    if (!m_editing && e.type == HmiElementType::Button && !e.var.empty()) {
        const QString var = QString::fromStdString(e.var);
        if (e.buttonToggle) {
            const bool on = m_values.value(var, 0.0) > 0.5;
            emit buttonClicked(var, !on);
        } else {
            // 两段语义：按下写 TRUE、释放写 FALSE（对侧"不勾 Toggle"）。按下态要留到
            // 释放，所以记在画布上（不进工程）。
            m_pressed = hit;
            emit buttonHeld(var, true);
        }
    }
    // 跳转放在写值后面：写值请求已经发出去，切换画面不会把它撤掉（对侧"按钮同时
    // 置位并切页"是常见用法）。
    if (!m_editing && e.type == HmiElementType::Button && !e.page.empty())
        emit pageJumpRequested(QString::fromStdString(e.page));
    if (!m_editing && e.type == HmiElementType::Input && !e.var.empty()) {
        const QString var = QString::fromStdString(e.var);
        const double cur = m_values.value(var, e.min);
        bool ok = false;
        const double next = QInputDialog::getDouble(
            this, tr("写入数值"),
            tr("变量「%1」（范围 %2 .. %3）：")
                .arg(var, NumberText(e.min), NumberText(e.max)),
            std::clamp(cur, e.min, e.max), e.min, e.max, 3, &ok);
        if (ok) emit valueWriteRequested(var, next);
    }
    if (!m_editing && e.type == HmiElementType::Slider && !e.var.empty() && e.max > e.min) {
        const QRect r = ElementRect(e);
        const int padX = 10;
        const int trackW = std::max(1, r.width() - padX * 2);
        const double ratio = std::clamp(double(cpos.x() - (r.left() + padX)) / double(trackW), 0.0, 1.0);
        m_sliderDrag = hit;
        m_sliderDragVal = e.min + ratio * (e.max - e.min);
        update();
        return;
    }
    if (!m_editing && e.type == HmiElementType::Switch && !e.var.empty()) {
        const QString var = QString::fromStdString(e.var);
        const bool on = m_values.value(var, 0.0) > 0.5;
        emit buttonClicked(var, !on);
    }
    if (!m_editing && e.type == HmiElementType::Combo && !e.var.empty()) {
        const QString var = QString::fromStdString(e.var);
        const auto opts = ParseComboOptions(e.text);
        QStringList labels;
        int curIdx = 0;
        const long long curVal = std::llround(m_values.value(var, 0.0));
        for (int k = 0; k < static_cast<int>(opts.size()); ++k) {
            labels << QStringLiteral("%1 (%2)").arg(opts[std::size_t(k)].label).arg(opts[std::size_t(k)].value);
            if (opts[std::size_t(k)].value == curVal) curIdx = k;
        }
        bool ok = false;
        const QString picked = QInputDialog::getItem(
            this, tr("选择枚举项"), tr("变量「%1」：").arg(var), labels, curIdx, false, &ok);
        if (ok) {
            const int idx = labels.indexOf(picked);
            if (idx >= 0 && idx < static_cast<int>(opts.size()))
                emit valueWriteRequested(var, double(opts[std::size_t(idx)].value));
        }
    }
    if (!m_editing) {
        update();
        return;
    }
    m_dragIndex = hit;
    m_dragRect = ElementRect(e);
    m_dragOffset = cpos - m_dragRect.topLeft();
    update();
}

void HmiCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (m_editing || event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    const QPoint cpos = ToCanvasPos(event->pos());
    const int hit = HitTest(cpos);
    if (hit < 0 || IsElementDisabledLive(m_page.elements[std::size_t(hit)]) ||
        m_page.elements[std::size_t(hit)].type != HmiElementType::AlarmTable) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    const int row = AlarmRowAt(hit, cpos);
    if (row < 0) return;   // 双击空白处不当成"确认全部"
    const auto rows = m_drawnRows.constFind(hit);
    if (rows == m_drawnRows.constEnd() || row >= static_cast<int>(rows->size())) return;
    const QString name = (*rows)[std::size_t(row)].name;
    if (name.isEmpty()) return;
    m_alarmSel[hit] = name;
    update();
    emit alarmAckRequested(QStringList{name});
}

void HmiCanvas::contextMenuEvent(QContextMenuEvent* event)
{
    const QPoint cpos = ToCanvasPos(event->pos());
    const int hit = HitTest(cpos);
    if (m_editing) {
        if (hit >= 0 && !m_multiSelected.contains(hit)) {
            QSet<int> sel;
            sel.insert(hit);
            const std::string& gid = m_page.elements[std::size_t(hit)].groupId;
            if (!gid.empty()) {
                for (int k = 0; k < static_cast<int>(m_page.elements.size()); ++k) {
                    if (m_page.elements[std::size_t(k)].groupId == gid) sel.insert(k);
                }
            }
            setSelectedIndices(sel, hit);
            emit elementSelected(m_selected);
            update();
        }
        showEditMenu(event->globalPos());
        event->accept();
        return;
    }
    if (hit < 0 || m_page.elements[std::size_t(hit)].type != HmiElementType::AlarmTable) {
        QWidget::contextMenuEvent(event);
        return;
    }
    const int row = AlarmRowAt(hit, cpos);
    if (row >= 0) {
        const auto rows = m_drawnRows.constFind(hit);
        if (rows != m_drawnRows.constEnd() && row < static_cast<int>(rows->size()))
            m_alarmSel[hit] = (*rows)[std::size_t(row)].name;
    }
    showAlarmMenu(hit, event->globalPos());
    event->accept();
}

void HmiCanvas::showEditMenu(const QPoint& globalPos)
{
    const bool hasSel = m_selected >= 0 &&
                        m_selected < static_cast<int>(m_page.elements.size());
    const int selCount = SelectedIndices().size();
    QMenu menu(this);
    QAction* actCopy = menu.addAction(tr("复制 (Ctrl+C)"));
    actCopy->setEnabled(hasSel);
    QAction* actPaste = menu.addAction(tr("粘贴 (Ctrl+V)"));
    QAction* actDelete = menu.addAction(tr("删除 (Del)"));
    actDelete->setEnabled(hasSel);
    menu.addSeparator();
    QAction* actFront = menu.addAction(tr("置顶"));
    QAction* actRaise = menu.addAction(tr("上移一层"));
    QAction* actLower = menu.addAction(tr("下移一层"));
    QAction* actBack = menu.addAction(tr("置底"));
    actFront->setEnabled(hasSel);
    actRaise->setEnabled(hasSel);
    actLower->setEnabled(hasSel);
    actBack->setEnabled(hasSel);
    menu.addSeparator();
    QAction* actGroup = menu.addAction(tr("成组"));
    actGroup->setEnabled(selCount >= 2);
    QAction* actUngroup = menu.addAction(tr("解组"));
    actUngroup->setEnabled(hasSel);
    QAction* actLock = menu.addAction(tr("锁定/解锁"));
    actLock->setEnabled(hasSel);
    QAction* picked = menu.exec(globalPos);
    if (picked == nullptr) return;
    if (picked == actCopy) emit copyRequested();
    else if (picked == actPaste) emit pasteRequested();
    else if (picked == actDelete) emit deleteRequested();
    else if (picked == actFront) emit zOrderRequested(0);
    else if (picked == actRaise) emit zOrderRequested(1);
    else if (picked == actLower) emit zOrderRequested(2);
    else if (picked == actBack) emit zOrderRequested(3);
    else if (picked == actGroup) emit groupRequested();
    else if (picked == actUngroup) emit ungroupRequested();
    else if (picked == actLock) emit toggleLockRequested();
}

void HmiCanvas::showAlarmMenu(int index, const QPoint& globalPos)
{
    const auto rows = m_drawnRows.constFind(index);
    const bool hasRows = rows != m_drawnRows.constEnd() && !rows->empty();
    const QString selected = m_alarmSel.value(index);
    QMenu menu(this);
    QAction* one = menu.addAction(tr("确认选中行"));
    one->setEnabled(hasRows && !selected.isEmpty());
    QAction* all = menu.addAction(tr("确认本表全部报警"));
    all->setEnabled(hasRows);
    menu.addSeparator();
    QAction* clear = menu.addAction(tr("清除选择"));
    clear->setEnabled(!selected.isEmpty());
    QAction* picked = menu.exec(globalPos);
    if (picked == nullptr) return;
    if (picked == one) {
        if (!selected.isEmpty()) emit alarmAckRequested(QStringList{selected});
        return;
    }
    if (picked == all) {
        emit alarmAckAllRequested();
        return;
    }
    if (picked == clear) {
        m_alarmSel.remove(index);
        update();
    }
}

void HmiCanvas::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint cpos = ToCanvasPos(event->pos());
    if (!m_editing) {
        if (m_sliderDrag >= 0 && m_sliderDrag < static_cast<int>(m_page.elements.size())) {
            const HmiElement& e = m_page.elements[std::size_t(m_sliderDrag)];
            if (e.max > e.min) {
                const QRect r = ElementRect(e);
                const int padX = 10;
                const int trackW = std::max(1, r.width() - padX * 2);
                const double ratio = std::clamp(
                    double(cpos.x() - (r.left() + padX)) / double(trackW), 0.0, 1.0);
                m_sliderDragVal = e.min + ratio * (e.max - e.min);
                update();
            }
            return;
        }
        const int hIdx = HitTest(cpos);
        if (hIdx >= 0 && m_page.elements[std::size_t(hIdx)].type == HmiElementType::Trend) {
            m_trendHoverPos = cpos;
            update();
        } else if (m_trendHoverPos.x() >= 0) {
            m_trendHoverPos = QPoint(-1, -1);
            update();
        }
        QWidget::mouseMoveEvent(event);
        return;
    }
    if (m_marqueeActive) {
        m_marqueeRect = QRect(m_marqueeOrigin, cpos).normalized();
        update();
        return;
    }
    if (m_dragIndex < 0) {
        // 悬停光标提示：命中八向缩放手柄给对应缩放箭头，命中元素给手型
        const ResizeHandle h = HitHandle(cpos);
        if (h != ResizeHandle::None)
            setCursor(CursorForHandle(h));
        else if (HitTest(cpos) >= 0)
            setCursor(Qt::OpenHandCursor);
        else
            setCursor(Qt::ArrowCursor);
        QWidget::mouseMoveEvent(event);
        return;
    }
    if (m_dragIndex >= static_cast<int>(m_page.elements.size())) return;

    if (m_multiDrag) {
        const HmiElement& anchor = m_page.elements[std::size_t(m_dragIndex)];
        const QPoint want = cpos - m_dragOffset;
        int dx = m_snapToGrid ? (((want.x() - anchor.x) / 4) * 4) : (want.x() - anchor.x);
        int dy = m_snapToGrid ? (((want.y() - anchor.y) / 4) * 4) : (want.y() - anchor.y);
        int minX = INT_MAX, minY = INT_MAX, maxR = INT_MIN, maxB = INT_MIN;
        for (int idx : m_multiSelected) {
            if (idx < 0 || idx >= static_cast<int>(m_page.elements.size())) continue;
            const HmiElement& item = m_page.elements[std::size_t(idx)];
            minX = std::min(minX, item.x);
            minY = std::min(minY, item.y);
            maxR = std::max(maxR, item.x + item.w);
            maxB = std::max(maxB, item.y + item.h);
        }
        if (minX <= maxR && minY <= maxB) {
            const int minDx = -minX;
            const int maxDx = std::max(minDx, m_page.width - maxR);
            const int minDy = -minY;
            const int maxDy = std::max(minDy, m_page.height - maxB);
            dx = std::clamp(dx, minDx, maxDx);
            dy = std::clamp(dy, minDy, maxDy);
        }
        m_multiDragDelta = QPoint(dx, dy);
        if (dx != 0 || dy != 0) m_multiDragMoved = true;
        update();
        return;
    }

    if (m_resizeHandle != ResizeHandle::None) {
        const QPoint delta = cpos - m_resizeOriginPos;
        int left = m_resizeOrigRect.left();
        int top = m_resizeOrigRect.top();
        int right = m_resizeOrigRect.right() + 1;
        int bottom = m_resizeOrigRect.bottom() + 1;
        auto snap4 = [this](int v) { return m_snapToGrid ? (((v + 2) / 4) * 4) : v; };
        constexpr int kMinSize = 16;

        switch (m_resizeHandle) {
            case ResizeHandle::NW:
                left = std::clamp(snap4(left + delta.x()), 0, right - kMinSize);
                top = std::clamp(snap4(top + delta.y()), 0, bottom - kMinSize);
                break;
            case ResizeHandle::N:
                top = std::clamp(snap4(top + delta.y()), 0, bottom - kMinSize);
                break;
            case ResizeHandle::NE:
                right = std::clamp(snap4(right + delta.x()), left + kMinSize, m_page.width);
                top = std::clamp(snap4(top + delta.y()), 0, bottom - kMinSize);
                break;
            case ResizeHandle::E:
                right = std::clamp(snap4(right + delta.x()), left + kMinSize, m_page.width);
                break;
            case ResizeHandle::SE:
                right = std::clamp(snap4(right + delta.x()), left + kMinSize, m_page.width);
                bottom = std::clamp(snap4(bottom + delta.y()), top + kMinSize, m_page.height);
                break;
            case ResizeHandle::S:
                bottom = std::clamp(snap4(bottom + delta.y()), top + kMinSize, m_page.height);
                break;
            case ResizeHandle::SW:
                left = std::clamp(snap4(left + delta.x()), 0, right - kMinSize);
                bottom = std::clamp(snap4(bottom + delta.y()), top + kMinSize, m_page.height);
                break;
            case ResizeHandle::W:
                left = std::clamp(snap4(left + delta.x()), 0, right - kMinSize);
                break;
            default:
                break;
        }
        m_dragRect = QRect(left, top, right - left, bottom - top);
        m_guideX = -1;
        m_guideY = -1;
        update();
        return;
    }

    const HmiElement& e = m_page.elements[std::size_t(m_dragIndex)];
    QPoint topLeft = cpos - m_dragOffset;
    if (m_snapToGrid) {
        // 默认 4px 网格吸附（保持既有手感）
        topLeft.setX((topLeft.x() / 4) * 4);
        topLeft.setY((topLeft.y() / 4) * 4);
    }

    // 智能对齐参考线：与同页其他元素或画面中线距离 <= 3px 时自动对齐并画虚线
    m_guideX = -1;
    m_guideY = -1;
    int bestDx = 4;
    int bestDy = 4;
    auto trySnapX = [&](int targetX, int edgeOffset) {
        const int cand = targetX - edgeOffset;
        const int d = std::abs(topLeft.x() - cand);
        if (d < bestDx) {
            bestDx = d;
            topLeft.setX(cand);
            m_guideX = targetX;
        }
    };
    auto trySnapY = [&](int targetY, int edgeOffset) {
        const int cand = targetY - edgeOffset;
        const int d = std::abs(topLeft.y() - cand);
        if (d < bestDy) {
            bestDy = d;
            topLeft.setY(cand);
            m_guideY = targetY;
        }
    };
    trySnapX(m_page.width / 2, e.w / 2);
    trySnapY(m_page.height / 2, e.h / 2);
    for (int i = 0; i < static_cast<int>(m_page.elements.size()); ++i) {
        if (i == m_dragIndex) continue;
        const HmiElement& o = m_page.elements[std::size_t(i)];
        trySnapX(o.x, 0);
        trySnapX(o.x + o.w / 2, e.w / 2);
        trySnapX(o.x + o.w, e.w);
        trySnapY(o.y, 0);
        trySnapY(o.y + o.h / 2, e.h / 2);
        trySnapY(o.y + o.h, e.h);
    }

    topLeft.setX(std::clamp(topLeft.x(), 0, std::max(0, m_page.width - e.w)));
    topLeft.setY(std::clamp(topLeft.y(), 0, std::max(0, m_page.height - e.h)));
    m_dragRect = QRect(topLeft, QSize(e.w, e.h));
    update();
}

void HmiCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_marqueeActive && event->button() == Qt::LeftButton) {
        const QRect box = m_marqueeRect;
        const bool additive = m_marqueeAdditive;
        m_marqueeActive = false;
        m_marqueeRect = QRect();
        if (box.width() >= 3 || box.height() >= 3) {
            QSet<int> next = additive ? m_multiSelected : QSet<int>();
            int primary = additive ? m_selected : -1;
            for (int i : m_drawOrder) {
                if (i < 0 || i >= static_cast<int>(m_page.elements.size())) continue;
                if (ElementRect(m_page.elements[std::size_t(i)]).intersects(box)) {
                    next.insert(i);
                    primary = i;
                }
            }
            setSelectedIndices(next, primary);
            emit elementSelected(m_selected);
        }
        update();
        QWidget::mouseReleaseEvent(event);
        return;
    }
    if (m_multiDrag && event->button() == Qt::LeftButton) {
        const int hit = m_dragIndex;
        const QPoint delta = m_multiDragDelta;
        const bool moved = m_multiDragMoved && (delta.x() != 0 || delta.y() != 0);
        m_multiDrag = false;
        m_multiDragMoved = false;
        m_multiDragDelta = QPoint();
        m_dragIndex = -1;
        m_dragRect = QRect();
        setCursor(Qt::ArrowCursor);
        if (moved) {
            QHash<int, QPoint> movedPos;
            for (int idx : m_multiSelected) {
                if (idx < 0 || idx >= static_cast<int>(m_page.elements.size())) continue;
                const HmiElement& item = m_page.elements[std::size_t(idx)];
                movedPos.insert(idx, QPoint(std::clamp(item.x + delta.x(), 0,
                                                       std::max(0, m_page.width - item.w)),
                                            std::clamp(item.y + delta.y(), 0,
                                                       std::max(0, m_page.height - item.h))));
            }
            if (!movedPos.isEmpty()) emit elementsMoved(movedPos);
        } else if (hit >= 0 && hit < static_cast<int>(m_page.elements.size())) {
            const std::string& gid = m_page.elements[std::size_t(hit)].groupId;
            if (!gid.empty()) {
                QSet<int> grp;
                for (int k = 0; k < static_cast<int>(m_page.elements.size()); ++k) {
                    if (m_page.elements[std::size_t(k)].groupId == gid) grp.insert(k);
                }
                setSelectedIndices(grp, hit);
            } else {
                setSelected(hit);
            }
            emit elementSelected(hit);
        }
        update();
        QWidget::mouseReleaseEvent(event);
        return;
    }
    if (m_dragIndex >= 0 && event->button() == Qt::LeftButton) {
        const int index = m_dragIndex;
        const QRect r = m_dragRect;
        m_dragIndex = -1;
        m_resizeHandle = ResizeHandle::None;
        m_dragRect = QRect();
        m_guideX = -1;
        m_guideY = -1;
        setCursor(Qt::ArrowCursor);
        if (index >= 0 && index < static_cast<int>(m_page.elements.size())) {
            const HmiElement& e = m_page.elements[std::size_t(index)];
            if (r != QRect(e.x, e.y, e.w, e.h)) emit elementMoved(index, r);
        }
        update();
    }
    // 两段按钮：任何释放都复位（鼠标拖出元素再松手也算）。宁可多发一次 FALSE，
    // 也不要把变量停在 TRUE 上 —— 现场那种"松了手设备还在动"最难查。
    if (m_pressed >= 0) {
        const int index = m_pressed;
        m_pressed = -1;
        if (index >= 0 && index < static_cast<int>(m_page.elements.size())) {
            const HmiElement& e = m_page.elements[std::size_t(index)];
            if (e.type == HmiElementType::Button && !e.buttonToggle && !e.var.empty())
                emit buttonHeld(QString::fromStdString(e.var), false);
        }
        update();
    }
    if (m_sliderDrag >= 0) {
        const int index = m_sliderDrag;
        const double val = m_sliderDragVal;
        m_sliderDrag = -1;
        if (index >= 0 && index < static_cast<int>(m_page.elements.size())) {
            const HmiElement& e = m_page.elements[std::size_t(index)];
            if (e.type == HmiElementType::Slider && !e.var.empty())
                emit valueWriteRequested(QString::fromStdString(e.var), val);
        }
        update();
    }
    QWidget::mouseReleaseEvent(event);
}

void HmiCanvas::wheelEvent(QWheelEvent* event)
{
    if (event->modifiers().testFlag(Qt::ControlModifier) && event->angleDelta().y() != 0) {
        const double step = event->angleDelta().y() > 0 ? 0.25 : -0.25;
        setZoom(std::round((m_zoom + step) * 4.0) / 4.0);
        event->accept();
        return;
    }
    // 滚轮只作用于"鼠标底下那张配了滚动条的报警表"：页面本身不滚（画布按页面尺寸
    // 定死），所以别把事件吞掉当成滚动画面。重叠时最上层先接（与命中测试同序）。
    const QPoint pos = ToCanvasPos(event->position().toPoint());
    if (!m_editing && event->angleDelta().y() != 0) {
        for (auto it = m_drawOrder.rbegin(); it != m_drawOrder.rend(); ++it) {
            const int i = *it;
            const HmiElement& e = m_page.elements[std::size_t(i)];
            if (e.type != HmiElementType::Trend) continue;
            if (!ElementRect(e).contains(pos)) continue;
            const double cur = m_trendZoom.value(i, 1.0);
            const double next = std::clamp(event->angleDelta().y() > 0 ? cur * 0.8 : cur * 1.25, 0.25, 4.0);
            m_trendZoom[i] = next;
            update();
            event->accept();
            return;
        }
    }
    for (auto it = m_drawOrder.rbegin(); it != m_drawOrder.rend(); ++it) {
        const int i = *it;
        const HmiElement& e = m_page.elements[std::size_t(i)];
        if (e.type != HmiElementType::AlarmTable || e.scrollBarSize <= 0) continue;
        if (!ElementRect(e).contains(pos)) continue;
        const std::vector<HmiAlarmItem> rows = e.alarmHistory
                                                  ? HmiVisibleEvents(m_events, e)
                                                  : HmiVisibleAlarms(m_liveAlarms, e);
        const QRect r = ElementRect(e);
        const AlarmTableMetrics m = AlarmTableLayoutOf(
            e, r.width(), r.height(), static_cast<int>(rows.size()));
        if (m.maxScrollRow <= 0) break;
        const int steps = event->angleDelta().y() > 0 ? -1 : 1;
        const int next = AlarmScrollRow(m_scroll.value(i, 0), steps, m.maxScrollRow);
        if (next != m_scroll.value(i, 0)) {
            m_scroll[i] = next;
            update();
        }
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}

void HmiCanvas::keyPressEvent(QKeyEvent* event)
{
    if (!m_editing) {
        QWidget::keyPressEvent(event);
        return;
    }
    const bool ctrl = event->modifiers().testFlag(Qt::ControlModifier);
    if (ctrl && event->key() == Qt::Key_A) {
        QSet<int> all;
        const int n = static_cast<int>(m_page.elements.size());
        for (int i = 0; i < n; ++i) all.insert(i);
        setSelectedIndices(all, n > 0 ? n - 1 : -1);
        emit elementSelected(m_selected);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        setSelected(-1);
        emit elementSelected(-1);
        event->accept();
        return;
    }
    if (ctrl && event->key() == Qt::Key_C) {
        emit copyRequested();
        event->accept();
        return;
    }
    if (ctrl && event->key() == Qt::Key_V) {
        emit pasteRequested();
        event->accept();
        return;
    }
    if (m_selected >= 0 && m_selected < static_cast<int>(m_page.elements.size())) {
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
            emit deleteRequested();
            event->accept();
            return;
        }
        const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 1 : 4;
        switch (event->key()) {
            case Qt::Key_Left:  emit nudgeRequested(-step, 0); event->accept(); return;
            case Qt::Key_Right: emit nudgeRequested(step, 0);  event->accept(); return;
            case Qt::Key_Up:    emit nudgeRequested(0, -step); event->accept(); return;
            case Qt::Key_Down:  emit nudgeRequested(0, step);  event->accept(); return;
            default: break;
        }
    }
    QWidget::keyPressEvent(event);
}

// ===========================================================================
// VisualizationDialog
// ===========================================================================
VisualizationDialog::VisualizationDialog(const ladderapp::ProjectDoc& doc,
                                         DeviceManager* device, QWidget* parent,
                                         bool embedded)
    : QDialog(parent), m_device(device)
{
    if (m_device != nullptr)
        connect(m_device, &QObject::destroyed, this, [this] { m_device = nullptr; });
    if (!embedded) {
        setWindowTitle(tr("可视化"));
        setMinimumSize(1100, 620);
    }
    auto* main = new QHBoxLayout(this);
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    main->addWidget(splitter);

    // ---- left: page selector + canvas ----
    auto* leftPane = new QWidget(splitter);
    auto* left = new QVBoxLayout(leftPane);
    left->setContentsMargins(0, 0, 4, 0);
    auto* pageRow = new QHBoxLayout;
    pageRow->addWidget(new QLabel(tr("画面："), this));
    m_pages = new QComboBox(this);
    m_pages->setObjectName(QStringLiteral("visuPages"));
    m_pages->setMinimumWidth(180);
    pageRow->addWidget(m_pages);
    auto* addPageBtn = new QPushButton(tr("新建画面"), this);
    auto* dupPageBtn = new QPushButton(tr("复制画面"), this);
    auto* renamePageBtn = new QPushButton(tr("重命名…"), this);
    auto* delPageBtn = new QPushButton(tr("删除画面"), this);
    addPageBtn->setObjectName(QStringLiteral("visuPageAdd"));
    dupPageBtn->setObjectName(QStringLiteral("visuPageDuplicate"));
    dupPageBtn->setToolTip(tr("深拷贝当前画面及其全部元素生成新画面"));
    renamePageBtn->setObjectName(QStringLiteral("visuPageRename"));
    delPageBtn->setObjectName(QStringLiteral("visuPageRemove"));
    pageRow->addWidget(addPageBtn);
    pageRow->addWidget(dupPageBtn);
    pageRow->addWidget(renamePageBtn);
    pageRow->addWidget(delPageBtn);
    pageRow->addStretch(1);
    left->addLayout(pageRow);

    // 页面属性：尺寸 + 背景色（对侧可视化编辑器是在空白处右键 → 背景改色；页面
    // 尺寸是本产品页面模型的入口，对侧画布随元素自适应、官方页无数值尺寸可对）。
    auto* pageProps = new QHBoxLayout;
    pageProps->addWidget(new QLabel(tr("画面尺寸："), this));
    m_pageW = new QSpinBox(this);
    m_pageW->setObjectName(QStringLiteral("visuPageWidth"));
    m_pageW->setRange(200, 4000);
    m_pageW->setSuffix(tr(" px"));
    m_pageH = new QSpinBox(this);
    m_pageH->setObjectName(QStringLiteral("visuPageHeight"));
    m_pageH->setRange(200, 4000);
    m_pageH->setSuffix(tr(" px"));
    pageProps->addWidget(m_pageW);
    pageProps->addWidget(new QLabel(tr("×"), this));
    pageProps->addWidget(m_pageH);
    pageProps->addSpacing(12);
    pageProps->addWidget(new QLabel(tr("背景："), this));
    m_pageBg = new QLineEdit(this);
    m_pageBg->setObjectName(QStringLiteral("visuPageBackground"));
    m_pageBg->setPlaceholderText(QStringLiteral("#RRGGBB"));
    m_pageBg->setMaximumWidth(100);
    m_pageBg->setToolTip(
        tr("页面背景色（#RRGGBB）；空 = 默认背景。深色背景会自动把文字/网格反白。"));
    m_pageBgPick = new QPushButton(tr("选择…"), this);
    m_pageBgPick->setObjectName(QStringLiteral("visuPageBackgroundPick"));
    pageProps->addWidget(m_pageBg);
    pageProps->addWidget(m_pageBgPick);
    pageProps->addStretch(1);
    left->addLayout(pageProps);

    // 页面外观第二行：渐变（第二色 + 方向）与网格（开关 + 间距）。对侧这两组都在
    // 可视化编辑器的"页面属性/背景"里；本产品沿用"改了立刻生效"的同一套入口。
    auto* pageLook = new QHBoxLayout;
    pageLook->addWidget(new QLabel(tr("渐变到："), this));
    m_pageBg2 = new QLineEdit(this);
    m_pageBg2->setObjectName(QStringLiteral("visuPageBackground2"));
    m_pageBg2->setPlaceholderText(QStringLiteral("#RRGGBB"));
    m_pageBg2->setMaximumWidth(100);
    m_pageBg2->setToolTip(tr("渐变第二色；空 = 不做渐变。"));
    m_pageBg2Pick = new QPushButton(tr("选择…"), this);
    m_pageBg2Pick->setObjectName(QStringLiteral("visuPageBackground2Pick"));
    pageLook->addWidget(m_pageBg2);
    pageLook->addWidget(m_pageBg2Pick);
    m_pageGradient = new QComboBox(this);
    m_pageGradient->setObjectName(QStringLiteral("visuPageGradient"));
    m_pageGradient->addItem(tr("无渐变"), 0);
    m_pageGradient->addItem(tr("水平"), 1);
    m_pageGradient->addItem(tr("垂直"), 2);
    m_pageGradient->addItem(tr("对角"), 3);
    pageLook->addWidget(m_pageGradient);
    pageLook->addSpacing(12);
    m_pageShowGrid = new QCheckBox(tr("显示网格"), this);
    m_pageShowGrid->setObjectName(QStringLiteral("visuPageShowGrid"));
    pageLook->addWidget(m_pageShowGrid);
    m_pageGridSize = new QSpinBox(this);
    m_pageGridSize->setObjectName(QStringLiteral("visuPageGridSize"));
    m_pageGridSize->setRange(2, 100);
    m_pageGridSize->setSuffix(tr(" px"));
    m_pageGridSize->setToolTip(
        tr("网格参考线的间距（拖动吸附开关开启时按 4 px 对齐）。"));
    pageLook->addWidget(m_pageGridSize);
    m_snapGrid = new QCheckBox(tr("网格吸附"), this);
    m_snapGrid->setObjectName(QStringLiteral("visuSnapGrid"));
    m_snapGrid->setChecked(true);
    m_snapGrid->setToolTip(tr("开启时拖拽与缩放按 4 px 网格对齐，关闭时支持 1 px 自由微调"));
    pageLook->addWidget(m_snapGrid);
    pageLook->addSpacing(8);
    pageLook->addWidget(new QLabel(tr("缩放："), this));
    m_zoomCombo = new QComboBox(this);
    m_zoomCombo->setObjectName(QStringLiteral("visuZoom"));
    m_zoomCombo->setToolTip(tr("画布显示缩放比例（也支持 Ctrl + 鼠标滚轮缩放）"));
    for (const int pct : {50, 75, 100, 125, 150, 200})
        m_zoomCombo->addItem(QStringLiteral("%1%").arg(pct), pct / 100.0);
    m_zoomCombo->setCurrentIndex(2);   // 100%
    pageLook->addWidget(m_zoomCombo);
    pageLook->addStretch(1);
    left->addLayout(pageLook);

    // 页面背景图：从工程图片表里选（图片本身在元素属性的"图片"行导入）。
    auto* pageImgRow = new QHBoxLayout;
    pageImgRow->addWidget(new QLabel(tr("背景图："), this));
    m_pageBgImage = new QComboBox(this);
    m_pageBgImage->setObjectName(QStringLiteral("visuPageBackgroundImage"));
    m_pageBgImage->setMinimumWidth(140);
    m_pageBgImage->setToolTip(tr("工程图片表里的图；选「（无）」= 不画背景图。"));
    pageImgRow->addWidget(m_pageBgImage);
    m_pageBgImageMode = new QComboBox(this);
    m_pageBgImageMode->setObjectName(QStringLiteral("visuPageBackgroundImageMode"));
    m_pageBgImageMode->addItem(tr("拉伸"), 0);
    m_pageBgImageMode->addItem(tr("居中"), 1);
    m_pageBgImageMode->addItem(tr("平铺"), 2);
    m_pageBgImageMode->addItem(tr("等比适应"), 3);
    pageImgRow->addWidget(m_pageBgImageMode);
    pageImgRow->addSpacing(12);
    pageImgRow->addWidget(new QLabel(tr("页面语言："), this));
    m_pageLanguage = new QComboBox(this);
    m_pageLanguage->setObjectName(QStringLiteral("visuPageLanguage"));
    m_pageLanguage->setEditable(true);
    m_pageLanguage->setMinimumWidth(110);
    m_pageLanguage->setToolTip(
        tr("页面级语言代码（空/缺省 = 文本列表缺省列；非空时报警表/横幅按该语言拉取译文）。"));
    pageImgRow->addWidget(m_pageLanguage);
    pageImgRow->addStretch(1);
    left->addLayout(pageImgRow);

    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("添加元素："), this));    m_type = new QComboBox(this);
    m_type->setObjectName(QStringLiteral("visuType"));
    m_type->addItem(tr("标签"), int(HmiElementType::Label));
    m_type->addItem(tr("指示灯"), int(HmiElementType::Lamp));
    m_type->addItem(tr("按钮"), int(HmiElementType::Button));
    m_type->addItem(tr("数值"), int(HmiElementType::Numeric));
    m_type->addItem(tr("棒图"), int(HmiElementType::Bar));
    m_type->addItem(tr("报警表"), int(HmiElementType::AlarmTable));
    m_type->addItem(tr("报警横幅"), int(HmiElementType::AlarmBanner));
    m_type->addItem(tr("图片"), int(HmiElementType::Image));
    m_type->addItem(tr("趋势"), int(HmiElementType::Trend));
    m_type->addItem(tr("数值输入"), int(HmiElementType::Input));
    m_type->addItem(tr("滑块"), int(HmiElementType::Slider));
    m_type->addItem(tr("开关"), int(HmiElementType::Switch));
    m_type->addItem(tr("下拉选择"), int(HmiElementType::Combo));
    m_type->addItem(tr("分组框"), int(HmiElementType::GroupBox));
    m_type->addItem(tr("仪表盘"), int(HmiElementType::Gauge));
    m_type->addItem(tr("矩形"), int(HmiElementType::Rectangle));
    m_type->addItem(tr("椭圆"), int(HmiElementType::Ellipse));
    m_type->addItem(tr("线段"), int(HmiElementType::Line));
    bar->addWidget(m_type);
    auto* addBtn = new QPushButton(tr("添加"), this);
    auto* delBtn = new QPushButton(tr("删除选中"), this);
    addBtn->setObjectName(QStringLiteral("visuAdd"));
    delBtn->setObjectName(QStringLiteral("visuRemove"));
    m_undoBtn = new QPushButton(tr("撤销"), this);
    m_redoBtn = new QPushButton(tr("重做"), this);
    m_undoBtn->setObjectName(QStringLiteral("visuUndo"));
    m_redoBtn->setObjectName(QStringLiteral("visuRedo"));
    m_undoBtn->setToolTip(tr("撤销上一步画布或属性修改（Ctrl+Z）"));
    m_redoBtn->setToolTip(tr("重做（Ctrl+Y）"));
    m_undoBtn->setEnabled(false);
    m_redoBtn->setEnabled(false);
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addSpacing(8);
    bar->addWidget(m_undoBtn);
    bar->addWidget(m_redoBtn);
    bar->addStretch(1);
    m_live = new QCheckBox(tr("在线预览"), this);
    m_live->setObjectName(QStringLiteral("visuLive"));
    bar->addWidget(m_live);
    left->addLayout(bar);

    connect(m_undoBtn, &QPushButton::clicked, this, [this] { Undo(); });
    connect(m_redoBtn, &QPushButton::clicked, this, [this] { Redo(); });
    auto* scUndo = new QShortcut(QKeySequence::Undo, this);
    scUndo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(scUndo, &QShortcut::activated, this, [this] { Undo(); });
    auto* scRedo = new QShortcut(QKeySequence::Redo, this);
    scRedo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(scRedo, &QShortcut::activated, this, [this] { Redo(); });

    // 对齐到画面：只动选中元素的 x/y（尺寸不变），六向与对侧"对齐"作用于单元素时
    // 的口径一致。多选/元素间对齐要等画布支持多选，见盘点 §30.4。
    auto* alignRow = new QHBoxLayout;
    alignRow->addWidget(new QLabel(tr("对齐到画面："), this));
    const auto addAlignBtn = [this, alignRow](const QString& text, const char* obj,
                                              ladderapp::HmiPageAlign how) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QString::fromLatin1(obj));
        b->setMaximumWidth(64);
        connect(b, &QPushButton::clicked, this, [this, how] { alignSelected(how); });
        alignRow->addWidget(b);
    };
    addAlignBtn(tr("左"), "visuAlignLeft", ladderapp::HmiPageAlign::Left);
    addAlignBtn(tr("水平中"), "visuAlignCenterH", ladderapp::HmiPageAlign::CenterH);
    addAlignBtn(tr("右"), "visuAlignRight", ladderapp::HmiPageAlign::Right);
    addAlignBtn(tr("顶"), "visuAlignTop", ladderapp::HmiPageAlign::Top);
    addAlignBtn(tr("垂直中"), "visuAlignCenterV", ladderapp::HmiPageAlign::CenterV);
    addAlignBtn(tr("底"), "visuAlignBottom", ladderapp::HmiPageAlign::Bottom);
    auto* distHBtn = new QPushButton(tr("水平分布"), this);
    distHBtn->setObjectName(QStringLiteral("visuDistH"));
    distHBtn->setToolTip(tr("将选中的 3 个及以上元素按水平间距均匀分布"));
    connect(distHBtn, &QPushButton::clicked, this, [this] { distributeSelected(true); });
    auto* distVBtn = new QPushButton(tr("垂直分布"), this);
    distVBtn->setObjectName(QStringLiteral("visuDistV"));
    distVBtn->setToolTip(tr("将选中的 3 个及以上元素按垂直间距均匀分布"));
    connect(distVBtn, &QPushButton::clicked, this, [this] { distributeSelected(false); });
    auto* sameWBtn = new QPushButton(tr("同宽"), this);
    sameWBtn->setObjectName(QStringLiteral("visuSameW"));
    sameWBtn->setToolTip(tr("将选中元素的宽度统一为主选中元素的宽度"));
    connect(sameWBtn, &QPushButton::clicked, this, [this] { matchSelectedSize(true); });
    auto* sameHBtn = new QPushButton(tr("同高"), this);
    sameHBtn->setObjectName(QStringLiteral("visuSameH"));
    sameHBtn->setToolTip(tr("将选中元素的高度统一为主选中元素的高度"));
    connect(sameHBtn, &QPushButton::clicked, this, [this] { matchSelectedSize(false); });
    alignRow->addSpacing(8);
    alignRow->addWidget(distHBtn);
    alignRow->addWidget(distVBtn);
    alignRow->addWidget(sameWBtn);
    alignRow->addWidget(sameHBtn);
    auto* groupBtn = new QPushButton(tr("成组"), this);
    groupBtn->setObjectName(QStringLiteral("visuGroup"));
    groupBtn->setToolTip(tr("将选中的 2 个及以上元素编为一组，点击任一成员联动全选"));
    connect(groupBtn, &QPushButton::clicked, this, [this] { groupSelected(); });
    auto* ungroupBtn = new QPushButton(tr("解组"), this);
    ungroupBtn->setObjectName(QStringLiteral("visuUngroup"));
    ungroupBtn->setToolTip(tr("取消选中元素的分组关联"));
    connect(ungroupBtn, &QPushButton::clicked, this, [this] { ungroupSelected(); });
    auto* lockBtn = new QPushButton(tr("锁定/解锁"), this);
    lockBtn->setObjectName(QStringLiteral("visuToggleLock"));
    lockBtn->setToolTip(tr("锁定或解锁选中元素（锁定后禁止移动、缩放与删除）"));
    connect(lockBtn, &QPushButton::clicked, this, [this] { toggleLockSelected(); });
    alignRow->addSpacing(8);
    alignRow->addWidget(groupBtn);
    alignRow->addWidget(ungroupBtn);
    alignRow->addWidget(lockBtn);
    alignRow->addStretch(1);
    left->addLayout(alignRow);

    m_canvas = new HmiCanvas(this);
    m_canvas->setObjectName(QStringLiteral("visuCanvas"));
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(m_canvas);
    scroll->setWidgetResizable(false);
    scroll->setAlignment(Qt::AlignCenter);
    left->addWidget(scroll, 1);
    m_pageHint = new QLabel(this);
    m_pageHint->setObjectName(QStringLiteral("hintLabel"));
    m_pageHint->setWordWrap(true);
    left->addWidget(m_pageHint);

    // ---- right: properties ----
    auto* box = new QGroupBox(tr("元素属性"), this);
    box->setMinimumWidth(290);
    auto* form = new QFormLayout(box);
    m_form = form;
    m_text = new QLineEdit(box);
    m_var = new QLineEdit(box);
    m_var->setObjectName(QStringLiteral("visuVar"));
    m_x = new QSpinBox(box);
    m_y = new QSpinBox(box);
    m_w = new QSpinBox(box);
    m_h = new QSpinBox(box);
    for (QSpinBox* s : {m_x, m_y}) s->setRange(0, 4000);
    for (QSpinBox* s : {m_w, m_h}) s->setRange(8, 4000);
    m_z = new QSpinBox(box);
    m_z->setObjectName(QStringLiteral("visuZ"));
    m_z->setRange(-1000, 1000);
    m_z->setToolTip(tr("绘制层级：数值大的画在上面；同值按添加顺序。"));
    m_rotation = new QComboBox(box);
    m_rotation->setObjectName(QStringLiteral("visuRotation"));
    for (int deg : {0, 90, 180, 270}) m_rotation->addItem(tr("%1°").arg(deg), deg);
    m_rotation->setToolTip(
        tr("元素绕自身中心旋转（矩形框不变，仍是包围盒）；报警表/横幅不旋转。"));
    m_locked = new QCheckBox(tr("锁定位置与尺寸"), box);
    m_locked->setObjectName(QStringLiteral("visuLocked"));
    m_locked->setToolTip(tr("锁定后禁止在画布上拖拽、缩放、方向键微调、对齐或删除。"));
    m_invisibleVar = new QLineEdit(box);
    m_invisibleVar->setObjectName(QStringLiteral("visuInvisibleVar"));
    m_invisibleVar->setPlaceholderText(tr("空 = 始终显示"));
    m_invisibleVar->setToolTip(tr("BOOL 变量：在线预览为 TRUE 时隐藏该元素并禁用点击。"));
    m_blinkVar = new QLineEdit(box);
    m_blinkVar->setObjectName(QStringLiteral("visuBlinkVar"));
    m_blinkVar->setPlaceholderText(tr("空 = 不闪烁"));
    m_blinkVar->setToolTip(tr("BOOL 变量：在线预览为 TRUE 时按 500ms 周期闪烁该元素。"));
    m_colorVar = new QLineEdit(box);
    m_colorVar->setObjectName(QStringLiteral("visuColorVar"));
    m_colorVar->setPlaceholderText(tr("空 = 固定颜色"));
    m_colorVar->setToolTip(tr("BOOL/INT 变量：在线预览非 0 时动态切换元素颜色（1红/2蓝/3灰）。"));
    m_disableVar = new QLineEdit(box);
    m_disableVar->setObjectName(QStringLiteral("visuDisableVar"));
    m_disableVar->setPlaceholderText(tr("空 = 始终可操作"));
    m_disableVar->setToolTip(tr("BOOL 变量：在线预览为 TRUE 时禁用该元素交互并灰化显示。"));
    m_xOffsetVar = new QLineEdit(box);
    m_xOffsetVar->setObjectName(QStringLiteral("visuXOffsetVar"));
    m_xOffsetVar->setPlaceholderText(tr("空 = 固定 X"));
    m_xOffsetVar->setToolTip(tr("数值变量：在线预览时按像素动态偏移元素水平位置（Absolute movement X）。"));
    m_yOffsetVar = new QLineEdit(box);
    m_yOffsetVar->setObjectName(QStringLiteral("visuYOffsetVar"));
    m_yOffsetVar->setPlaceholderText(tr("空 = 固定 Y"));
    m_yOffsetVar->setToolTip(tr("数值变量：在线预览时按像素动态偏移元素垂直位置（Absolute movement Y）。"));
    m_fontSize = new QSpinBox(box);
    m_fontSize->setObjectName(QStringLiteral("visuFontSize"));
    m_fontSize->setRange(0, 48);
    m_fontSize->setSpecialValueText(tr("默认"));
    m_fontSize->setSuffix(QStringLiteral(" pt"));
    m_fontSize->setToolTip(tr("自定义字体大小（0 = 默认字号，8..48 pt）。"));
    m_fontBold = new QCheckBox(tr("粗体"), box);
    m_fontBold->setObjectName(QStringLiteral("visuFontBold"));
    m_textAlign = new QComboBox(box);
    m_textAlign->setObjectName(QStringLiteral("visuTextAlign"));
    m_textAlign->addItem(tr("默认"), 0);
    m_textAlign->addItem(tr("左对齐"), 1);
    m_textAlign->addItem(tr("居中"), 2);
    m_textAlign->addItem(tr("右对齐"), 3);
    m_tooltip = new QLineEdit(box);
    m_tooltip->setObjectName(QStringLiteral("visuTooltip"));
    m_tooltip->setPlaceholderText(tr("空 = 无悬停提示"));
    m_tooltip->setToolTip(tr("鼠标悬停在该元素上时显示的提示文本（Tooltip）。"));
    m_format = new QLineEdit(box);
    m_format->setObjectName(QStringLiteral("visuFormat"));
    m_format->setPlaceholderText(tr("空 = 默认（如 %.2f / %04X）"));
    m_format->setToolTip(tr("数值显示格式串（支持 %.Nf / %0Wd / %0WX 等）。"));
    m_fgColor = new QLineEdit(box);
    m_fgColor->setObjectName(QStringLiteral("visuFgColor"));
    m_fgColor->setPlaceholderText(tr("#RRGGBB（空 = 默认）"));
    m_fgColor->setToolTip(tr("自定义前景色/文字色（#RRGGBB）；空 = 默认主题色。"));
    m_bgColor = new QLineEdit(box);
    m_bgColor->setObjectName(QStringLiteral("visuBgColor"));
    m_bgColor->setPlaceholderText(tr("#RRGGBB（空 = 默认）"));
    m_bgColor->setToolTip(tr("自定义背景填充色（#RRGGBB）；空 = 默认主题色。"));
    m_borderWidth = new QSpinBox(box);
    m_borderWidth->setObjectName(QStringLiteral("visuBorderWidth"));
    m_borderWidth->setRange(0, 12);
    m_borderWidth->setValue(2);
    m_borderWidth->setSuffix(QStringLiteral(" px"));
    m_borderWidth->setToolTip(tr("几何图元（矩形/椭圆/线段）的边框或线条宽度（0..12 px）。"));
    m_borderStyle = new QComboBox(box);
    m_borderStyle->setObjectName(QStringLiteral("visuBorderStyle"));
    m_borderStyle->addItem(tr("实线"), 0);
    m_borderStyle->addItem(tr("虚线"), 1);
    m_borderStyle->addItem(tr("点线"), 2);
    m_cornerRadius = new QSpinBox(box);
    m_cornerRadius->setObjectName(QStringLiteral("visuCornerRadius"));
    m_cornerRadius->setRange(0, 40);
    m_cornerRadius->setSuffix(QStringLiteral(" px"));
    m_cornerRadius->setToolTip(tr("矩形图元圆角半径（0 = 直角，1..40 px）。"));
    m_min = new QDoubleSpinBox(box);
    m_max = new QDoubleSpinBox(box);
    for (QDoubleSpinBox* s : {m_min, m_max}) {
        s->setRange(-1e9, 1e9);
        s->setDecimals(2);
    }
    m_color = new QComboBox(box);
    m_color->addItem(tr("绿色"), 0);
    m_color->addItem(tr("红色"), 1);
    m_color->addItem(tr("蓝色"), 2);
    m_color->addItem(tr("灰色"), 3);
    // 层级：数值 + 四个换位按钮（先归一 z 再交换，老工程全 0 也能换位）。
    m_zBox = new QWidget(box);
    auto* zRow = new QHBoxLayout(m_zBox);
    zRow->setContentsMargins(0, 0, 0, 0);
    zRow->addWidget(m_z, 1);
    const auto addZBtn = [this, zRow](const QString& text, const char* obj, int action) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QString::fromLatin1(obj));
        b->setMaximumWidth(32);
        connect(b, &QPushButton::clicked, this, [this, action] { changeElementZ(action); });
        zRow->addWidget(b);
    };
    addZBtn(tr("顶"), "visuBringFront", 0);
    addZBtn(tr("上"), "visuRaise", 1);
    addZBtn(tr("下"), "visuLower", 2);
    addZBtn(tr("底"), "visuSendBack", 3);
    m_alarmFilter = new QLineEdit(box);
    m_alarmFilter->setObjectName(QStringLiteral("visuAlarmFilter"));
    m_alarmFilter->setPlaceholderText(QStringLiteral("__All / Group1,Group2 / __none"));
    m_alarmFilter->setToolTip(
        tr("逗号分隔的组名，或 __All（全部）/ __none（未分组）；空串不允许。"));
    m_alarmMode = new QComboBox(box);
    m_alarmMode->setObjectName(QStringLiteral("visuAlarmMode"));
    m_alarmMode->addItem(tr("活动报警"), 0);
    m_alarmMode->addItem(tr("历史事件"), 1);
    m_alarmMode->setToolTip(tr("活动报警 = 当前活动/待确认；历史事件 = 设备的报警历史。"));
    m_bannerCriterion = new QComboBox(box);
    m_bannerCriterion->setObjectName(QStringLiteral("visuBannerCriterion"));
    m_bannerCriterion->addItem(tr("最新一条"), int(ladderapp::HmiAlarmBannerCriterion::Newest));
    m_bannerCriterion->addItem(tr("最重要一条"),
                               int(ladderapp::HmiAlarmBannerCriterion::MostImportant));
    m_bannerCriterion->setToolTip(
        tr("最新 = 最近激活/最近事件；最重要 = 优先级数值最小（同级取更新的）。"));
    // 报警表专用（对侧元素属性面）：类过滤 / 优先级窗口 / 排序变量 / 列配置。
    m_alarmClasses = new QLineEdit(box);
    m_alarmClasses->setObjectName(QStringLiteral("visuAlarmClasses"));
    m_alarmClasses->setPlaceholderText(tr("空 = 全部"));
    m_alarmClasses->setToolTip(
        tr("对侧「报警类」选择对话框：逗号分隔的类名（大小写不敏感），空 = 全部类。"));
    m_alarmPrioFrom = new QSpinBox(box);
    m_alarmPrioFrom->setObjectName(QStringLiteral("visuAlarmPrioFrom"));
    m_alarmPrioFrom->setRange(0, 255);
    m_alarmPrioTo = new QSpinBox(box);
    m_alarmPrioTo->setObjectName(QStringLiteral("visuAlarmPrioTo"));
    m_alarmPrioTo->setRange(0, 255);
    m_alarmPrioTo->setValue(255);
    m_alarmPrioTo->setToolTip(tr("对侧「优先来自 / 优先于」：优先级窗口（0..255，含两端）。"));
    // 包一层容器：QFormLayout::setRowVisible 要的是行上的那个控件，不是嵌套布局。
    m_alarmPrioBox = new QWidget(box);
    auto* prioRow = new QHBoxLayout(m_alarmPrioBox);
    prioRow->setContentsMargins(0, 0, 0, 0);
    prioRow->addWidget(m_alarmPrioFrom);
    prioRow->addWidget(new QLabel(tr("至"), m_alarmPrioBox));
    prioRow->addWidget(m_alarmPrioTo);
    prioRow->addStretch(1);
    m_alarmSortColumnVar = new QLineEdit(box);
    m_alarmSortColumnVar->setObjectName(QStringLiteral("visuAlarmSortColumnVar"));
    m_alarmSortColumnVar->setPlaceholderText(tr("空 = 不排序"));
    m_alarmSortColumnVar->setToolTip(
        tr("对侧「当前排序列」：整数变量，值 = 列类型编号（0 状态 / 1 名称 / 2 消息 / "
           "3 等级 / 4 类 / 5 组 / 6 数值 / 7 时间戳 / 8 事件）。读不到就不排序，"
           "保持设备给的顺序。"));
    m_alarmSortDirVar = new QLineEdit(box);
    m_alarmSortDirVar->setObjectName(QStringLiteral("visuAlarmSortDirVar"));
    m_alarmSortDirVar->setPlaceholderText(tr("空 = 升序"));
    m_alarmSortDirVar->setToolTip(
        tr("对侧「排序方向变量」：BOOL，TRUE 升序 / FALSE 降序；读不到按升序。"));
    // 元素级显示属性（对侧 VisuFbElemAlarmTable 的"显示"面）。横幅不用这些字段，
    // 刷新时整行隐藏；字段留在结构里，切换元素类型不搬家（与 bannerCriterion 同）。
    m_showRowHeader = new QCheckBox(tr("显示行表头"), box);
    m_showRowHeader->setObjectName(QStringLiteral("visuShowRowHeader"));
    m_showRowHeader->setToolTip(tr("最左边的行号列；关掉与「行表头宽 = 0」同义。"));
    m_rowHeaderWidth = new QSpinBox(box);
    m_rowHeaderWidth->setObjectName(QStringLiteral("visuRowHeaderWidth"));
    m_rowHeaderWidth->setRange(0, 240);
    m_rowHeaderWidth->setSuffix(tr(" px"));
    m_showColumnHeader = new QCheckBox(tr("显示列标题"), box);
    m_showColumnHeader->setObjectName(QStringLiteral("visuShowColumnHeader"));
    m_rowHeight = new QSpinBox(box);
    m_rowHeight->setObjectName(QStringLiteral("visuRowHeight"));
    m_rowHeight->setRange(12, 80);
    m_rowHeight->setSuffix(tr(" px"));
    m_scrollBarSize = new QSpinBox(box);
    m_scrollBarSize->setObjectName(QStringLiteral("visuScrollBarSize"));
    m_scrollBarSize->setRange(0, 40);
    m_scrollBarSize->setSpecialValueText(tr("不显示"));
    m_scrollBarSize->setSuffix(tr(" px"));
    m_scrollBarSize->setToolTip(
        tr("行数装不下时的竖直滚动条宽度（滚轮在三行一档）；0 = 不显示。"));
    m_wrapMessages = new QCheckBox(tr("消息自动换行"), box);
    m_wrapMessages->setObjectName(QStringLiteral("visuWrapMessages"));
    m_wrapMessages->setToolTip(
        tr("消息列在行内折行；行高不随内容变（行高是显式属性），超出的部分裁掉。"));
    m_dateFormat = new QLineEdit(box);
    m_dateFormat->setObjectName(QStringLiteral("visuDateFormat"));
    m_dateFormat->setPlaceholderText(QStringLiteral("MM-dd"));
    m_dateFormat->setToolTip(tr("时间戳列的日期段（Qt 格式串）；空 = 不显示日期。"));
    m_timeFormat = new QLineEdit(box);
    m_timeFormat->setObjectName(QStringLiteral("visuTimeFormat"));
    m_timeFormat->setPlaceholderText(QStringLiteral("HH:mm:ss"));
    m_timeFormat->setToolTip(tr("时间戳列的时间段（Qt 格式串）；空 = 不显示时间。"));
    // ---- 图片元素（类型 = image）----
    m_image = new QComboBox(box);
    m_image->setObjectName(QStringLiteral("visuImage"));
    m_image->setMinimumWidth(120);
    m_imageMode = new QComboBox(box);
    m_imageMode->setObjectName(QStringLiteral("visuImageMode"));
    m_imageMode->addItem(tr("拉伸"), 0);
    m_imageMode->addItem(tr("居中"), 1);
    m_imageMode->addItem(tr("平铺"), 2);
    m_imageMode->addItem(tr("等比适应"), 3);
    m_imageImport = new QPushButton(tr("导入…"), box);
    m_imageImport->setObjectName(QStringLiteral("visuImageImport"));
    m_imageImport->setToolTip(
        tr("把图片内嵌进工程（统一转成 PNG；单张上限 1.4 MB 的 base64）。"));
    m_imageRemove = new QPushButton(tr("删除"), box);
    m_imageRemove->setObjectName(QStringLiteral("visuImageRemove"));
    m_imageRemove->setToolTip(
        tr("从工程里删掉选中的图片：引用它的元素/页面会一起清掉，不留悬空引用。"));
    m_imageManage = new QPushButton(tr("图片管理…"), box);
    m_imageManage->setObjectName(QStringLiteral("visuImageManage"));
    m_imageManage->setToolTip(tr("打开图片资源管理对话框（预览/批量导入/重命名/删除）。"));
    m_imageNativeSize = new QPushButton(tr("按原图尺寸"), box);
    m_imageNativeSize->setObjectName(QStringLiteral("visuImageNativeSize"));
    m_imageNativeSize->setToolTip(tr("将图片元素的宽高调整为当前图片的原始像素尺寸。"));
    m_imagePressed = new QComboBox(box);
    m_imagePressed->setObjectName(QStringLiteral("visuImagePressed"));
    m_imagePressed->setToolTip(tr("按钮按下或置位态时显示的图片（空 = 沿用常态图或纯色）。"));
    m_imageBox = new QWidget(box);
    auto* imgRow = new QVBoxLayout(m_imageBox);
    imgRow->setContentsMargins(0, 0, 0, 0);
    auto* imgTop = new QHBoxLayout;
    imgTop->setContentsMargins(0, 0, 0, 0);
    imgTop->addWidget(m_image, 1);
    imgTop->addWidget(m_imageMode);
    imgRow->addLayout(imgTop);
    auto* imgBtns = new QHBoxLayout;
    imgBtns->setContentsMargins(0, 0, 0, 0);
    imgBtns->addWidget(m_imageImport);
    imgBtns->addWidget(m_imageRemove);
    imgBtns->addWidget(m_imageManage);
    imgBtns->addWidget(m_imageNativeSize);
    imgBtns->addStretch(1);
    imgRow->addLayout(imgBtns);
    // ---- 按钮动作与趋势窗口 ----
    m_buttonToggle = new QCheckBox(tr("点击翻转（不勾 = 按下置位 / 释放复位）"), box);
    m_buttonToggle->setObjectName(QStringLiteral("visuButtonToggle"));
    m_jumpPage = new QComboBox(box);
    m_jumpPage->setObjectName(QStringLiteral("visuButtonPage"));
    m_jumpPage->setToolTip(tr("点击按钮后切换到这个画面（「（不跳转）」= 只写变量）。"));
    m_trendWindow = new QSpinBox(box);
    m_trendWindow->setObjectName(QStringLiteral("visuTrendWindow"));
    m_trendWindow->setRange(5, 3600);
    m_trendWindow->setSuffix(tr(" s"));
    m_trendWindow->setToolTip(tr("趋势的滑动时间窗口（只保留这段时间内的采样点）。"));
    m_trendVars = new QLineEdit(box);
    m_trendVars->setObjectName(QStringLiteral("visuTrendVars"));
    m_trendVars->setPlaceholderText(tr("附加曲线变量（逗号分隔，空 = 单曲线）"));
    m_trendVars->setToolTip(tr("多曲线趋势：逗号分隔附加变量名（主曲线仍用上方绑定变量）。"));
    m_alarmColumnsBox = new QGroupBox(tr("列（顺序 = 显示顺序）"), box);
    auto* colBox = new QVBoxLayout(m_alarmColumnsBox);
    m_alarmColumns = new QTableWidget(0, 6, m_alarmColumnsBox);
    m_alarmColumns->setObjectName(QStringLiteral("visuAlarmColumns"));
    m_alarmColumns->setHorizontalHeaderLabels({tr("类型"), tr("标题"), tr("宽"), tr("对齐"),
                                               tr("颜色"), tr("消息#")});
    m_alarmColumns->verticalHeader()->setVisible(false);
    m_alarmColumns->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_alarmColumns->setColumnWidth(0, 96);
    m_alarmColumns->setColumnWidth(1, 58);
    m_alarmColumns->setColumnWidth(2, 46);
    m_alarmColumns->setColumnWidth(3, 52);
    m_alarmColumns->setColumnWidth(4, 56);
    m_alarmColumns->setColumnWidth(5, 48);
    m_alarmColumns->horizontalHeader()->setStretchLastSection(true);
    m_alarmColumns->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_alarmColumns->setSelectionMode(QAbstractItemView::SingleSelection);
    m_alarmColumns->setFixedHeight(118);
    colBox->addWidget(m_alarmColumns);
    auto* colBtns = new QHBoxLayout;
    auto* colAdd = new QPushButton(tr("添加"), m_alarmColumnsBox);
    colAdd->setObjectName(QStringLiteral("visuAlarmColumnAdd"));
    auto* colDel = new QPushButton(tr("删除"), m_alarmColumnsBox);
    colDel->setObjectName(QStringLiteral("visuAlarmColumnRemove"));
    auto* colUp = new QPushButton(tr("上移"), m_alarmColumnsBox);
    colUp->setObjectName(QStringLiteral("visuAlarmColumnUp"));
    auto* colDown = new QPushButton(tr("下移"), m_alarmColumnsBox);
    colDown->setObjectName(QStringLiteral("visuAlarmColumnDown"));
    auto* colReset = new QPushButton(tr("恢复默认"), m_alarmColumnsBox);
    colReset->setObjectName(QStringLiteral("visuAlarmColumnReset"));
    for (QPushButton* b : {colAdd, colDel, colUp, colDown}) b->setMaximumWidth(52);
    colBtns->addWidget(colAdd);
    colBtns->addWidget(colDel);
    colBtns->addWidget(colUp);
    colBtns->addWidget(colDown);
    colBtns->addWidget(colReset);
    colBox->addLayout(colBtns);
    m_text->setToolTip(tr("报警表/横幅里作为标题或前缀。"));
    form->addRow(tr("文字 / 单位"), m_text);
    form->addRow(tr("绑定变量"), m_var);
    form->addRow(tr("报警组过滤"), m_alarmFilter);
    form->addRow(tr("报警数据"), m_alarmMode);
    form->addRow(tr("横幅筛选"), m_bannerCriterion);
    form->addRow(tr("报警类"), m_alarmClasses);
    form->addRow(tr("优先级"), m_alarmPrioBox);
    form->addRow(tr("排序列变量"), m_alarmSortColumnVar);
    form->addRow(tr("排序方向变量"), m_alarmSortDirVar);
    form->addRow(tr("行表头"), m_showRowHeader);
    form->addRow(tr("行表头宽"), m_rowHeaderWidth);
    form->addRow(tr("列标题"), m_showColumnHeader);
    form->addRow(tr("行高"), m_rowHeight);
    form->addRow(tr("滚动条"), m_scrollBarSize);
    form->addRow(tr("消息换行"), m_wrapMessages);
    form->addRow(tr("日期格式"), m_dateFormat);
    form->addRow(tr("时间格式"), m_timeFormat);
    form->addRow(tr("图片"), m_imageBox);
    form->addRow(tr("按下图片"), m_imagePressed);
    form->addRow(tr("按钮动作"), m_buttonToggle);
    form->addRow(tr("跳转画面"), m_jumpPage);
    form->addRow(tr("趋势窗口"), m_trendWindow);
    form->addRow(tr("附加曲线"), m_trendVars);
    form->addRow(m_alarmColumnsBox);
    form->addRow(tr("X"), m_x);
    form->addRow(tr("Y"), m_y);
    form->addRow(tr("宽"), m_w);
    form->addRow(tr("高"), m_h);
    form->addRow(tr("层级"), m_zBox);
    form->addRow(tr("旋转"), m_rotation);
    form->addRow(tr("锁定"), m_locked);
    form->addRow(tr("隐藏变量"), m_invisibleVar);
    form->addRow(tr("闪烁变量"), m_blinkVar);
    form->addRow(tr("变色变量"), m_colorVar);
    form->addRow(tr("禁用变量"), m_disableVar);
    form->addRow(tr("X偏移变量"), m_xOffsetVar);
    form->addRow(tr("Y偏移变量"), m_yOffsetVar);
    form->addRow(tr("字号"), m_fontSize);
    form->addRow(tr("字重"), m_fontBold);
    form->addRow(tr("对齐"), m_textAlign);
    form->addRow(tr("悬停提示"), m_tooltip);
    form->addRow(tr("数值格式"), m_format);
    form->addRow(tr("前景色"), m_fgColor);
    form->addRow(tr("背景色"), m_bgColor);
    form->addRow(tr("线宽"), m_borderWidth);
    form->addRow(tr("线型"), m_borderStyle);
    form->addRow(tr("圆角"), m_cornerRadius);
    form->addRow(tr("量程下限"), m_min);
    form->addRow(tr("量程上限"), m_max);
    form->addRow(tr("颜色"), m_color);
    // 属性行变多后给右侧面板加滚动条，放进可拖动分栏避免固定 300px 挤压列配置表。
    auto* rightSplitter = new QSplitter(Qt::Vertical, splitter);
    rightSplitter->setChildrenCollapsible(false);

    auto* outlineBox = new QGroupBox(tr("元素列表（从上到下）"), rightSplitter);
    auto* outlineLay = new QVBoxLayout(outlineBox);
    outlineLay->setContentsMargins(6, 6, 6, 6);
    outlineLay->setSpacing(4);
    m_elementFilter = new QLineEdit(outlineBox);
    m_elementFilter->setObjectName(QStringLiteral("visuElementFilter"));
    m_elementFilter->setPlaceholderText(tr("搜索类型 / 文字 / 变量 / 组…"));
    m_elementFilter->setClearButtonEnabled(true);
    m_elementList = new QListWidget(outlineBox);
    m_elementList->setObjectName(QStringLiteral("visuElementList"));
    m_elementList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_elementList->setMinimumHeight(110);
    outlineLay->addWidget(m_elementFilter);
    outlineLay->addWidget(m_elementList, 1);

    auto* propScroll = new QScrollArea(rightSplitter);
    propScroll->setWidgetResizable(true);
    propScroll->setFrameShape(QFrame::NoFrame);
    propScroll->setMinimumWidth(300);
    propScroll->setWidget(box);
    rightSplitter->addWidget(outlineBox);
    rightSplitter->addWidget(propScroll);
    rightSplitter->setStretchFactor(0, 0);
    rightSplitter->setStretchFactor(1, 1);
    rightSplitter->setSizes({180, 440});

    splitter->addWidget(leftPane);
    splitter->addWidget(rightSplitter);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    splitter->setSizes({760, 360});

    connect(m_elementFilter, &QLineEdit::textChanged, this,
            [this](const QString&) { refreshElementList(); });
    connect(m_elementList, &QListWidget::itemSelectionChanged, this, [this] {
        if (m_syncingElementList || m_cfg.pages.empty()) return;
        const auto items = m_elementList->selectedItems();
        QSet<int> sel;
        int primary = -1;
        const int n = static_cast<int>(Page().elements.size());
        for (QListWidgetItem* item : items) {
            const int idx = item->data(Qt::UserRole).toInt();
            if (idx >= 0 && idx < n) {
                sel.insert(idx);
                primary = idx;
            }
        }
        if (QListWidgetItem* cur = m_elementList->currentItem(); cur != nullptr) {
            const int cidx = cur->data(Qt::UserRole).toInt();
            if (sel.contains(cidx)) primary = cidx;
        }
        m_selected = primary;
        m_canvas->setSelectedIndices(sel, primary);
        refreshProperties();
    });
    connect(m_elementList, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem*) {
                if (m_text != nullptr && m_text->isEnabled()) {
                    m_text->setFocus();
                    m_text->selectAll();
                } else if (m_var != nullptr && m_var->isEnabled()) {
                    m_var->setFocus();
                    m_var->selectAll();
                }
            });

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    left->addWidget(m_status);

    m_poll = new QTimer(this);
    m_poll->setInterval(500);
    connect(m_poll, &QTimer::timeout, this, [this] {
        if (!isVisible()) return;
        m_canvas->toggleBlinkPhase();
        pollValues();
    });

    connect(addBtn, &QPushButton::clicked, this, [this] { addElement(); });
    connect(delBtn, &QPushButton::clicked, this, [this] { removeElement(); });
    connect(addPageBtn, &QPushButton::clicked, this, [this] { addPage(); });
    connect(dupPageBtn, &QPushButton::clicked, this, [this] { duplicatePage(); });
    connect(renamePageBtn, &QPushButton::clicked, this, [this] { renamePage(); });
    connect(delPageBtn, &QPushButton::clicked, this, [this] { removePage(); });
    // 页面属性即时写回；尺寸太小装不下元素时由校验拒绝（状态栏点名）。
    connect(m_pageW, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageH, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageBg, &QLineEdit::textChanged, this,
            [this](const QString&) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageBgPick, &QPushButton::clicked, this, [this] {
        QColor current(QString::fromStdString(Page().background));
        if (!current.isValid()) current = palette().color(QPalette::Base);
        const QColor picked = QColorDialog::getColor(current, this, tr("画面背景色"));
        if (!picked.isValid()) return;
        m_pageBg->setText(picked.name());   // textChanged → applyPageProperties
    });
    connect(m_pageBg2, &QLineEdit::textChanged, this,
            [this](const QString&) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageBg2Pick, &QPushButton::clicked, this, [this] {
        QColor current(QString::fromStdString(Page().background2));
        if (!current.isValid()) current = palette().color(QPalette::Base);
        const QColor picked = QColorDialog::getColor(current, this, tr("渐变第二色"));
        if (!picked.isValid()) return;
        m_pageBg2->setText(picked.name());   // textChanged → applyPageProperties
    });
    connect(m_pageGradient, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageShowGrid, &QCheckBox::toggled, this, [this](bool) {
        if (!m_loading) applyPageProperties();
    });
    connect(m_pageGridSize, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_snapGrid, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setSnapToGrid(on);
    });
    connect(m_zoomCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                const double z = m_zoomCombo->currentData().toDouble();
                if (z > 0.0) m_canvas->setZoom(z);
            });
    connect(m_canvas, &HmiCanvas::zoomChanged, this, [this](double z) {
        if (m_zoomCombo == nullptr) return;
        QSignalBlocker blocker(m_zoomCombo);
        for (int i = 0; i < m_zoomCombo->count(); ++i) {
            if (std::abs(m_zoomCombo->itemData(i).toDouble() - z) < 0.01) {
                m_zoomCombo->setCurrentIndex(i);
                return;
            }
        }
    });
    connect(m_pageBgImage, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageBgImageMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) applyPageProperties();
            });
    connect(m_pageLanguage, &QComboBox::currentTextChanged, this, [this](const QString&) {
        if (m_loading) return;
        applyPageProperties();
        if (m_live != nullptr && m_live->isChecked()) pollAlarms();
    });
    connect(m_pages, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_loading) return;
                if (index < 0 || index >= static_cast<int>(m_cfg.pages.size())) return;
                m_page = index;
                m_selected = -1;
                m_canvas->setPage(Page());
                m_canvas->setSelected(-1);
                refreshProperties();
                updatePageHint();
                setStatus(tr("画面「%1」· %2 个元素")
                              .arg(QString::fromStdString(Page().name))
                              .arg(Page().elements.size()),
                          false);
            });
    connect(m_live, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setEditing(!on);
        if (on) {
            m_poll->start();
            pollValues();
        } else {
            m_poll->stop();
            m_varsBusy = false;
            m_alarmsBusy = false;
            m_canvas->setValues(QHash<QString, double>{}, QSet<QString>{});
            m_canvas->setAlarmData({}, {}, false);
            setStatus(tr("已退出在线预览"), false);
        }
    });
    connect(m_canvas, &HmiCanvas::elementSelected, this, [this](int index) {
        m_selected = index;
        refreshProperties();
    });
    connect(m_canvas, &HmiCanvas::elementMoved, this, [this](int index, const QRect& r) {
        if (index < 0 || index >= static_cast<int>(Page().elements.size())) return;
        HmiElement& e = Page().elements[std::size_t(index)];
        e.x = r.x();
        e.y = r.y();
        e.w = std::max(8, r.width());
        e.h = std::max(8, r.height());
        m_canvas->setPage(Page());
        refreshProperties();
        commit();
    });
    connect(m_canvas, &HmiCanvas::elementsMoved, this,
            [this](const QHash<int, QPoint>& positions) {
                if (positions.isEmpty()) return;
                HmiPage& page = Page();
                const QSet<int> sel = m_canvas->SelectedIndices();
                bool changed = false;
                for (auto it = positions.constBegin(); it != positions.constEnd(); ++it) {
                    const int idx = it.key();
                    if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
                    HmiElement& e = page.elements[std::size_t(idx)];
                    const int nx = std::clamp(it.value().x(), 0, std::max(0, page.width - e.w));
                    const int ny = std::clamp(it.value().y(), 0, std::max(0, page.height - e.h));
                    if (nx != e.x || ny != e.y) {
                        e.x = nx;
                        e.y = ny;
                        changed = true;
                    }
                }
                if (!changed) return;
                m_canvas->setPage(page);
                m_canvas->setSelectedIndices(sel, m_selected);
                refreshProperties();
                commit();
            });
    connect(m_canvas, &HmiCanvas::copyRequested, this, [this] { copyElement(); });
    connect(m_canvas, &HmiCanvas::pasteRequested, this, [this] { pasteElement(); });
    connect(m_canvas, &HmiCanvas::deleteRequested, this, [this] { removeElement(); });
    connect(m_canvas, &HmiCanvas::nudgeRequested, this,
            [this](int dx, int dy) { nudgeSelected(dx, dy); });
    connect(m_canvas, &HmiCanvas::zOrderRequested, this,
            [this](int action) { changeElementZ(action); });
    connect(m_canvas, &HmiCanvas::groupRequested, this, [this] { groupSelected(); });
    connect(m_canvas, &HmiCanvas::ungroupRequested, this, [this] { ungroupSelected(); });
    connect(m_canvas, &HmiCanvas::toggleLockRequested, this, [this] { toggleLockSelected(); });
    connect(m_canvas, &HmiCanvas::buttonClicked, this,
            [this](const QString& var, bool nextValue) {
                if (m_device == nullptr || !m_device->IsConnected()) {
                    setStatus(tr("按钮写值需要在线设备（勾了在线预览也不等于连上了设备）"), true);
                    return;
                }
                QPointer<VisualizationDialog> self(this);
                m_device->RequestSetVars(QJsonObject{{var, nextValue}},
                                         [self](bool ok, const QString& note) {
                                             if (self == nullptr) return;
                                             self->setStatus(note, !ok);
                                         });
            });
    // 两段按钮：按下/释放各写一次（写的是同一个变量）。
    connect(m_canvas, &HmiCanvas::buttonHeld, this,
            [this](const QString& var, bool down) {
                if (m_device == nullptr || !m_device->IsConnected()) {
                    setStatus(tr("按钮写值需要在线设备（勾了在线预览也不等于连上了设备）"), true);
                    return;
                }
                QPointer<VisualizationDialog> self(this);
                m_device->RequestSetVars(QJsonObject{{var, down}},
                                         [self](bool ok, const QString& note) {
                                             if (self == nullptr) return;
                                             self->setStatus(note, !ok);
                                         });
            });
    connect(m_canvas, &HmiCanvas::valueWriteRequested, this,
            [this](const QString& var, double val) {
                if (m_device == nullptr || !m_device->IsConnected()) {
                    setStatus(tr("控件写值需要在线设备（勾了在线预览也不等于连上了设备）"), true);
                    return;
                }
                QPointer<VisualizationDialog> self(this);
                m_device->RequestSetVars(QJsonObject{{var, val}},
                                         [self](bool ok, const QString& note) {
                                             if (self == nullptr) return;
                                             self->setStatus(note, !ok);
                                         });
            });

    // 按钮跳转画面：只是切页，不动工程（编辑期的 m_page 由页面下拉同步）。
    connect(m_canvas, &HmiCanvas::pageJumpRequested, this,
            [this](const QString& page) { jumpToPage(page); });
    // 报警确认：双击一行 = 确认这一条；右键菜单"确认本表全部报警" = all。
    connect(m_canvas, &HmiCanvas::alarmAckRequested, this,
            [this](const QStringList& names) { ackAlarms(names, false); });
    connect(m_canvas, &HmiCanvas::alarmAckAllRequested, this,
            [this] { ackAlarms(QStringList(), true); });

    // Property edits apply immediately; the guard keeps rebuild() from echoing.
    const auto onChange = [this] {
        if (!m_loading) applyProperties();
    };
    connect(m_text, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_var, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_x, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_y, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_w, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_h, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_z, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_rotation, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_locked, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_invisibleVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_blinkVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_colorVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_disableVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_xOffsetVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_yOffsetVar, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_fontSize, QOverload<int>::of(&QSpinBox::valueChanged), this, [onChange](int) { onChange(); });
    connect(m_fontBold, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_textAlign, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [onChange](int) { onChange(); });
    connect(m_tooltip, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_format, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_fgColor, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_bgColor, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_borderWidth, QOverload<int>::of(&QSpinBox::valueChanged), this, [onChange](int) { onChange(); });
    connect(m_borderStyle, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [onChange](int) { onChange(); });
    connect(m_cornerRadius, QOverload<int>::of(&QSpinBox::valueChanged), this, [onChange](int) { onChange(); });
    connect(m_min, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [onChange](double) { onChange(); });
    connect(m_max, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [onChange](double) { onChange(); });
    connect(m_color, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_image, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_imageMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_imagePressed, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_buttonToggle, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_trendWindow, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_trendVars, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_imageImport, &QPushButton::clicked, this, [this] { importImage(); });
    connect(m_imageRemove, &QPushButton::clicked, this, [this] { removeImage(); });
    connect(m_imageManage, &QPushButton::clicked, this, [this] { manageImages(); });
    connect(m_imageNativeSize, &QPushButton::clicked, this, [this] { fitImageToOriginalSize(); });
    connect(m_alarmFilter, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_alarmMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_bannerCriterion, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_jumpPage, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_alarmClasses, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_alarmSortColumnVar, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_alarmSortDirVar, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_showRowHeader, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_rowHeaderWidth, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_showColumnHeader, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_rowHeight, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_scrollBarSize, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_wrapMessages, &QCheckBox::toggled, this, [onChange](bool) { onChange(); });
    connect(m_dateFormat, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_timeFormat, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    // 优先级窗口永远保持"低 <= 高"（校验只是坏存档的兜底）：改一端就收另一端的界。
    connect(m_alarmPrioFrom, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this, onChange](int v) {
                m_alarmPrioTo->setMinimum(v);
                onChange();
            });
    connect(m_alarmPrioTo, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this, onChange](int v) {
                m_alarmPrioFrom->setMaximum(v);
                onChange();
            });
    // 列配置按钮：读回整张表、改一行/一行位置、再整表重填；写回走 applyProperties。
    connect(colAdd, &QPushButton::clicked, this, [this] {
        if (m_alarmColumns == nullptr) return;
        auto cols = columnRows();
        if (cols.size() >= 32) {
            setStatus(tr("列最多 32 个"), true);
            return;
        }
        int pick = -1;
        for (int t = 0; t <= int(ladderapp::HmiAlarmColumnType::LatchVar2) && pick < 0; ++t) {
            bool used = false;
            for (const auto& c : cols) used = used || int(c.type) == t;
            if (!used) pick = t;
        }
        ladderapp::HmiAlarmColumn col;
        if (pick >= 0) {
            col.type = static_cast<ladderapp::HmiAlarmColumnType>(pick);
        } else {
            // 16 种标准列已齐时继续追加「第 n 条消息」列，自动挑下一个未用消息序号（1..32）
            col.type = ladderapp::HmiAlarmColumnType::MessageN;
            int msgIdx = 2;
            for (int k = 1; k <= 32; ++k) {
                bool used = false;
                for (const auto& c : cols) {
                    if (c.type == ladderapp::HmiAlarmColumnType::MessageN && c.messageIndex == k)
                        used = true;
                }
                if (!used) {
                    msgIdx = k;
                    break;
                }
            }
            col.messageIndex = msgIdx;
        }
        cols.push_back(col);
        m_columnsExplicit = true;
        setColumnRows(cols);
        m_alarmColumns->setCurrentCell(m_alarmColumns->rowCount() - 1, 0);
        applyProperties();
    });
    connect(colDel, &QPushButton::clicked, this, [this] {
        const int row = m_alarmColumns->currentRow();
        if (row < 0) {
            setStatus(tr("先选中要删除的列"), true);
            return;
        }
        if (m_alarmColumns->rowCount() <= 1) {
            setStatus(tr("至少保留一列；整表回到默认用「恢复默认」"), true);
            return;
        }
        auto cols = columnRows();
        cols.erase(cols.begin() + row);
        m_columnsExplicit = true;
        setColumnRows(cols);
        m_alarmColumns->setCurrentCell(
            std::min(row, static_cast<int>(cols.size()) - 1), 0);
        applyProperties();
    });
    connect(colUp, &QPushButton::clicked, this, [this] {
        const int row = m_alarmColumns->currentRow();
        if (row <= 0) return;
        auto cols = columnRows();
        std::swap(cols[std::size_t(row)], cols[std::size_t(row - 1)]);
        m_columnsExplicit = true;
        setColumnRows(cols);
        m_alarmColumns->setCurrentCell(row - 1, 0);
        applyProperties();
    });
    connect(colDown, &QPushButton::clicked, this, [this] {
        const int row = m_alarmColumns->currentRow();
        if (row < 0 || row + 1 >= m_alarmColumns->rowCount()) return;
        auto cols = columnRows();
        std::swap(cols[std::size_t(row)], cols[std::size_t(row + 1)]);
        m_columnsExplicit = true;
        setColumnRows(cols);
        m_alarmColumns->setCurrentCell(row + 1, 0);
        applyProperties();
    });
    connect(colReset, &QPushButton::clicked, this, [this] {
        if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size()))
            return;
        m_columnsExplicit = false;
        Page().elements[std::size_t(m_selected)].alarmColumns.clear();
        refreshColumnTable();
        applyProperties();
    });

    rebuild(doc);
}

HmiPage& VisualizationDialog::Page()
{
    if (m_cfg.pages.empty()) {
        HmiPage p;
        m_cfg.pages.push_back(p);
    }
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) m_page = 0;
    return m_cfg.pages[static_cast<std::size_t>(m_page)];
}

void VisualizationDialog::Reload(const ladderapp::ProjectDoc& doc)
{
    rebuild(doc);
}

int VisualizationDialog::ElementCount() const
{
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) return 0;
    return static_cast<int>(m_cfg.pages[static_cast<std::size_t>(m_page)].elements.size());
}

void VisualizationDialog::rebuild(const ladderapp::ProjectDoc& doc)
{
    m_candidates.clear();
    for (const auto& [name, type] : ladderapp::VisibleVarDecls(doc)) {
        Q_UNUSED(type);
        const QString n = QString::fromStdString(name);
        if (!m_candidates.contains(n)) m_candidates << n;
    }
    // 收集工程报警文本列表里的全部语言码，供页面语言下拉选择。
    m_alarmLanguages.clear();
    auto collectLangs = [this](const ladderapp::AlarmTextList& tl) {
        auto addLang = [this](const std::string& s) {
            const QString q = QString::fromStdString(s).trimmed();
            if (!q.isEmpty() && !m_alarmLanguages.contains(q, Qt::CaseInsensitive))
                m_alarmLanguages << q;
        };
        addLang(tl.defaultLanguage);
        for (const auto& l : tl.languages) addLang(l);
    };
    for (const auto& g : doc.alarms.groups) collectLangs(g.textList);
    for (const auto& o : doc.alarms.textLists) collectLangs(o.list);
    m_cfg = doc.visualizations;
    if (m_cfg.pages.empty()) m_cfg.pages.push_back(HmiPage{});  // blank page in memory only
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) m_page = 0;
    m_committedSnap = m_cfg;
    m_undoStack.clear();
    m_redoStack.clear();
    updateUndoButtons();
    refreshPages(m_page);
    m_canvas->setEditing(m_live == nullptr || !m_live->isChecked());
    m_canvas->setAlarmData({}, {}, false);
    setStatus(tr("%1 个元素（修改即写入工程）").arg(Page().elements.size()), false);
}

void VisualizationDialog::updateUndoButtons()
{
    if (m_undoBtn != nullptr) m_undoBtn->setEnabled(!m_undoStack.empty());
    if (m_redoBtn != nullptr) m_redoBtn->setEnabled(!m_redoStack.empty());
}

void VisualizationDialog::applySnapshot(const ladderapp::VisualizationConfig& snap)
{
    m_applyingUndo = true;
    m_cfg = snap;
    if (m_cfg.pages.empty()) m_cfg.pages.push_back(HmiPage{});
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) m_page = 0;
    m_committedSnap = m_cfg;
    refreshPages(m_page);
    m_canvas->setImages(m_cfg.images);
    m_canvas->setPage(Page());
    m_canvas->setSelected(-1);
    refreshProperties();
    updateUndoButtons();
    m_invalid = false;
    emit visualizationChanged(m_cfg);
    m_applyingUndo = false;
}

void VisualizationDialog::Undo()
{
    if (m_undoStack.empty()) return;
    m_redoStack.push_back(m_committedSnap);
    if (m_redoStack.size() > 50) m_redoStack.erase(m_redoStack.begin());
    ladderapp::VisualizationConfig prev = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    applySnapshot(prev);
    setStatus(tr("已撤销上一步修改（剩余可撤销 %1 步）").arg(m_undoStack.size()), false);
}

void VisualizationDialog::Redo()
{
    if (m_redoStack.empty()) return;
    m_undoStack.push_back(m_committedSnap);
    if (m_undoStack.size() > 50) m_undoStack.erase(m_undoStack.begin());
    ladderapp::VisualizationConfig next = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    applySnapshot(next);
    setStatus(tr("已重做修改（剩余可重做 %1 步）").arg(m_redoStack.size()), false);
}

void VisualizationDialog::refreshPages(int select)
{
    m_loading = true;
    m_pages->clear();
    for (const auto& p : m_cfg.pages)
        m_pages->addItem(QString::fromStdString(p.name));
    if (select >= 0 && select < m_pages->count()) m_pages->setCurrentIndex(select);
    m_loading = false;
    m_page = m_pages->currentIndex() >= 0 ? m_pages->currentIndex() : 0;
    m_selected = -1;
    refreshJumpPages();
    m_loading = true;
    m_pageW->setValue(Page().width);
    m_pageH->setValue(Page().height);
    m_pageBg->setText(QString::fromStdString(Page().background));
    m_pageBg2->setText(QString::fromStdString(Page().background2));
    const int gradientIndex = m_pageGradient->findData(Page().gradient);
    m_pageGradient->setCurrentIndex(gradientIndex < 0 ? 0 : gradientIndex);
    m_pageShowGrid->setChecked(Page().showGrid);
    m_pageGridSize->setValue(Page().gridSize);
    refreshImageCombos();
    const int bgImageIndex = m_pageBgImage->findData(
        QString::fromStdString(Page().backgroundImage));
    m_pageBgImage->setCurrentIndex(bgImageIndex < 0 ? 0 : bgImageIndex);
    const int bgModeIndex = m_pageBgImageMode->findData(Page().backgroundImageMode);
    m_pageBgImageMode->setCurrentIndex(bgModeIndex < 0 ? 0 : bgModeIndex);
    if (m_pageLanguage != nullptr) {
        m_pageLanguage->clear();
        m_pageLanguage->addItem(tr("（缺省）"), QString());
        for (const QString& lang : m_alarmLanguages) m_pageLanguage->addItem(lang, lang);
        const QString curLang = QString::fromStdString(Page().language).trimmed();
        if (curLang.isEmpty()) {
            m_pageLanguage->setCurrentIndex(0);
        } else {
            const int lidx = m_pageLanguage->findData(curLang, Qt::MatchFixedString);
            if (lidx >= 0) m_pageLanguage->setCurrentIndex(lidx);
            else m_pageLanguage->setCurrentText(curLang);
        }
    }
    m_loading = false;
    m_canvas->setImages(m_cfg.images);
    m_canvas->setPage(Page());
    m_canvas->setSelected(-1);
    refreshProperties();
    updatePageHint();
}

void VisualizationDialog::applyPageProperties()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    page.width = m_pageW->value();
    page.height = m_pageH->value();
    page.background = m_pageBg->text().trimmed().toStdString();
    page.background2 = m_pageBg2->text().trimmed().toStdString();
    page.gradient = m_pageGradient->currentData().toInt();
    page.showGrid = m_pageShowGrid->isChecked();
    page.gridSize = m_pageGridSize->value();
    page.backgroundImage = m_pageBgImage->currentData().toString().toStdString();
    page.backgroundImageMode = m_pageBgImageMode->currentData().toInt();
    if (m_pageLanguage != nullptr) {
        const QString txt = m_pageLanguage->currentText().trimmed();
        if (txt.isEmpty() || txt == tr("（缺省）")) page.language.clear();
        else page.language = txt.toStdString();
    }
    m_canvas->setPage(page);
    m_canvas->setSelected(m_selected);
    updatePageHint();
    commit();
}

void VisualizationDialog::updatePageHint()
{
    m_pageHint->setText(
        tr("画面「%1」· %2×%3，共 %4 个画面。拖动元素调整位置；页面尺寸/背景在上方改，"
           "元素属性在右侧改。")
            .arg(QString::fromStdString(Page().name))
            .arg(Page().width)
            .arg(Page().height)
            .arg(m_cfg.pages.size()));
}

void VisualizationDialog::addPage()
{
    // Suggest the first free "Page N" so the dialog opens with a usable name.
    int n = static_cast<int>(m_cfg.pages.size()) + 1;
    QString suggestion;
    for (;; ++n) {
        suggestion = tr("Page %1").arg(n);
        bool used = false;
        for (const auto& p : m_cfg.pages) {
            if (QString::fromStdString(p.name).compare(suggestion,
                                                       Qt::CaseInsensitive) == 0) {
                used = true;
                break;
            }
        }
        if (!used) break;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建画面"), tr("画面名："),
                                               QLineEdit::Normal, suggestion, &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    for (const auto& p : m_cfg.pages) {
        if (QString::fromStdString(p.name).compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, tr("新建画面"),
                                 tr("画面「%1」已存在").arg(name));
            return;
        }
    }
    HmiPage page;
    page.name = name.toStdString();
    m_cfg.pages.push_back(page);
    m_page = static_cast<int>(m_cfg.pages.size()) - 1;
    refreshPages(m_page);
    commit();
}

void VisualizationDialog::duplicatePage()
{
    if (m_cfg.pages.empty()) return;
    HmiPage copy = Page();
    const QString base = QString::fromStdString(copy.name).trimmed();
    QString cand;
    for (int n = 1; ; ++n) {
        cand = (n == 1) ? (base + QStringLiteral("_copy"))
                        : QStringLiteral("%1_copy%2").arg(base).arg(n);
        bool used = false;
        for (const auto& p : m_cfg.pages) {
            if (QString::fromStdString(p.name).compare(cand, Qt::CaseInsensitive) == 0) {
                used = true;
                break;
            }
        }
        if (!used) break;
    }
    copy.name = cand.toStdString();
    m_cfg.pages.push_back(std::move(copy));
    m_page = static_cast<int>(m_cfg.pages.size()) - 1;
    refreshPages(m_page);
    commit();
    setStatus(tr("已复制画面为「%1」（%2 个元素）")
                  .arg(cand)
                  .arg(Page().elements.size()),
              false);
}

void VisualizationDialog::renamePage()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QString oldName = QString::fromStdString(page.name);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("重命名画面"), tr("画面名："),
                                               QLineEdit::Normal, oldName, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == oldName) return;
    for (const auto& other : m_cfg.pages) {
        if (&other == &page) continue;
        if (QString::fromStdString(other.name).compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, tr("重命名画面"),
                                 tr("画面「%1」已存在").arg(name));
            return;
        }
    }
    // 改名必须同步所有按钮的跳转目标，否则一次改名就让按钮变成悬空引用（下一拍
    // commit 直接被校验拒绝，现场表现为"改个名就存不进去了"）。
    ladderapp::RenameHmiPage(m_cfg, m_page, name.toStdString());
    refreshPages(m_page);
    refreshProperties();
    commit();
}

void VisualizationDialog::removePage()
{
    if (m_cfg.pages.size() <= 1) {
        setStatus(tr("至少保留一个画面（空表 = 没有可视化）"), true);
        return;
    }
    const QString name = QString::fromStdString(Page().name);
    // 还有按钮跳转过来就不让删：删掉之后那些按钮点了什么都不发生，而"哪个按钮死了"
    // 只能在别的画面里一个个翻。这里点名位置，让用户先去改目标。
    std::vector<std::string> where;
    const int refs = ladderapp::HmiPageIncomingRefs(m_cfg, m_page, &where);
    if (refs > 0) {
        QStringList lines;
        for (size_t i = 0; i < where.size() && i < 8; ++i)
            lines << QString::fromStdString(where[i]);
        if (static_cast<int>(where.size()) > 8) lines << tr("…");
        QMessageBox::warning(
            this, tr("删除画面"),
            tr("画面「%1」还有 %2 个按钮跳转过来，先改掉这些按钮的跳转目标：\n%3")
                .arg(name)
                .arg(refs)
                .arg(lines.join(QStringLiteral("\n"))));
        return;
    }
    if (QMessageBox::question(this, tr("删除画面"),
                              tr("删除画面「%1」及其 %2 个元素？")
                                  .arg(name)
                                  .arg(Page().elements.size())) != QMessageBox::Yes)
        return;
    m_cfg.pages.erase(m_cfg.pages.begin() + m_page);
    if (m_page >= static_cast<int>(m_cfg.pages.size()))
        m_page = static_cast<int>(m_cfg.pages.size()) - 1;
    refreshPages(m_page);
    commit();
}

void VisualizationDialog::refreshJumpPages()
{
    if (m_jumpPage == nullptr) return;
    const QSignalBlocker block(m_jumpPage);
    m_jumpPage->clear();
    m_jumpPage->addItem(tr("（不跳转）"), QString());
    const QString self = QString::fromStdString(Page().name);
    for (const auto& p : m_cfg.pages) {
        const QString n = QString::fromStdString(p.name);
        // 自己跳自己不提供（校验也拒绝）：点了什么都不发生，等于坏按钮。
        if (n.compare(self, Qt::CaseInsensitive) == 0) continue;
        m_jumpPage->addItem(n, n);
    }
}

void VisualizationDialog::refreshElementList()
{
    if (m_elementList == nullptr || m_cfg.pages.empty()) return;
    static const auto typeLabel = [](HmiElementType t) -> QString {
        switch (t) {
            case HmiElementType::Label:       return QObject::tr("标签");
            case HmiElementType::Lamp:        return QObject::tr("指示灯");
            case HmiElementType::Button:      return QObject::tr("按钮");
            case HmiElementType::Numeric:     return QObject::tr("数值");
            case HmiElementType::Bar:         return QObject::tr("棒图");
            case HmiElementType::AlarmTable:  return QObject::tr("报警表");
            case HmiElementType::AlarmBanner: return QObject::tr("报警横幅");
            case HmiElementType::Image:       return QObject::tr("图片");
            case HmiElementType::Trend:       return QObject::tr("趋势");
            case HmiElementType::Input:       return QObject::tr("数值输入");
            case HmiElementType::Slider:      return QObject::tr("滑块");
            case HmiElementType::Switch:      return QObject::tr("开关");
            case HmiElementType::Combo:       return QObject::tr("下拉选择");
            case HmiElementType::GroupBox:    return QObject::tr("分组框");
            case HmiElementType::Gauge:       return QObject::tr("仪表盘");
        case HmiElementType::Rectangle:   return QObject::tr("矩形");
        case HmiElementType::Ellipse:     return QObject::tr("椭圆");
        case HmiElementType::Line:        return QObject::tr("线段");
        }
        return QObject::tr("元素");
    };
    const bool prevSync = m_syncingElementList;
    m_syncingElementList = true;
    QSignalBlocker blocker(m_elementList);
    m_elementList->clear();
    const HmiPage& page = Page();
    const QString filter = m_elementFilter != nullptr
                               ? m_elementFilter->text().trimmed().toLower()
                               : QString();
    const QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    const std::vector<int> order = ladderapp::HmiDrawOrder(page.elements);
    // 逆绘制序展示：最顶层元素排在列表最上面（与 CODESYS Element List 口径一致）
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        const int idx = *it;
        if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
        const HmiElement& e = page.elements[std::size_t(idx)];
        const QString tName = typeLabel(e.type);
        const QString text = QString::fromStdString(e.text);
        const QString var = QString::fromStdString(e.var);
        const QString grp = QString::fromStdString(e.groupId);
        QString label = QStringLiteral("[%1] ").arg(tName);
        if (!text.isEmpty()) label += text;
        else if (!var.isEmpty()) label += var;
        else label += QStringLiteral("#%1").arg(idx + 1);
        if (!var.isEmpty() && !text.isEmpty()) label += QStringLiteral(" (%1)").arg(var);
        if (!grp.isEmpty()) label += QStringLiteral(" [%1]").arg(grp);
        if (e.locked) label += QStringLiteral(" [锁]");
        if (e.z != 0) label += QStringLiteral(" Z:%1").arg(e.z);
        if (!filter.isEmpty() && !label.toLower().contains(filter)) continue;
        auto* item = new QListWidgetItem(label, m_elementList);
        item->setData(Qt::UserRole, idx);
        if (sel.contains(idx)) item->setSelected(true);
    }
    m_syncingElementList = prevSync;
}

void VisualizationDialog::refreshProperties()
{
    m_loading = true;
    refreshElementList();
    const bool has = m_selected >= 0 &&
                     m_selected < static_cast<int>(Page().elements.size());
    const HmiElementType type =
        has ? Page().elements[std::size_t(m_selected)].type : HmiElementType::Label;
    const bool alarm = has && IsAlarmHmiElement(type);
    const bool bar = has && type == HmiElementType::Bar;
    const bool table = has && type == HmiElementType::AlarmTable;
    const bool imageEl = has && type == HmiElementType::Image;
    const bool button = has && type == HmiElementType::Button;
    const bool trend = has && type == HmiElementType::Trend;
    const bool inputEl = has && type == HmiElementType::Input;
    const bool slider = has && type == HmiElementType::Slider;
    const bool sw = has && type == HmiElementType::Switch;
    const bool groupBox = has && type == HmiElementType::GroupBox;
    const bool gauge = has && type == HmiElementType::Gauge;
    const bool shape = has && ladderapp::IsShapeHmiElement(type);
    const bool usesVar = has && !alarm && type != HmiElementType::Label &&
                         type != HmiElementType::Image && !groupBox && !shape;
    const bool usesColor = has && (type == HmiElementType::Lamp ||
                                   type == HmiElementType::Button || bar || trend || slider || sw || gauge || shape);
    const bool usesRange = bar || trend || slider || inputEl || gauge;
    for (QWidget* w : {static_cast<QWidget*>(m_text), static_cast<QWidget*>(m_x),
                       static_cast<QWidget*>(m_y), static_cast<QWidget*>(m_w),
                       static_cast<QWidget*>(m_h)})
        w->setEnabled(has);
    m_var->setEnabled(usesVar);
    m_min->setEnabled(usesRange);
    m_max->setEnabled(usesRange);
    m_color->setEnabled(usesColor);
    m_z->setEnabled(has);
    m_zBox->setEnabled(has);
    // 报警表/横幅不旋转（画布会忽略），面板上直接禁掉，免得填了不生效。
    m_rotation->setEnabled(has && !alarm);
    m_locked->setEnabled(has);
    m_invisibleVar->setEnabled(has);
    m_blinkVar->setEnabled(has);
    m_colorVar->setEnabled(has);
    m_disableVar->setEnabled(has);
    m_xOffsetVar->setEnabled(has);
    m_yOffsetVar->setEnabled(has);
    m_fontSize->setEnabled(has);
    m_fontBold->setEnabled(has);
    m_textAlign->setEnabled(has);
    m_tooltip->setEnabled(has);
    m_format->setEnabled(has);
    m_fgColor->setEnabled(has);
    m_bgColor->setEnabled(has);
    const bool rectShape = has && type == HmiElementType::Rectangle;
    m_borderWidth->setEnabled(shape);
    m_borderStyle->setEnabled(shape);
    m_cornerRadius->setEnabled(rectShape);
    m_alarmFilter->setEnabled(alarm);
    m_alarmMode->setEnabled(alarm);
    m_bannerCriterion->setEnabled(has && type == HmiElementType::AlarmBanner);
    m_alarmClasses->setEnabled(table);
    m_alarmPrioFrom->setEnabled(table);
    m_alarmPrioTo->setEnabled(table);
    m_alarmSortColumnVar->setEnabled(table);
    m_alarmSortDirVar->setEnabled(table);
    m_showRowHeader->setEnabled(table);
    m_rowHeaderWidth->setEnabled(table);
    m_showColumnHeader->setEnabled(table);
    m_rowHeight->setEnabled(table);
    m_scrollBarSize->setEnabled(table);
    m_wrapMessages->setEnabled(table);
    m_dateFormat->setEnabled(table);
    m_timeFormat->setEnabled(table);
    m_alarmColumnsBox->setEnabled(table);
    m_imageBox->setEnabled(imageEl || button);
    m_imageMode->setEnabled(imageEl);
    m_imageNativeSize->setEnabled(imageEl);
    m_imagePressed->setEnabled(button);
    m_buttonToggle->setEnabled(button);
    m_jumpPage->setEnabled(button);
    m_trendWindow->setEnabled(trend);
    m_trendVars->setEnabled(trend);
    if (m_form != nullptr) {
        m_form->setRowVisible(m_var, usesVar);
        m_form->setRowVisible(m_min, usesRange);
        m_form->setRowVisible(m_max, usesRange);
        m_form->setRowVisible(m_color, usesColor);
        m_form->setRowVisible(m_borderWidth, shape);
        m_form->setRowVisible(m_borderStyle, shape);
        m_form->setRowVisible(m_cornerRadius, rectShape);
        m_form->setRowVisible(m_imageBox, imageEl || button);
        m_form->setRowVisible(m_imagePressed, button);
        m_form->setRowVisible(m_buttonToggle, button);
        m_form->setRowVisible(m_jumpPage, button);
        m_form->setRowVisible(m_trendWindow, trend);
        m_form->setRowVisible(m_trendVars, trend);
        m_form->setRowVisible(m_alarmFilter, alarm);
        m_form->setRowVisible(m_alarmMode, alarm);
        m_form->setRowVisible(m_bannerCriterion, has && type == HmiElementType::AlarmBanner);
        m_form->setRowVisible(m_alarmClasses, table);
        m_form->setRowVisible(m_alarmPrioBox, table);
        m_form->setRowVisible(m_alarmSortColumnVar, table);
        m_form->setRowVisible(m_alarmSortDirVar, table);
        m_form->setRowVisible(m_showRowHeader, table);
        m_form->setRowVisible(m_rowHeaderWidth, table);
        m_form->setRowVisible(m_showColumnHeader, table);
        m_form->setRowVisible(m_rowHeight, table);
        m_form->setRowVisible(m_scrollBarSize, table);
        m_form->setRowVisible(m_wrapMessages, table);
        m_form->setRowVisible(m_dateFormat, table);
        m_form->setRowVisible(m_timeFormat, table);
        m_form->setRowVisible(m_alarmColumnsBox, table);
    }
    if (has) {
        const HmiElement& e = Page().elements[std::size_t(m_selected)];
        m_text->setText(QString::fromStdString(e.text));
        m_var->setText(QString::fromStdString(e.var));
        m_x->setValue(e.x);
        m_y->setValue(e.y);
        m_w->setValue(e.w);
        m_h->setValue(e.h);
        m_z->setValue(e.z);
        const int rotIndex = m_rotation->findData(e.rotation);
        m_rotation->setCurrentIndex(rotIndex < 0 ? 0 : rotIndex);
        m_locked->setChecked(e.locked);
        m_invisibleVar->setText(QString::fromStdString(e.invisibleVar));
        m_blinkVar->setText(QString::fromStdString(e.blinkVar));
        m_colorVar->setText(QString::fromStdString(e.colorVar));
        m_disableVar->setText(QString::fromStdString(e.disableVar));
        m_xOffsetVar->setText(QString::fromStdString(e.xOffsetVar));
        m_yOffsetVar->setText(QString::fromStdString(e.yOffsetVar));
        m_fontSize->setValue(e.fontSize);
        m_fontBold->setChecked(e.fontBold);
        const int taIdx = m_textAlign->findData(e.textAlign);
        m_textAlign->setCurrentIndex(taIdx < 0 ? 0 : taIdx);
        m_tooltip->setText(QString::fromStdString(e.tooltip));
        m_format->setText(QString::fromStdString(e.format));
        m_fgColor->setText(QString::fromStdString(e.fgColor));
        m_bgColor->setText(QString::fromStdString(e.bgColor));
        m_borderWidth->setValue(std::clamp(e.borderWidth, 0, 12));
        const int bsIdx = m_borderStyle->findData(e.borderStyle);
        m_borderStyle->setCurrentIndex(bsIdx < 0 ? 0 : bsIdx);
        m_cornerRadius->setValue(std::clamp(e.cornerRadius, 0, 40));
        m_min->setValue(e.min);
        m_max->setValue(e.max);
        m_color->setCurrentIndex(std::clamp(e.color, 0, 3));
        if (imageEl || button) {
            const int idx = m_image->findData(QString::fromStdString(e.image));
            m_image->setCurrentIndex(idx < 0 ? 0 : idx);
            const int mode = m_imageMode->findData(e.imageMode);
            m_imageMode->setCurrentIndex(mode < 0 ? 0 : mode);
        }
        if (button) {
            const int pidx = m_imagePressed->findData(QString::fromStdString(e.imagePressed));
            m_imagePressed->setCurrentIndex(pidx < 0 ? 0 : pidx);
            m_buttonToggle->setChecked(e.buttonToggle);
            const QString target = QString::fromStdString(e.page);
            int idx = m_jumpPage->findData(target);
            if (idx < 0 && !target.isEmpty()) {
                m_jumpPage->addItem(target, target);
                idx = m_jumpPage->count() - 1;
            }
            m_jumpPage->setCurrentIndex(idx < 0 ? 0 : idx);
        }
        if (trend) {
            m_trendWindow->setValue(std::clamp(e.trendWindow, 5, 3600));
            QStringList tvs;
            for (const std::string& s : e.trendVars) tvs << QString::fromStdString(s);
            m_trendVars->setText(tvs.join(QStringLiteral(", ")));
        }
        if (alarm) {
            m_alarmFilter->setText(QString::fromStdString(e.alarmFilter));
            const int mode = m_alarmMode->findData(e.alarmHistory ? 1 : 0);
            m_alarmMode->setCurrentIndex(mode < 0 ? 0 : mode);
            const int criterion =
                m_bannerCriterion->findData(int(e.bannerCriterion));
            m_bannerCriterion->setCurrentIndex(criterion < 0 ? 0 : criterion);
        }
        if (table) {
            QStringList classes;
            for (const std::string& c : e.alarmClasses)
                classes << QString::fromStdString(c);
            m_alarmClasses->setText(classes.join(QStringLiteral(", ")));
            // 先放开两端的界再填值：上一张元素留下的界会把这一张的值夹掉。
            m_alarmPrioFrom->setRange(0, 255);
            m_alarmPrioTo->setRange(0, 255);
            m_alarmPrioFrom->setValue(e.alarmPriorityFrom);
            m_alarmPrioTo->setValue(e.alarmPriorityTo);
            m_alarmSortColumnVar->setText(QString::fromStdString(e.alarmSortColumnVar));
            m_alarmSortDirVar->setText(QString::fromStdString(e.alarmSortDirVar));
            m_showRowHeader->setChecked(e.showRowHeader);
            m_rowHeaderWidth->setValue(e.rowHeaderWidth);
            m_showColumnHeader->setChecked(e.showColumnHeader);
            m_rowHeight->setValue(e.rowHeight);
            m_scrollBarSize->setValue(e.scrollBarSize);
            m_wrapMessages->setChecked(e.wrapMessages);
            m_dateFormat->setText(QString::fromStdString(e.dateFormat));
            m_timeFormat->setText(QString::fromStdString(e.timeFormat));
        }
    } else {
        m_alarmColumns->setRowCount(0);
    }
    refreshColumnTable();
    m_loading = false;
}

void VisualizationDialog::alignSelected(ladderapp::HmiPageAlign how)
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.size() >= 2) {
        int minX = INT_MAX, minY = INT_MAX, maxR = INT_MIN, maxB = INT_MIN;
        bool anyUnlocked = false;
        for (int idx : sel) {
            if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
            const HmiElement& e = page.elements[std::size_t(idx)];
            if (!e.locked) anyUnlocked = true;
            minX = std::min(minX, e.x);
            minY = std::min(minY, e.y);
            maxR = std::max(maxR, e.x + e.w);
            maxB = std::max(maxB, e.y + e.h);
        }
        if (!anyUnlocked) {
            setStatus(tr("选中的元素已锁定，请先解锁"), true);
            return;
        }
        if (minX <= maxR && minY <= maxB) {
            for (int idx : sel) {
                if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
                HmiElement& e = page.elements[std::size_t(idx)];
                if (e.locked) continue;
                switch (how) {
                    case ladderapp::HmiPageAlign::Left:    e.x = minX; break;
                    case ladderapp::HmiPageAlign::Right:   e.x = maxR - e.w; break;
                    case ladderapp::HmiPageAlign::CenterH: e.x = (minX + maxR - e.w) / 2; break;
                    case ladderapp::HmiPageAlign::Top:     e.y = minY; break;
                    case ladderapp::HmiPageAlign::Bottom:  e.y = maxB - e.h; break;
                    case ladderapp::HmiPageAlign::CenterV: e.y = (minY + maxB - e.h) / 2; break;
                }
                e.x = std::clamp(e.x, 0, std::max(0, page.width - e.w));
                e.y = std::clamp(e.y, 0, std::max(0, page.height - e.h));
            }
            m_canvas->setPage(page);
            m_canvas->setSelectedIndices(sel, m_selected);
            refreshProperties();
            commit();
            return;
        }
    }
    if (m_selected < 0 || m_selected >= static_cast<int>(page.elements.size())) {
        setStatus(tr("先在画布上选中一个或多个元素（Ctrl+点击可多选）"), true);
        return;
    }
    if (page.elements[std::size_t(m_selected)].locked) {
        setStatus(tr("选中的元素已锁定，请先解锁"), true);
        return;
    }
    ladderapp::HmiAlignElement(page.elements[std::size_t(m_selected)], how, page.width,
                               page.height);
    m_canvas->setPage(page);
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::distributeSelected(bool horizontal)
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    std::vector<int> indices;
    indices.reserve(static_cast<std::size_t>(sel.size()));
    for (int idx : sel) {
        if (idx >= 0 && idx < static_cast<int>(page.elements.size())) indices.push_back(idx);
    }
    if (indices.size() < 3) {
        setStatus(tr("等距分布需要至少选中 3 个元素（Ctrl+点击可多选）"), true);
        return;
    }
    std::sort(indices.begin(), indices.end(), [&](int a, int b) {
        const auto& ea = page.elements[std::size_t(a)];
        const auto& eb = page.elements[std::size_t(b)];
        return horizontal ? (ea.x < eb.x) : (ea.y < eb.y);
    });
    const auto& first = page.elements[std::size_t(indices.front())];
    const auto& last = page.elements[std::size_t(indices.back())];
    const int startEdge = horizontal ? first.x : first.y;
    const int endEdge = horizontal ? (last.x + last.w) : (last.y + last.h);
    int totalSpan = 0;
    for (int idx : indices) {
        totalSpan += horizontal ? page.elements[std::size_t(idx)].w
                                : page.elements[std::size_t(idx)].h;
    }
    const double gap = static_cast<double>(endEdge - startEdge - totalSpan) /
                       static_cast<double>(indices.size() - 1);
    double cursor = static_cast<double>(startEdge) +
                    static_cast<double>(horizontal ? first.w : first.h) + gap;
    for (std::size_t k = 1; k + 1 < indices.size(); ++k) {
        HmiElement& e = page.elements[std::size_t(indices[k])];
        if (horizontal) {
            e.x = std::clamp(static_cast<int>(std::lround(cursor)), 0,
                             std::max(0, page.width - e.w));
            cursor += e.w + gap;
        } else {
            e.y = std::clamp(static_cast<int>(std::lround(cursor)), 0,
                             std::max(0, page.height - e.h));
            cursor += e.h + gap;
        }
    }
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::matchSelectedSize(bool width)
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.size() < 2 || m_selected < 0 ||
        m_selected >= static_cast<int>(page.elements.size())) {
        setStatus(tr("统一尺寸需要至少选中 2 个元素（Ctrl+点击可多选）"), true);
        return;
    }
    const HmiElement& primary = page.elements[std::size_t(m_selected)];
    const int target = width ? primary.w : primary.h;
    for (int idx : sel) {
        if (idx < 0 || idx >= static_cast<int>(page.elements.size()) || idx == m_selected)
            continue;
        HmiElement& e = page.elements[std::size_t(idx)];
        if (e.locked) continue;
        if (width) {
            e.w = std::clamp(target, 16, std::max(16, page.width));
            e.x = std::clamp(e.x, 0, std::max(0, page.width - e.w));
        } else {
            e.h = std::clamp(target, 16, std::max(16, page.height));
            e.y = std::clamp(e.y, 0, std::max(0, page.height - e.h));
        }
    }
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::groupSelected()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    std::vector<int> indices;
    for (int idx : sel) {
        if (idx >= 0 && idx < static_cast<int>(page.elements.size())) indices.push_back(idx);
    }
    if (indices.size() < 2) {
        setStatus(tr("成组需要至少选中 2 个元素（框选或 Ctrl+点击）"), true);
        return;
    }
    QSet<QString> used;
    for (const auto& e : page.elements) {
        if (!e.groupId.empty()) used.insert(QString::fromStdString(e.groupId));
    }
    int seq = 1;
    std::string gid;
    for (;; ++seq) {
        const QString cand = QStringLiteral("grp_%1").arg(seq);
        if (!used.contains(cand)) {
            gid = cand.toStdString();
            break;
        }
    }
    for (int idx : indices) page.elements[std::size_t(idx)].groupId = gid;
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
    setStatus(tr("已将 %1 个元素编组（%2）")
                  .arg(indices.size())
                  .arg(QString::fromStdString(gid)),
              false);
}

void VisualizationDialog::ungroupSelected()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.isEmpty() && m_selected >= 0 &&
        m_selected < static_cast<int>(page.elements.size())) {
        sel.insert(m_selected);
    }
    int cleared = 0;
    for (int idx : sel) {
        if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
        if (!page.elements[std::size_t(idx)].groupId.empty()) {
            page.elements[std::size_t(idx)].groupId.clear();
            ++cleared;
        }
    }
    if (cleared == 0) {
        setStatus(tr("选中的元素未编组"), true);
        return;
    }
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
    setStatus(tr("已解除 %1 个元素的分组").arg(cleared), false);
}

void VisualizationDialog::toggleLockSelected()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.isEmpty() && m_selected >= 0 &&
        m_selected < static_cast<int>(page.elements.size())) {
        sel.insert(m_selected);
    }
    std::vector<int> indices;
    bool anyUnlocked = false;
    for (int idx : sel) {
        if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
        indices.push_back(idx);
        if (!page.elements[std::size_t(idx)].locked) anyUnlocked = true;
    }
    if (indices.empty()) {
        setStatus(tr("先在画布上选中一个或多个元素"), true);
        return;
    }
    const bool nextLock = anyUnlocked;
    for (int idx : indices) page.elements[std::size_t(idx)].locked = nextLock;
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
    setStatus(nextLock ? tr("已锁定 %1 个元素").arg(indices.size())
                       : tr("已解锁 %1 个元素").arg(indices.size()),
              false);
}

void VisualizationDialog::changeElementZ(int action)
{
    if (m_cfg.pages.empty()) return;
    if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size())) {
        setStatus(tr("先在画布上选中一个元素"), true);
        return;
    }
    HmiPage& page = Page();
    switch (action) {
        case 0: ladderapp::HmiBringElementToFront(page.elements, m_selected); break;
        case 1: ladderapp::HmiRaiseElement(page.elements, m_selected); break;
        case 2: ladderapp::HmiLowerElement(page.elements, m_selected); break;
        default: ladderapp::HmiSendElementToBack(page.elements, m_selected); break;
    }
    // 换的是 z 不是下标：选中项不变，属性面板重读一遍（层级数值会变）。
    m_canvas->setPage(page);
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::refreshColumnTable()
{
    if (m_alarmColumns == nullptr) return;
    const bool has = m_selected >= 0 &&
                     m_selected < static_cast<int>(Page().elements.size());
    const HmiElement* e =
        has ? &Page().elements[std::size_t(m_selected)] : nullptr;
    if (e == nullptr || e->type != HmiElementType::AlarmTable) {
        m_alarmColumns->setRowCount(0);
        m_columnsExplicit = false;
        return;
    }
    m_columnsExplicit = !e->alarmColumns.empty();
    // 没有显式列时表格里展示默认列（表头留空 = 用内置词），随便改一格就变成显式。
    setColumnRows(m_columnsExplicit ? e->alarmColumns : EffectiveAlarmColumns(*e));
}

void VisualizationDialog::appendColumnRow(const ladderapp::HmiAlarmColumn& column)
{
    if (m_alarmColumns == nullptr) return;
    const int row = m_alarmColumns->rowCount();
    m_alarmColumns->insertRow(row);
    auto* type = new QComboBox(m_alarmColumns);
    for (int t = 0; t <= int(ladderapp::HmiAlarmColumnType::MessageN); ++t) {
        const auto ct = static_cast<ladderapp::HmiAlarmColumnType>(t);
        type->addItem(AlarmColumnTypeLabel(ct), t);
    }
    type->setCurrentIndex(std::max(0, type->findData(int(column.type))));
    auto* header = new QLineEdit(m_alarmColumns);
    header->setPlaceholderText(tr("默认"));
    header->setText(QString::fromStdString(column.header));
    auto* width = new QSpinBox(m_alarmColumns);
    width->setRange(0, 2000);
    width->setSpecialValueText(tr("自动"));
    width->setValue(column.width);
    // 每列的对齐与字色（对侧列属性里逐列可设）；默认 = 左对齐 + 跟表格文字色。
    auto* align = new QComboBox(m_alarmColumns);
    align->addItem(tr("左"), 0);
    align->addItem(tr("中"), 1);
    align->addItem(tr("右"), 2);
    align->setCurrentIndex(std::max(0, align->findData(column.align)));
    auto* color = new QComboBox(m_alarmColumns);
    color->addItem(tr("默认"), -1);
    color->addItem(tr("绿"), 0);
    color->addItem(tr("红"), 1);
    color->addItem(tr("蓝"), 2);
    color->addItem(tr("灰"), 3);
    color->setCurrentIndex(std::max(0, color->findData(column.color)));
    auto* msgIdx = new QSpinBox(m_alarmColumns);
    msgIdx->setRange(1, 32);
    msgIdx->setValue(std::clamp(column.messageIndex, 1, 32));
    msgIdx->setEnabled(column.type == ladderapp::HmiAlarmColumnType::MessageN);
    msgIdx->setToolTip(tr("仅「第 n 条消息」列有效（1 = 主消息，2 = 第 2 条消息，…）"));
    // 先填值再连信号：填值不该被当成用户编辑（否则建表就触发一次写回）。
    const auto edited = [this] {
        if (m_loading) return;
        m_columnsExplicit = true;
        applyProperties();
    };
    connect(type, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [edited, type, msgIdx](int) {
                const bool isMsgN =
                    static_cast<ladderapp::HmiAlarmColumnType>(type->currentData().toInt()) ==
                    ladderapp::HmiAlarmColumnType::MessageN;
                msgIdx->setEnabled(isMsgN);
                edited();
            });
    connect(header, &QLineEdit::textChanged, this, [edited](const QString&) { edited(); });
    connect(width, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [edited](int) { edited(); });
    connect(align, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [edited](int) { edited(); });
    connect(color, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [edited](int) { edited(); });
    connect(msgIdx, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [edited](int) { edited(); });
    m_alarmColumns->setCellWidget(row, 0, type);
    m_alarmColumns->setCellWidget(row, 1, header);
    m_alarmColumns->setCellWidget(row, 2, width);
    m_alarmColumns->setCellWidget(row, 3, align);
    m_alarmColumns->setCellWidget(row, 4, color);
    m_alarmColumns->setCellWidget(row, 5, msgIdx);
}

void VisualizationDialog::setColumnRows(
    const std::vector<ladderapp::HmiAlarmColumn>& columns)
{
    if (m_alarmColumns == nullptr) return;
    m_alarmColumns->setRowCount(0);
    for (const auto& c : columns) appendColumnRow(c);
}

std::vector<ladderapp::HmiAlarmColumn> VisualizationDialog::columnRows() const
{
    std::vector<ladderapp::HmiAlarmColumn> cols;
    if (m_alarmColumns == nullptr) return cols;
    for (int r = 0; r < m_alarmColumns->rowCount(); ++r) {
        ladderapp::HmiAlarmColumn c;
        if (auto* type = qobject_cast<QComboBox*>(m_alarmColumns->cellWidget(r, 0)))
            c.type =
                static_cast<ladderapp::HmiAlarmColumnType>(type->currentData().toInt());
        if (auto* header = qobject_cast<QLineEdit*>(m_alarmColumns->cellWidget(r, 1)))
            c.header = header->text().trimmed().toStdString();
        if (auto* width = qobject_cast<QSpinBox*>(m_alarmColumns->cellWidget(r, 2)))
            c.width = width->value();
        if (auto* align = qobject_cast<QComboBox*>(m_alarmColumns->cellWidget(r, 3)))
            c.align = align->currentData().toInt();
        if (auto* color = qobject_cast<QComboBox*>(m_alarmColumns->cellWidget(r, 4)))
            c.color = color->currentData().toInt();
        if (auto* msgIdx = qobject_cast<QSpinBox*>(m_alarmColumns->cellWidget(r, 5)))
            c.messageIndex = msgIdx->value();
        cols.push_back(std::move(c));
    }
    return cols;
}

void VisualizationDialog::applyColumnTable(HmiElement& element)
{
    if (!m_columnsExplicit) {
        element.alarmColumns.clear();   // 空 = 按模式的默认列
        return;
    }
    element.alarmColumns = columnRows();
}

void VisualizationDialog::applyProperties()
{
    if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size())) return;
    HmiElement& e = Page().elements[std::size_t(m_selected)];
    e.text = m_text->text().toStdString();
    e.x = m_x->value();
    e.y = m_y->value();
    e.w = m_w->value();
    e.h = m_h->value();
    e.z = m_z->value();
    e.rotation = m_rotation->currentData().toInt();
    e.locked = m_locked->isChecked();
    e.invisibleVar = m_invisibleVar->text().trimmed().toStdString();
    e.blinkVar = m_blinkVar->text().trimmed().toStdString();
    e.colorVar = m_colorVar->text().trimmed().toStdString();
    e.disableVar = m_disableVar->text().trimmed().toStdString();
    e.xOffsetVar = m_xOffsetVar->text().trimmed().toStdString();
    e.yOffsetVar = m_yOffsetVar->text().trimmed().toStdString();
    const int fs = m_fontSize->value();
    e.fontSize = (fs > 0) ? std::clamp(fs, 8, 48) : 0;
    e.fontBold = m_fontBold->isChecked();
    e.textAlign = std::clamp(m_textAlign->currentData().toInt(), 0, 3);
    e.tooltip = m_tooltip->text().trimmed().toStdString();
    e.format = m_format->text().trimmed().toStdString();
    e.fgColor = m_fgColor->text().trimmed().toStdString();
    e.bgColor = m_bgColor->text().trimmed().toStdString();
    e.borderWidth = std::clamp(m_borderWidth->value(), 0, 12);
    e.borderStyle = std::clamp(m_borderStyle->currentData().toInt(), 0, 2);
    e.cornerRadius = std::clamp(m_cornerRadius->value(), 0, 40);
    if (IsAlarmHmiElement(e.type)) {
        e.alarmFilter = m_alarmFilter->text().trimmed().toStdString();
        e.alarmHistory = m_alarmMode->currentData().toInt() == 1;
        e.bannerCriterion = static_cast<ladderapp::HmiAlarmBannerCriterion>(
            m_bannerCriterion->currentData().toInt());
        if (e.type == HmiElementType::AlarmTable) {
            e.alarmClasses = ParseAlarmClassList(m_alarmClasses->text());
            e.alarmPriorityFrom = m_alarmPrioFrom->value();
            e.alarmPriorityTo = m_alarmPrioTo->value();
            e.alarmSortColumnVar = m_alarmSortColumnVar->text().trimmed().toStdString();
            e.alarmSortDirVar = m_alarmSortDirVar->text().trimmed().toStdString();
            e.showRowHeader = m_showRowHeader->isChecked();
            e.rowHeaderWidth = m_rowHeaderWidth->value();
            e.showColumnHeader = m_showColumnHeader->isChecked();
            e.rowHeight = m_rowHeight->value();
            e.scrollBarSize = m_scrollBarSize->value();
            e.wrapMessages = m_wrapMessages->isChecked();
            e.dateFormat = m_dateFormat->text().trimmed().toStdString();
            e.timeFormat = m_timeFormat->text().trimmed().toStdString();
            applyColumnTable(e);
        }
    } else {
        // 图片元素不绑变量（行也是隐藏的），别把上一个元素留在输入框里的名字写进去。
        if (e.type != HmiElementType::Image)
            e.var = m_var->text().trimmed().toStdString();
        e.min = m_min->value();
        e.max = m_max->value();
        e.color = m_color->currentData().toInt();
        if (e.type == HmiElementType::Image) {
            e.image = m_image->currentData().toString().toStdString();
            e.imageMode = m_imageMode->currentData().toInt();
        }
        if (e.type == HmiElementType::Button) {
            e.image = m_image->currentData().toString().toStdString();
            e.imagePressed = m_imagePressed->currentData().toString().toStdString();
            e.buttonToggle = m_buttonToggle->isChecked();
            e.page = m_jumpPage->currentData().toString().toStdString();
        }
        if (e.type == HmiElementType::Trend) {
            e.trendWindow = m_trendWindow->value();
            e.trendVars.clear();
            for (const QString& part : m_trendVars->text().split(QLatin1Char(','))) {
                const QString s = part.trimmed();
                if (!s.isEmpty()) e.trendVars.push_back(s.toStdString());
            }
        }
    }
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    commit();
}

void VisualizationDialog::addElement()
{
    const auto type = static_cast<HmiElementType>(m_type->currentData().toInt());
    const bool alarm = IsAlarmHmiElement(type);
    const bool needsVar = type != HmiElementType::Label && type != HmiElementType::Image &&
                          type != HmiElementType::GroupBox && !ladderapp::IsShapeHmiElement(type) && !alarm;
    // 按钮可以"只跳转不写变量"（纯导航按钮）。一个变量都没有时还能加，但得给它一个
    // 落点：自动指向另一个画面；连另一个画面都没有，就只能先声明变量了。
    QString navTarget;
    if (needsVar && m_candidates.isEmpty()) {
        if (type == HmiElementType::Button) {
            for (const auto& p : m_cfg.pages) {
                const QString n = QString::fromStdString(p.name);
                if (n.compare(QString::fromStdString(Page().name), Qt::CaseInsensitive) == 0)
                    continue;
                navTarget = n;
                break;
            }
            if (navTarget.isEmpty()) {
                setStatus(tr("工程里还没有可绑定的变量，也没有别的画面可跳转：先声明变量"
                             "或新建一个画面"),
                          true);
                return;
            }
        } else {
            setStatus(tr("工程里还没有可绑定的变量：先声明变量，再加指示灯/按钮/数值/棒图/趋势"),
                      true);
            return;
        }
    }
    HmiElement e;
    e.type = type;
    const int count = static_cast<int>(Page().elements.size());
    e.x = 20 + (count % 6) * 24;
    e.y = 20 + (count / 6) * 24;
    switch (type) {
        case HmiElementType::Label:   e.w = 140; e.h = 32; break;
        case HmiElementType::Lamp:    e.w = 48;  e.h = 48; break;
        case HmiElementType::Button:  e.w = 120; e.h = 40; break;
        case HmiElementType::Numeric: e.w = 140; e.h = 36; break;
        case HmiElementType::Bar:     e.w = 200; e.h = 32; break;
        case HmiElementType::AlarmTable:  e.w = 520; e.h = 150; break;
        case HmiElementType::AlarmBanner: e.w = 520; e.h = 40; break;
        case HmiElementType::Image:  e.w = 160; e.h = 120; break;
        case HmiElementType::Trend:  e.w = 260; e.h = 140; break;
        case HmiElementType::Input:  e.w = 140; e.h = 36; break;
        case HmiElementType::Slider: e.w = 200; e.h = 44; break;
        case HmiElementType::Switch: e.w = 110; e.h = 32; break;
        case HmiElementType::Combo:  e.w = 160; e.h = 36; break;
        case HmiElementType::GroupBox: e.w = 260; e.h = 160; break;
        case HmiElementType::Gauge:     e.w = 140; e.h = 140; break;
        case HmiElementType::Rectangle: e.w = 160; e.h = 100; break;
        case HmiElementType::Ellipse:   e.w = 100; e.h = 100; break;
        case HmiElementType::Line:      e.w = 160; e.h = 20;  break;
    }
    // 图片与基础几何图元默认不填占位文字（用户可按需在属性面板填写）。
    if (type == HmiElementType::Combo)
        e.text = "0:停止,1:手动,2:自动";
    else if (type != HmiElementType::Image && !ladderapp::IsShapeHmiElement(type))
        e.text = TypeLabel(type).toStdString();
    if (needsVar) e.var = m_candidates.first().toStdString();
    if (!navTarget.isEmpty()) e.page = navTarget.toStdString();
    // 图片元素按"导入即用"：工程里已经有图就先选第一张，省得再点一次下拉。
    if (type == HmiElementType::Image && !m_cfg.images.empty())
        e.image = m_cfg.images.front().name;
    // Keep it inside the page even if the grid position ran off the edge.
    e.x = std::min(e.x, std::max(0, Page().width - e.w));
    e.y = std::min(e.y, std::max(0, Page().height - e.h));
    Page().elements.push_back(e);
    m_selected = static_cast<int>(Page().elements.size()) - 1;
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::removeElement()
{
    HmiPage& page = Page();
    QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.isEmpty() && m_selected >= 0 &&
        m_selected < static_cast<int>(page.elements.size())) {
        sel.insert(m_selected);
    }
    std::vector<int> indices;
    int skippedLocked = 0;
    for (int idx : sel) {
        if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
        if (page.elements[std::size_t(idx)].locked) {
            ++skippedLocked;
            continue;
        }
        indices.push_back(idx);
    }
    if (indices.empty()) {
        setStatus(skippedLocked > 0 ? tr("选中的元素已锁定，请先解锁")
                                    : tr("先在画布上选中一个元素"),
                  true);
        return;
    }
    std::sort(indices.begin(), indices.end(), std::greater<int>());
    for (int idx : indices) {
        page.elements.erase(page.elements.begin() + idx);
    }
    m_selected = -1;
    m_canvas->setPage(page);
    m_canvas->setSelected(-1);
    refreshProperties();
    commit();
}

void VisualizationDialog::copyElement()
{
    const HmiPage& page = Page();
    QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.isEmpty() && m_selected >= 0 &&
        m_selected < static_cast<int>(page.elements.size())) {
        sel.insert(m_selected);
    }
    std::vector<int> indices;
    for (int idx : sel) {
        if (idx >= 0 && idx < static_cast<int>(page.elements.size())) indices.push_back(idx);
    }
    if (indices.empty()) {
        setStatus(tr("先在画布上选中一个元素"), true);
        return;
    }
    std::sort(indices.begin(), indices.end());
    m_clipboard.clear();
    m_clipboard.reserve(indices.size());
    for (int idx : indices) m_clipboard.push_back(page.elements[std::size_t(idx)]);
    setStatus(indices.size() > 1
                  ? tr("已复制 %1 个元素（按 Ctrl+V 粘贴）").arg(indices.size())
                  : tr("已复制元素（按 Ctrl+V 粘贴）"),
              false);
}

void VisualizationDialog::pasteElement()
{
    if (m_clipboard.empty()) return;
    HmiPage& page = Page();
    QSet<QString> usedGroups;
    for (const auto& existing : page.elements) {
        if (!existing.groupId.empty())
            usedGroups.insert(QString::fromStdString(existing.groupId));
    }
    QHash<QString, QString> groupRemap;
    auto freshGroup = [&](const std::string& oldGid) -> std::string {
        if (oldGid.empty()) return {};
        const QString key = QString::fromStdString(oldGid);
        if (groupRemap.contains(key)) return groupRemap.value(key).toStdString();
        for (int seq = 1;; ++seq) {
            const QString cand = QStringLiteral("grp_%1").arg(seq);
            if (!usedGroups.contains(cand)) {
                usedGroups.insert(cand);
                groupRemap.insert(key, cand);
                return cand.toStdString();
            }
        }
    };
    QSet<int> pasted;
    int lastIdx = -1;
    for (HmiElement& src : m_clipboard) {
        HmiElement e = src;
        e.x = std::clamp(e.x + 16, 0, std::max(0, page.width - e.w));
        e.y = std::clamp(e.y + 16, 0, std::max(0, page.height - e.h));
        e.locked = false;
        e.groupId = freshGroup(e.groupId);
        page.elements.push_back(e);
        src.x = e.x;
        src.y = e.y;
        lastIdx = static_cast<int>(page.elements.size()) - 1;
        pasted.insert(lastIdx);
    }
    m_selected = lastIdx;
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(pasted, m_selected);
    refreshProperties();
    commit();
    setStatus(pasted.size() > 1 ? tr("已粘贴 %1 个元素").arg(pasted.size())
                                : tr("已粘贴元素"),
              false);
}

void VisualizationDialog::nudgeSelected(int dx, int dy)
{
    HmiPage& page = Page();
    QSet<int> sel = m_canvas != nullptr ? m_canvas->SelectedIndices() : QSet<int>();
    if (sel.isEmpty() && m_selected >= 0 &&
        m_selected < static_cast<int>(page.elements.size())) {
        sel.insert(m_selected);
    }
    bool moved = false;
    for (int idx : sel) {
        if (idx < 0 || idx >= static_cast<int>(page.elements.size())) continue;
        HmiElement& e = page.elements[std::size_t(idx)];
        if (e.locked) continue;
        const int nx = std::clamp(e.x + dx, 0, std::max(0, page.width - e.w));
        const int ny = std::clamp(e.y + dy, 0, std::max(0, page.height - e.h));
        if (nx != e.x || ny != e.y) {
            e.x = nx;
            e.y = ny;
            moved = true;
        }
    }
    if (!moved) return;
    m_canvas->setPage(page);
    m_canvas->setSelectedIndices(sel, m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::refreshImageCombos()
{
    const QString keepElement = m_image->currentData().toString();
    const QString keepPressed = m_imagePressed != nullptr ? m_imagePressed->currentData().toString() : QString();
    const QString keepPage = m_pageBgImage->currentData().toString();
    const bool b1 = m_image->blockSignals(true);
    const bool b2 = m_pageBgImage->blockSignals(true);
    const bool b3 = m_imagePressed != nullptr ? m_imagePressed->blockSignals(true) : false;
    m_image->clear();
    m_image->addItem(tr("（未选）"), QString());
    m_pageBgImage->clear();
    m_pageBgImage->addItem(tr("（无）"), QString());
    if (m_imagePressed != nullptr) {
        m_imagePressed->clear();
        m_imagePressed->addItem(tr("（同常态 / 无）"), QString());
    }
    for (const auto& img : m_cfg.images) {
        const QString name = QString::fromStdString(img.name);
        QString label = name;
        if (img.w > 0 && img.h > 0)
            label += QStringLiteral(" (%1×%2)").arg(img.w).arg(img.h);
        m_image->addItem(label, name);
        m_pageBgImage->addItem(label, name);
        if (m_imagePressed != nullptr) m_imagePressed->addItem(label, name);
    }
    const int i1 = m_image->findData(keepElement);
    m_image->setCurrentIndex(i1 < 0 ? 0 : i1);
    const int i2 = m_pageBgImage->findData(keepPage);
    m_pageBgImage->setCurrentIndex(i2 < 0 ? 0 : i2);
    if (m_imagePressed != nullptr) {
        const int i3 = m_imagePressed->findData(keepPressed);
        m_imagePressed->setCurrentIndex(i3 < 0 ? 0 : i3);
        m_imagePressed->blockSignals(b3);
    }
    m_image->blockSignals(b1);
    m_pageBgImage->blockSignals(b2);
}

void VisualizationDialog::importImage()
{
    if (static_cast<int>(m_cfg.images.size()) >= ladderapp::kMaxHmiImages) {
        setStatus(tr("工程里最多 %1 张图片").arg(ladderapp::kMaxHmiImages), true);
        return;
    }
    const QString file = QFileDialog::getOpenFileName(
        this, tr("导入图片"), QString(),
        tr("图片 (*.png *.jpg *.jpeg *.bmp *.gif);;所有文件 (*)"));
    if (file.isEmpty()) return;
    QImage img;
    if (!img.load(file)) {
        setStatus(tr("「%1」不是能识别的图片").arg(QFileInfo(file).fileName()), true);
        return;
    }
    // 统一转 PNG：jpg 二次压缩会糊掉细线文字、bmp 体积太大；统一一种编码也避免
    // "存进去能放、换台机器解不开"的编解码差异。
    QByteArray png;
    {
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        if (!img.save(&buf, "PNG")) {
            setStatus(tr("图片转 PNG 失败"), true);
            return;
        }
    }
    const QByteArray b64 = png.toBase64();
    if (static_cast<std::size_t>(b64.size()) > ladderapp::kMaxHmiImageData) {
        setStatus(tr("图片太大：转 PNG 后 base64 有 %1 KB，上限 %2 KB")
                      .arg(b64.size() / 1024)
                      .arg(ladderapp::kMaxHmiImageData / 1024),
                  true);
        return;
    }
    // 名字：文件基名 → 非法字符换下划线 → 重名加 _2/_3（名字是工程内唯一键）。
    std::string name;
    for (const char ch : QFileInfo(file).completeBaseName().toStdString()) {
        const unsigned char c = static_cast<unsigned char>(ch);
        name += (std::isalnum(c) != 0 || ch == '_' || ch == '-' || ch == '.') ? ch : '_';
    }
    if (name.empty()) name = "image";
    if (name.size() > 56) name = name.substr(0, 56);   // 留出 "_99" 的位置
    std::string unique = name;
    for (int n = 2; ladderapp::FindHmiImage(m_cfg.images, unique) != nullptr; ++n)
        unique = name + "_" + std::to_string(n);

    ladderapp::HmiImage entry;
    entry.name = unique;
    entry.data = b64.toStdString();
    entry.w = img.width();
    entry.h = img.height();
    m_cfg.images.push_back(entry);
    refreshImageCombos();
    // 当前选中的图片元素还没选图 → 导入即用。
    if (m_selected >= 0 && m_selected < static_cast<int>(Page().elements.size())) {
        HmiElement& e = Page().elements[std::size_t(m_selected)];
        if (e.type == HmiElementType::Image && e.image.empty()) e.image = unique;
    }
    m_canvas->setImages(m_cfg.images);
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
    setStatus(tr("已导入图片「%1」（%2×%3）")
                  .arg(QString::fromStdString(unique))
                  .arg(img.width())
                  .arg(img.height()),
              false);
}

void VisualizationDialog::removeImage()
{
    // 删哪张：图片元素下拉当前选的那张；没选元素时用页面背景图。两者都没有就提示
    // （这个按钮只在图片元素选中时可见，背景图场景是从页面行进来的）。
    std::string target = m_image->currentData().toString().toStdString();
    if (target.empty()) target = Page().backgroundImage;
    const ladderapp::HmiImage* picked = ladderapp::FindHmiImage(m_cfg.images, target);
    if (picked == nullptr) {
        setStatus(tr("先在「图片」行选一张要删的图"), true);
        return;
    }
    const QString name = QString::fromStdString(picked->name);
    if (QMessageBox::question(
            this, tr("删除图片"),
            tr("从工程里删掉图片「%1」？\n引用它的元素与页面背景会一起清掉。").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    // 大小写不敏感比较（与 FindHmiImage 同一口径），删干净、不留悬空引用。
    const QString key = name.trimmed().toLower();
    const auto refers = [&key](const std::string& s) {
        return QString::fromStdString(s).trimmed().toLower() == key;
    };
    for (auto& page : m_cfg.pages) {
        if (refers(page.backgroundImage)) page.backgroundImage.clear();
        for (auto& el : page.elements)
            if (el.type == HmiElementType::Image && refers(el.image)) el.image.clear();
    }
    m_cfg.images.erase(
        std::remove_if(m_cfg.images.begin(), m_cfg.images.end(),
                       [&refers](const ladderapp::HmiImage& i) { return refers(i.name); }),
        m_cfg.images.end());
    refreshImageCombos();
    refreshProperties();
    m_canvas->setImages(m_cfg.images);
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    commit();
    setStatus(tr("已删除图片「%1」").arg(name), false);
}

void VisualizationDialog::fitImageToOriginalSize()
{
    if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size())) return;
    HmiElement& e = Page().elements[std::size_t(m_selected)];
    if (e.type != HmiElementType::Image || e.image.empty()) {
        setStatus(tr("请先为图片元素选择一张图片"), true);
        return;
    }
    const ladderapp::HmiImage* img = ladderapp::FindHmiImage(m_cfg.images, e.image);
    if (img == nullptr || img->w <= 0 || img->h <= 0) {
        setStatus(tr("无法读取图片原始尺寸"), true);
        return;
    }
    e.w = std::clamp(img->w, 8, std::max(8, Page().width - e.x));
    e.h = std::clamp(img->h, 8, std::max(8, Page().height - e.y));
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
    setStatus(tr("已调整为原图尺寸 %1×%2").arg(e.w).arg(e.h), false);
}

void VisualizationDialog::manageImages()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("图片资源管理"));
    dlg.resize(620, 400);
    auto* lay = new QVBoxLayout(&dlg);
    auto* split = new QHBoxLayout;
    auto* list = new QListWidget(&dlg);
    list->setMinimumWidth(240);
    auto* preview = new QLabel(tr("（选择图片预览）"), &dlg);
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(240, 220);
    preview->setFrameShape(QFrame::StyledPanel);
    split->addWidget(list, 1);
    split->addWidget(preview, 1);
    lay->addLayout(split, 1);
    auto* info = new QLabel(&dlg);
    lay->addWidget(info);
    auto* btnRow = new QHBoxLayout;
    auto* batchBtn = new QPushButton(tr("批量导入…"), &dlg);
    auto* renBtn = new QPushButton(tr("重命名…"), &dlg);
    auto* delBtn = new QPushButton(tr("删除"), &dlg);
    auto* closeBtn = new QPushButton(tr("关闭"), &dlg);
    btnRow->addWidget(batchBtn);
    btnRow->addWidget(renBtn);
    btnRow->addWidget(delBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(closeBtn);
    lay->addLayout(btnRow);

    auto countRefs = [this](const std::string& name) {
        int c = 0;
        const QString want = QString::fromStdString(name);
        for (const auto& p : m_cfg.pages) {
            if (QString::fromStdString(p.backgroundImage).compare(want, Qt::CaseInsensitive) == 0) ++c;
            for (const auto& el : p.elements) {
                if (QString::fromStdString(el.image).compare(want, Qt::CaseInsensitive) == 0) ++c;
                if (QString::fromStdString(el.imagePressed).compare(want, Qt::CaseInsensitive) == 0) ++c;
            }
        }
        return c;
    };
    auto reloadList = [&] {
        list->clear();
        for (const auto& img : m_cfg.images) {
            const int refs = countRefs(img.name);
            auto* item = new QListWidgetItem(
                QStringLiteral("%1 (%2×%3) · 引用 %4")
                    .arg(QString::fromStdString(img.name)).arg(img.w).arg(img.h).arg(refs),
                list);
            item->setData(Qt::UserRole, QString::fromStdString(img.name));
        }
        info->setText(tr("共 %1 / %2 张图片").arg(m_cfg.images.size()).arg(ladderapp::kMaxHmiImages));
        preview->setPixmap(QPixmap());
        preview->setText(tr("（选择图片预览）"));
    };
    connect(list, &QListWidget::currentItemChanged, &dlg, [&](QListWidgetItem* cur, QListWidgetItem*) {
        if (cur == nullptr) {
            preview->setPixmap(QPixmap());
            preview->setText(tr("（选择图片预览）"));
            return;
        }
        const QString name = cur->data(Qt::UserRole).toString();
        const ladderapp::HmiImage* img = ladderapp::FindHmiImage(m_cfg.images, name.toStdString());
        if (img == nullptr) return;
        QImage dec;
        if (dec.loadFromData(QByteArray::fromBase64(QByteArray::fromStdString(img->data)))) {
            preview->setPixmap(QPixmap::fromImage(dec).scaled(
                preview->size() - QSize(12, 12), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            preview->setPixmap(QPixmap());
            preview->setText(tr("（解码失败）"));
        }
    });
    connect(batchBtn, &QPushButton::clicked, &dlg, [&] {
        const QStringList paths = QFileDialog::getOpenFileNames(
            &dlg, tr("批量导入图片"), QString(),
            tr("图片 (*.png *.jpg *.jpeg *.bmp *.gif);;所有文件 (*.*)"));
        int added = 0;
        for (const QString& path : paths) {
            if (static_cast<int>(m_cfg.images.size()) >= ladderapp::kMaxHmiImages) break;
            QImage img;
            if (!img.load(path) || img.isNull()) continue;
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            if (!img.save(&buf, "PNG")) continue;
            const QByteArray b64 = png.toBase64();
            if (static_cast<std::size_t>(b64.size()) > ladderapp::kMaxHmiImageData) continue;
            QString base = QFileInfo(path).completeBaseName().trimmed();
            QString clean;
            for (const QChar ch : base)
                clean += (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-'))
                             ? ch : QLatin1Char('_');
            if (clean.isEmpty()) clean = QStringLiteral("image");
            if (clean.size() > 56) clean.truncate(56);
            std::string unique = clean.toStdString();
            for (int n = 2; ladderapp::FindHmiImage(m_cfg.images, unique) != nullptr; ++n)
                unique = (clean + QStringLiteral("_%1").arg(n)).toStdString();
            ladderapp::HmiImage entry;
            entry.name = unique;
            entry.data = b64.toStdString();
            entry.w = img.width();
            entry.h = img.height();
            m_cfg.images.push_back(std::move(entry));
            ++added;
        }
        if (added > 0) {
            refreshImageCombos();
            m_canvas->setImages(m_cfg.images);
            commit();
            reloadList();
        }
    });
    connect(renBtn, &QPushButton::clicked, &dlg, [&] {
        QListWidgetItem* cur = list->currentItem();
        if (cur == nullptr) return;
        const QString oldName = cur->data(Qt::UserRole).toString();
        bool ok = false;
        const QString nextName = QInputDialog::getText(
            &dlg, tr("重命名图片"), tr("新名称："), QLineEdit::Normal, oldName, &ok).trimmed();
        if (!ok || nextName.isEmpty() || nextName.compare(oldName, Qt::CaseInsensitive) == 0) return;
        std::string why;
        if (!ladderapp::ValidateHmiImageName(nextName.toStdString(), why)) {
            QMessageBox::warning(&dlg, tr("重命名图片"), QString::fromStdString(why));
            return;
        }
        if (ladderapp::FindHmiImage(m_cfg.images, nextName.toStdString()) != nullptr) {
            QMessageBox::warning(&dlg, tr("重命名图片"), tr("图片名「%1」已存在").arg(nextName));
            return;
        }
        for (auto& img : m_cfg.images) {
            if (QString::fromStdString(img.name).compare(oldName, Qt::CaseInsensitive) == 0) {
                img.name = nextName.toStdString();
                break;
            }
        }
        for (auto& p : m_cfg.pages) {
            if (QString::fromStdString(p.backgroundImage).compare(oldName, Qt::CaseInsensitive) == 0)
                p.backgroundImage = nextName.toStdString();
            for (auto& el : p.elements) {
                if (QString::fromStdString(el.image).compare(oldName, Qt::CaseInsensitive) == 0)
                    el.image = nextName.toStdString();
                if (QString::fromStdString(el.imagePressed).compare(oldName, Qt::CaseInsensitive) == 0)
                    el.imagePressed = nextName.toStdString();
            }
        }
        refreshImageCombos();
        refreshProperties();
        m_canvas->setImages(m_cfg.images);
        m_canvas->setPage(Page());
        commit();
        reloadList();
    });
    connect(delBtn, &QPushButton::clicked, &dlg, [&] {
        QListWidgetItem* cur = list->currentItem();
        if (cur == nullptr) return;
        const QString name = cur->data(Qt::UserRole).toString();
        auto refers = [&](const std::string& s) {
            return QString::fromStdString(s).compare(name, Qt::CaseInsensitive) == 0;
        };
        for (auto& p : m_cfg.pages) {
            if (refers(p.backgroundImage)) p.backgroundImage.clear();
            for (auto& el : p.elements) {
                if (refers(el.image)) el.image.clear();
                if (refers(el.imagePressed)) el.imagePressed.clear();
            }
        }
        m_cfg.images.erase(
            std::remove_if(m_cfg.images.begin(), m_cfg.images.end(),
                           [&](const ladderapp::HmiImage& i) { return refers(i.name); }),
            m_cfg.images.end());
        refreshImageCombos();
        refreshProperties();
        m_canvas->setImages(m_cfg.images);
        m_canvas->setPage(Page());
        commit();
        reloadList();
    });
    connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    reloadList();
    dlg.exec();
}

void VisualizationDialog::commit()
{
    std::string why;
    if (!ladderapp::ValidateVisualization(m_cfg, why)) {
        m_invalid = true;
        setStatus(tr("未写入工程：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    if (!m_applyingUndo) {
        m_undoStack.push_back(m_committedSnap);
        if (m_undoStack.size() > 50) m_undoStack.erase(m_undoStack.begin());
        m_redoStack.clear();
        m_committedSnap = m_cfg;
        updateUndoButtons();
    }
    m_invalid = false;
    refreshElementList();
    setStatus(tr("已写入工程（画面「%1」%2 个元素，共 %3 个画面）")
                  .arg(QString::fromStdString(Page().name))
                  .arg(Page().elements.size())
                  .arg(m_cfg.pages.size()),
              false);
    emit visualizationChanged(m_cfg);
}

void VisualizationDialog::pollValues()
{
    if (!m_live->isChecked() || !isVisible()) return;
    if (m_device == nullptr || !m_device->IsConnected()) {
        setStatus(tr("在线预览：未连接设备"), true);
        m_canvas->setAlarmData({}, {}, false);
        return;
    }
    QStringList names;
    bool needAlarms = false;
    for (const auto& e : Page().elements) {
        for (const std::string& dv : {e.invisibleVar, e.blinkVar, e.colorVar, e.disableVar, e.xOffsetVar, e.yOffsetVar}) {
            if (dv.empty()) continue;
            const QString n = QString::fromStdString(dv);
            if (!names.contains(n)) names << n;
        }
        if (e.type == HmiElementType::Trend) {
            for (const std::string& tv : e.trendVars) {
                if (tv.empty()) continue;
                const QString n = QString::fromStdString(tv);
                if (!names.contains(n)) names << n;
            }
        }
        if (IsAlarmHmiElement(e.type)) {
            needAlarms = true;   // 报警元素不绑变量，数据来自 GetAlarms
            // 报警表的排序变量（对侧"当前排序列 / 排序方向"）是普通变量，跟绑定变量
            // 同一节拍轮询；读不到就不排序（保持设备给的顺序）。
            for (const std::string& sv : {e.alarmSortColumnVar, e.alarmSortDirVar}) {
                if (sv.empty()) continue;
                const QString n = QString::fromStdString(sv);
                if (!names.contains(n)) names << n;
            }
            continue;
        }
        if (e.type == HmiElementType::Label || e.var.empty()) continue;
        const QString n = QString::fromStdString(e.var);
        if (!names.contains(n)) names << n;
    }
    if (names.isEmpty()) {
        m_canvas->setValues(QHash<QString, double>{}, QSet<QString>{});
    } else if (!m_varsBusy) {
        m_varsBusy = true;
        QPointer<VisualizationDialog> self(this);
        m_device->RequestVars(
            names, [self](bool ok, const QJsonObject& vars, const QString& why) {
                if (self == nullptr) return;
                self->m_varsBusy = false;
                if (!ok) {
                    self->setStatus(tr("在线预览读取失败：%1").arg(why), true);
                    return;
                }
                QHash<QString, double> values;
                QSet<QString> missing;
                for (auto it = vars.begin(); it != vars.end(); ++it) {
                    if (it.value().isDouble())
                        values.insert(it.key(), it.value().toDouble());
                    else if (it.value().isBool())
                        values.insert(it.key(), it.value().toBool() ? 1.0 : 0.0);
                    else
                        missing.insert(it.key());
                }
                self->m_canvas->setValues(values, missing);
                self->setStatus(tr("在线预览：%1 个变量，%2 个读不到")
                                    .arg(values.size())
                                    .arg(missing.size()),
                                !missing.isEmpty());
            });
    }
    if (needAlarms)
        pollAlarms();
    else
        m_canvas->setAlarmData({}, {}, false);
}

void VisualizationDialog::pollAlarms()
{
    if (m_device == nullptr || !m_device->IsConnected()) {
        m_canvas->setAlarmData({}, {}, false);
        return;
    }
    if (m_alarmsBusy) return;
    m_alarmsBusy = true;
    QPointer<VisualizationDialog> self(this);
    m_device->RequestAlarms(
        200, QString::fromStdString(Page().language),
        [self](bool ok, const QJsonObject& reply, const QString& why) {
            if (self == nullptr) return;
            self->m_alarmsBusy = false;
            if (!ok) {
                self->m_canvas->setAlarmData({}, {}, false);
                self->setStatus(tr("在线预览报警读取失败：%1").arg(why), true);
                return;
            }
            std::vector<HmiAlarmItem> live;
            std::vector<HmiAlarmItem> events;
            QString parseWhy;
            if (!ParseHmiAlarmData(reply, live, events, &parseWhy)) {
                self->m_canvas->setAlarmData({}, {}, false);
                self->setStatus(tr("在线预览报警数据无法解析：%1").arg(parseWhy), true);
                return;
            }
            self->m_canvas->setAlarmData(live, events, true);
            ladderapp::HmiElement all;
            self->setStatus(
                tr("在线预览：%1 条活动报警，%2 条历史事件")
                    .arg(static_cast<int>(HmiVisibleAlarms(live, all).size()))
                    .arg(static_cast<int>(events.size())),
                false);
        });
}

void VisualizationDialog::jumpToPage(const QString& page)
{
    const int index = ladderapp::FindHmiPage(m_cfg.pages, page.toStdString());
    if (index < 0) {
        setStatus(tr("按钮要跳转的画面「%1」已经不存在了").arg(page), true);
        return;
    }
    if (index == m_page) return;
    // 走页面下拉的既有路径（重建画布、刷新属性、清空选择都在那一处）。
    m_pages->setCurrentIndex(index);
    if (m_page != index) {   // 下拉被 m_loading 挡住时（极少）直接切，别让按钮点了没反应
        m_page = index;
        m_canvas->setPage(Page());
        m_canvas->setSelected(-1);
        refreshProperties();
    }
    setStatus(tr("已跳转到画面「%1」").arg(QString::fromStdString(Page().name)), false);
}

void VisualizationDialog::ackAlarms(const QStringList& names, bool all)
{
    if (m_device == nullptr || !m_device->IsConnected()) {
        setStatus(tr("确认报警需要在线设备"), true);
        return;
    }
    QPointer<VisualizationDialog> self(this);
    m_device->RequestAckAlarms(
        names, all,
        [self, all](bool ok, int acked, const QStringList& unknown, const QStringList& denied,
                    const QString& why) {
            if (self == nullptr) return;
            if (!ok) {
                self->setStatus(tr("确认报警失败：%1").arg(why), true);
                return;
            }
            QString note = all ? tr("已确认全部报警（%1 条）").arg(acked)
                               : tr("已确认 %1 条报警").arg(acked);
            if (!unknown.isEmpty()) {
                note += tr("；设备上没有这些报警：%1")
                            .arg(unknown.join(QStringLiteral(", ")));
            }
            if (!denied.isEmpty()) {
                note += tr("；%1 条因报警类权限未确认：%2")
                            .arg(denied.size())
                            .arg(denied.join(QStringLiteral(", ")));
            }
            self->setStatus(note, false);
            // 立刻回读一次：确认后状态色/未确认数要马上变，等下一个轮询周期会让人
            // 以为没点中（现场会反复双击）。
            if (self->m_canvas != nullptr) self->pollAlarms();
        });
}

void VisualizationDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(
        QStringLiteral("color:%1; font-weight:500;")
            .arg(ladderapp::SemanticHex(error ? ladderapp::SemanticRole::Error
                                              : ladderapp::SemanticRole::Success)));
}
