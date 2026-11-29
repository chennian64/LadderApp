#include "MarkdownRender.h"
Q_INVOKABLE void MarkdownRender::setContent(const QString &content) {
    if(_content!=content){
        _content=content;
        Q_EMIT markdownChanged(content);
    }
}
Q_INVOKABLE void MarkdownRender::triggerAction(const QString& action, int data)
{
    Q_EMIT actionTriggered(action, data);
}
Q_INVOKABLE void MarkdownRender::setTheme(const QString &theme)
{
    if(_theme!=theme){
        _theme=theme;
        Q_EMIT themeChanged(theme);
    }
}
