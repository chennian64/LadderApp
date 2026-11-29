#ifndef CUSTOMWEBVIEW_H
#define CUSTOMWEBVIEW_H
#include <QWidget>
#include <QWebEngineView>
#include <QTimer>
#include <QResizeEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QShortcut>
#include "mddefines.h"

// Drag payload contract, shared with the SSH file tree (MVAIChat/FileManagerPanel).
// A remote row has no local file to point at: its path only exists on the far side.
// The tree therefore puts the remote absolute POSIX path into kRemoteDropMime, and
// dropEvent() forwards every such path prefixed with kRemoteDropPrefix so that the
// receiver can tell it apart from a local path. Remote paths must never be passed
// through QDir::toNativeSeparators(): that would rewrite "/home/dev/a.cpp" into
// "\home\dev\a.cpp" and no remote file tool would ever find it again.
inline constexpr auto kRemoteDropMime = "application/x-mv-remote-path";
inline constexpr auto kRemoteDropPrefix = "ssh://";

class MDLIB_EXPORT CustomWebView:public QWebEngineView
{
    Q_OBJECT
public:
    CustomWebView(QWidget *parent = nullptr);
    void setUpPage();
    void toggleDevTools();
    void closeDevTools();
signals:
    void fileDropped(const QString& filePath);
protected:
    void dropEvent(QDropEvent *event) override;
private slots:
    void onLoadFinished(bool success);
    void forceReRender();
    void onDevToolsRequested();
private:
    void setupWebEngine();
private:
    bool _isFirstLoad{true};
    QWebEngineView* _devToolsView{nullptr};
};

#endif // CUSTOMWEBVIEW_H
