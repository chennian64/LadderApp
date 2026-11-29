#ifndef CUSTOMWEBPAGE_H
#define CUSTOMWEBPAGE_H
#include <QWebEnginePage>
#include <QFileDialog>
#include <QMimeDatabase>
class CustomWebPage:public QWebEnginePage
{
    Q_OBJECT
public:
    using QWebEnginePage::QWebEnginePage;

    void javaScriptConsoleMessage(
        JavaScriptConsoleMessageLevel level,
        const QString &message,
        int lineNumber,
        const QString &sourceID
        ) override {
        if(level==JavaScriptConsoleMessageLevel::ErrorMessageLevel){
            if(message.contains("Unexpected token"))
                return;
            qCritical()<<"[JSEngine Error][URL:"<<url().toString()<<"]"<<sourceID<<"Line"<<lineNumber <<":"<< message;
        }
        else if(level==JavaScriptConsoleMessageLevel::WarningMessageLevel)
            qWarning()<<"[JSEngine Warning] Line" << lineNumber<<":"<<message;
        else
            qInfo()<<"[JSEngine Info] Line"<<lineNumber<<":"<<message;
    }
    QStringList chooseFiles(FileSelectionMode mode,const QStringList &oldFiles,const QStringList &acceptedMimeTypes) override;
signals:
    void devToolsRequested();
protected:
    bool event(QEvent *e) override;
};

#endif // CUSTOMWEBPAGE_H
