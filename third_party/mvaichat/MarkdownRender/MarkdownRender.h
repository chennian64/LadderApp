#pragma once
#include "mddefines.h"
#include <QObject>
class MDLIB_EXPORT MarkdownRender : public QObject {
    Q_OBJECT
public:
    explicit MarkdownRender(QObject *parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE QString getMarkdownContent() const {
        return _content;
    }
    Q_INVOKABLE QString getTheme() const {
        return _theme;
    }
    Q_INVOKABLE void setContent(const QString &content);

    Q_INVOKABLE void setTheme(const QString &theme);

    Q_INVOKABLE void triggerAction(const QString& action, int data);

Q_SIGNALS:
    void markdownChanged(const QString& md);
    void themeChanged(const QString& theme);
    void actionTriggered(const QString& action, int data);
private:
    QString _content;
    QString _theme;
};
