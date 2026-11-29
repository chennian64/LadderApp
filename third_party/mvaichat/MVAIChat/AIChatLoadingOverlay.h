#pragma once

#include <QWidget>
#include <QJsonArray>
#include <QPixmap>
#include <QElapsedTimer>
#include <QHash>
#include <QTimer>

// 启动加载遮罩：随机轮播 svg/anim-*.svg 场景（程序员/文员/设计师/规划师/测试员）。
// 场景是 SMIL 动画 SVG，QSvgRenderer 不支持 SMIL，用 MVUtil/SmilSvgAnim 按帧改写属性后
// 离屏渲染，原生播放动画；
// 场景左下角叠加对应职业的拟人头像（svg/avatar-职业-性别.svg，随机性别），
// 下方显示人设名 · 身份与一条结合职业主题和软件功能的随机文案，三点脉冲收尾。
class AIChatLoadingOverlay : public QWidget
{
    Q_OBJECT
public:
    AIChatLoadingOverlay(const QJsonArray& personas, bool dark, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Persona { QString name; int role; int gender; QString tagline; };
    QPixmap avatarPixmap(int role, int gender);
    QPixmap scenePixmap(int role, qint64 t);
    QString roleLabel(int role) const;
    QString randomTagline(int role) const;

    QList<Persona> _personas;
    bool _dark;
    QTimer _timer;
    QElapsedTimer _clock;
    int _current = 0;
    int _previous = -1;
    qint64 _swapStart = 0;
    QHash<QString, QPixmap> _avatarCache;
    struct FrameCache { qint64 quant = -1; QPixmap pix; };
    QHash<int, FrameCache> _frameCache; // role → 最近一帧（淡入淡出交叠期两份）
};
