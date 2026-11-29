#include "AIChatLoadingOverlay.h"
#include "SmilSvgAnim.hpp"

#include <QFile>
#include <QHideEvent>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QRandomGenerator>
#include <QSvgRenderer>
#include <array>
#include <cmath>

namespace {

// 职业顺序与 svg 文件名/场景强调色一致：程序员 / 办公室文员 / 设计师 / 规划师 / 测试员
// （jom/GBK 控制台不能处理中文资源文件名，资源一律用英文名）
constexpr int kRoleCount = 5;
const char* kRoleFiles[kRoleCount] = { "programmer", "clerk", "designer", "planner", "tester" };
const char* kRoleAccents[kRoleCount] = { "#8250df", "#d97706", "#f0532a", "#1d6fe0", "#16a34a" };

constexpr qint64 kSwapMs = 5000; // 场景 SMIL 循环 5~6s，播完一轮再换人
constexpr qint64 kFadeMs = 260;
constexpr qint64 kFrameMs = 40;  // SMIL 求值量化到 25fps
constexpr double kPi = 3.14159265358979323846;

// 场景动画按角色缓存（SMIL 求值在 MVUtil/SmilSvgAnim）
SmilSvgAnim& sceneAnim(int role)
{
    static std::array<SmilSvgAnim, kRoleCount> anims;
    static std::array<bool, kRoleCount> loaded{};
    if (!loaded[role]) {
        loaded[role] = true;
        QFile f(QStringLiteral(":/svg/anim-%1.svg").arg(QString::fromLatin1(kRoleFiles[role])));
        if (f.open(QIODevice::ReadOnly))
            anims[role].load(f.readAll());
    }
    return anims[role];
}

} // namespace

AIChatLoadingOverlay::AIChatLoadingOverlay(const QJsonArray& personas, bool dark, QWidget* parent)
    : QWidget(parent), _dark(dark)
{
    // paintEvent 第一句就把整块 rect 填满底色，所以是不透明控件。不声明的话 Qt 每次
    // update() 都会把父窗口（含整棵 QSS 控件树：标题栏按钮/分割条…）一起重画，
    // 实测动画只有 14~21fps（33ms 定时器），声明后只重画遮罩自己。
    setAttribute(Qt::WA_OpaquePaintEvent);
    auto randomRole = []() { return int(QRandomGenerator::global()->bounded(kRoleCount)); };
    auto randomGender = []() { return int(QRandomGenerator::global()->bounded(2)); };
    for (const auto& v : personas) {
        const QString name = v.toObject().value(QStringLiteral("name")).toString();
        if (name.isEmpty())
            continue;
        const int role = randomRole();
        _personas.append({ name, role, randomGender(), randomTagline(role) });
    }
    if (_personas.isEmpty()) {
        // 未配置人设：五个职业全量参与轮播（无名字）
        for (int role = 0; role < kRoleCount; ++role)
            _personas.append({ QString(), role, randomGender(), randomTagline(role) });
    }
    _current = QRandomGenerator::global()->bounded(_personas.size());
    _clock.start();
    _timer.setInterval(33);
    connect(&_timer, &QTimer::timeout, this, [this]() { update(); });
    _timer.start();
}

QString AIChatLoadingOverlay::roleLabel(int role) const
{
    switch (role) {
    case 0: return tr("Programmer");
    case 1: return tr("Office Clerk");
    case 2: return tr("Designer");
    case 3: return tr("Planner");
    case 4: return tr("Tester");
    }
    return QString();
}

// 随机文案：与职业动画主题呼应，同时贴合 MVisionFlow 的功能场景
QString AIChatLoadingOverlay::randomTagline(int role) const
{
    QStringList list;
    switch (role) {
    case 0: // 程序员：终端敲代码 + 咖啡
        list = { tr("Orchestrating 260+ vision tools into one flow"),
                 tr("Generating the inspection script, coffee still warm..."),
                 tr("Typing out the defect-detection logic line by line") };
        break;
    case 1: // 文员：键盘录入 + 打印出纸
        list = { tr("Filing inspection reports, OK and NG clearly separated"),
                 tr("Printing today's PASS report"),
                 tr("Archiving measurement data, not a single record missed") };
        break;
    case 2: // 设计师：钢笔勾线 + 调色
        list = { tr("Drawing the final stroke of the flow canvas"),
                 tr("Picking a striking color for defect boxes"),
                 tr("Tuning every pixel of the inspection view") };
        break;
    case 3: // 规划师：蓝图路径 + 节点点亮
        list = { tr("Planning the inspection route: locate, measure, judge"),
                 tr("Lighting up the flow nodes one by one"),
                 tr("Scheduling every step of hand-eye calibration") };
        break;
    default: // 测试员：放大镜扫描 + PASS 图章
        list = { tr("Verifying results item by item, PASS!"),
                 tr("Zooming into every defect pixel"),
                 tr("Checklist all green, ready to ship") };
        break;
    }
    return list.at(QRandomGenerator::global()->bounded(list.size()));
}

QPixmap AIChatLoadingOverlay::scenePixmap(int role, qint64 t)
{
    const qint64 quant = t / kFrameMs;
    FrameCache& c = _frameCache[role];
    if (c.quant == quant && !c.pix.isNull())
        return c.pix;
    c.pix = sceneAnim(role).renderPixmap(QSize(600, 338), 2.0, double(quant * kFrameMs));
    c.quant = quant;
    return c.pix;
}

QPixmap AIChatLoadingOverlay::avatarPixmap(int role, int gender)
{
    const QString key = QStringLiteral("%1-%2").arg(role).arg(gender);
    auto it = _avatarCache.find(key);
    if (it != _avatarCache.end())
        return it.value();
    const QString path = QStringLiteral(":/svg/avatar-%1-%2.svg")
                             .arg(QString::fromLatin1(kRoleFiles[role]),
                                  gender == 0 ? QStringLiteral("m") : QStringLiteral("f"));
    QSvgRenderer renderer(path);
    QPixmap px(120, 132); // 60x66 逻辑像素 @2x
    px.fill(Qt::transparent);
    QPainter p(&px);
    renderer.render(&p);
    p.end();
    px.setDevicePixelRatio(2.0);
    _avatarCache.insert(key, px);
    return px;
}

void AIChatLoadingOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), _dark ? QColor(QStringLiteral("#1a1a1a")) : QColor(QStringLiteral("#ffffff")));
    if (_personas.isEmpty())
        return;
    const qint64 t = _clock.elapsed();
    if (t - _swapStart >= kSwapMs) {
        _previous = _current;
        if (_personas.size() > 1) {
            int next = _current;
            while (next == _current)
                next = QRandomGenerator::global()->bounded(_personas.size());
            _current = next;
        }
        _swapStart = t;
    }
    const double fade = (_previous >= 0) ? qMin(1.0, double(t - _swapStart) / double(kFadeMs)) : 1.0;
    const double bob = 3.0 * std::sin(2.0 * kPi * double(t) / 1800.0);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const QSizeF sceneSize(300, 168.75); // 16:9
    const QPointF center(width() / 2.0, height() / 2.0 - 40.0);
    const QRectF sceneRect(center.x() - sceneSize.width() / 2,
                           center.y() - sceneSize.height() / 2 + bob,
                           sceneSize.width(), sceneSize.height());

    auto drawPersona = [&](int idx, double opacity) {
        const Persona& per = _personas[idx];
        p.setOpacity(opacity);
        p.drawPixmap(sceneRect.toRect(), scenePixmap(per.role, t));
        // 头像徽章：压在场景左下角，白底 + 职业强调色描边
        const double av = 60.0;
        const QPointF ac(sceneRect.left() + 36.0, sceneRect.bottom() - 34.0);
        p.setPen(QPen(QColor(QString::fromLatin1(kRoleAccents[per.role])), 2.2));
        p.setBrush(Qt::white);
        p.drawEllipse(ac, av / 2, av / 2);
        QPainterPath clip;
        clip.addEllipse(ac, av / 2 - 2.5, av / 2 - 2.5);
        p.setClipPath(clip);
        const double aw = 46.0, ah = aw * 132.0 / 120.0;
        p.drawPixmap(QRectF(ac.x() - aw / 2, ac.y() - ah / 2 + 1.0, aw, ah).toRect(),
                     avatarPixmap(per.role, per.gender));
        p.setClipping(false);
    };
    if (_previous >= 0 && fade < 1.0)
        drawPersona(_previous, 1.0 - fade);
    drawPersona(_current, fade);
    p.setOpacity(1.0);

    // 人设名 · 身份 / 随机文案 / 三点脉冲（文本不随场景浮动）
    const Persona& cur = _personas[_current];
    const QColor textColor = _dark ? QColor(QStringLiteral("#999999")) : QColor(QStringLiteral("#666666"));
    const int textTop = int(center.y() + sceneSize.height() / 2 + 12);
    {
        QFont f = font();
        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(textColor);
        const QString caption = cur.name.isEmpty()
                                    ? roleLabel(cur.role)
                                    : cur.name + QStringLiteral(" · ") + roleLabel(cur.role);
        p.drawText(QRect(0, textTop, width(), 20), Qt::AlignHCenter | Qt::AlignVCenter, caption);
    }
    {
        QFont f = font();
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(QColor(QString::fromLatin1(kRoleAccents[cur.role])));
        const QString line = QFontMetrics(f).elidedText(cur.tagline, Qt::ElideRight, width() - 60);
        p.drawText(QRect(0, textTop + 24, width(), 18), Qt::AlignHCenter | Qt::AlignVCenter, line);
    }
    const int phase = int((t / 320) % 3);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 3; ++i) {
        QColor c = textColor;
        c.setAlphaF(i == phase ? 1.0 : 0.22);
        p.setBrush(c);
        p.drawEllipse(QPointF(center.x() + (i - 1) * 14, textTop + 54), 3.2, 3.2);
    }
}

void AIChatLoadingOverlay::hideEvent(QHideEvent* event)
{
    _timer.stop();
    QWidget::hideEvent(event);
}
