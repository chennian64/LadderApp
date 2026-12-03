#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QString>
#include <QTimer>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "AppLanguage.h"
#include "EditorHostOptions.h"
#include "EditorWindow.h"
#include "MDialog.h"
#include "Theme.h"

namespace {

bool WriteExact(HANDLE h, const void* data, DWORD len) {
    const char* p = static_cast<const char*>(data);
    DWORD sent = 0;
    while (sent < len) {
        DWORD w = 0;
        if (!::WriteFile(h, p + sent, len - sent, &w, nullptr) || w == 0) {
            return false;
        }
        sent += w;
    }
    return true;
}

bool ReadExact(HANDLE h, void* data, DWORD len) {
    char* p = static_cast<char*>(data);
    DWORD got = 0;
    while (got < len) {
        DWORD r = 0;
        if (!::ReadFile(h, p + got, len - got, &r, nullptr) || r == 0) {
            return false;
        }
        got += r;
    }
    return true;
}

bool WritePacket(HANDLE h, const QByteArray& payload) {
    const std::uint32_t len = static_cast<std::uint32_t>(payload.size());
    if (!WriteExact(h, &len, sizeof(len))) return false;
    if (len == 0) return true;
    return WriteExact(h, payload.constData(), len);
}

bool ReadPacket(HANDLE h, QByteArray& out) {
    std::uint32_t len = 0;
    if (!ReadExact(h, &len, sizeof(len))) return false;
    if (len > 32u * 1024u * 1024u) return false;
    out.resize(static_cast<int>(len));
    if (len == 0) return true;
    return ReadExact(h, out.data(), len);
}

struct WindowEntry {
    EditorWindow* win = nullptr;
    ladderapp::EditorHostMode hostMode = ladderapp::EditorHostMode::Standalone;
    HWND parentOrOwner = nullptr;
    HWND hwnd = nullptr;
    int x = 0;
    int y = 0;
    int w = 1280;
    int h = 800;
};

class HostServer {
public:
    std::wstring cmdPipeName;
    std::wstring evtPipeName;
    HANDLE hCmdPipe = INVALID_HANDLE_VALUE;
    HANDLE hEvtPipe = INVALID_HANDLE_VALUE;
    std::mutex evtMtx;
    std::atomic<bool> stopping{false};
    int nextWinId = 1;
    std::map<int, WindowEntry> windows;

    void PushEvent(int winId, const QString& eventName, const QJsonObject& payload) {
        QJsonObject msg;
        msg.insert(QStringLiteral("window_id"), winId);
        msg.insert(QStringLiteral("event"), eventName);
        msg.insert(QStringLiteral("payload"), payload);
        const QByteArray bytes = QJsonDocument(msg).toJson(QJsonDocument::Compact);
        std::lock_guard<std::mutex> lk(evtMtx);
        if (hEvtPipe != INVALID_HANDLE_VALUE) {
            WritePacket(hEvtPipe, bytes);
        }
    }

    static void ApplyEmbeddedWin32Style(WindowEntry& e) {
        if (!e.hwnd) return;
        if (e.hostMode == ladderapp::EditorHostMode::Embedded && e.parentOrOwner != nullptr) {
            LONG_PTR style = ::GetWindowLongPtrW(e.hwnd, GWL_STYLE);
            style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
            style |= (WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
            ::SetWindowLongPtrW(e.hwnd, GWL_STYLE, style);
            ::SetParent(e.hwnd, e.parentOrOwner);
            ::SetWindowPos(e.hwnd, nullptr, e.x, e.y, e.w, e.h,
                           SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
        } else if (e.hostMode == ladderapp::EditorHostMode::Owned && e.parentOrOwner != nullptr) {
            ::SetWindowLongPtrW(e.hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(e.parentOrOwner));
        }
    }

    QJsonObject HandleCommandOnGuiThread(const QJsonObject& req) {
        const QString cmd = req.value(QStringLiteral("cmd")).toString();
        const QJsonObject params = req.value(QStringLiteral("params")).toObject();
        QJsonObject resp;
        resp.insert(QStringLiteral("ok"), false);

        if (cmd == QStringLiteral("ping")) {
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }

        if (cmd == QStringLiteral("shutdown")) {
            for (auto& kv : windows) {
                if (kv.second.win) {
                    kv.second.win->setSkipClosePrompt(true);
                    kv.second.win->close();
                    kv.second.win->deleteLater();
                }
            }
            windows.clear();
            resp.insert(QStringLiteral("ok"), true);
            QTimer::singleShot(10, qApp, &QApplication::quit);
            return resp;
        }

        if (cmd == QStringLiteral("create")) {
            const int hm = params.value(QStringLiteral("host_mode")).toInt(0);
            const int vm = params.value(QStringLiteral("view_mode")).toInt(0);
            const unsigned flags = static_cast<unsigned>(params.value(QStringLiteral("ui_flags")).toInt(0));
            const QString targetPou = params.value(QStringLiteral("target_pou")).toString();
            const QString theme = params.value(QStringLiteral("theme")).toString(QStringLiteral("dark"));
            const quint64 rawHwnd = static_cast<quint64>(params.value(QStringLiteral("parent_hwnd")).toDouble(0));
            const int x = params.value(QStringLiteral("x")).toInt(0);
            const int y = params.value(QStringLiteral("y")).toInt(0);
            const int w = params.value(QStringLiteral("width")).toInt(1280);
            const int h = params.value(QStringLiteral("height")).toInt(800);

            ladderapp::EditorHostOptions opts;
            opts.hostMode = static_cast<ladderapp::EditorHostMode>(hm);
            opts.viewMode = static_cast<ladderapp::EditorViewMode>(vm);
            opts.uiFlags = flags;
            opts.targetPou = targetPou;
            opts.skipLayoutRestore = true;

            if (theme.compare(QStringLiteral("light"), Qt::CaseInsensitive) == 0) {
                ladderapp::SwitchTheme(ladderapp::Theme::Light);
            } else {
                ladderapp::SwitchTheme(ladderapp::Theme::Dark);
            }

            auto* win = new EditorWindow(opts, nullptr);
            win->setSkipClosePrompt(true);
            if (opts.hostMode == ladderapp::EditorHostMode::Embedded) {
                win->setWindowFlags(Qt::FramelessWindowHint);
            }
            win->resize(w > 0 ? w : 1280, h > 0 ? h : 800);
            win->show();

            WindowEntry entry;
            entry.win = win;
            entry.hostMode = opts.hostMode;
            entry.parentOrOwner = reinterpret_cast<HWND>(static_cast<uintptr_t>(rawHwnd));
            entry.hwnd = reinterpret_cast<HWND>(win->winId());
            entry.x = x;
            entry.y = y;
            entry.w = w > 0 ? w : 1280;
            entry.h = h > 0 ? h : 800;
            ApplyEmbeddedWin32Style(entry);
            if (opts.hostMode == ladderapp::EditorHostMode::Embedded && entry.hwnd) {
                ::ShowWindow(entry.hwnd, SW_SHOW);
                win->resize(entry.w, entry.h);
            }

            const int id = nextWinId++;
            windows.emplace(id, entry);

            QObject::connect(win, &EditorWindow::projectLoaded, win, [this, id]() {
                PushEvent(id, QStringLiteral("project_loaded"), QJsonObject{});
            });
            QObject::connect(win, &EditorWindow::projectDirtyChanged, win, [this, id](bool dirty) {
                PushEvent(id, QStringLiteral("dirty_changed"), QJsonObject{{QStringLiteral("dirty"), dirty}});
            });
            QObject::connect(win, &EditorWindow::deviceConnectionChanged, win, [this, id](bool up) {
                PushEvent(id, QStringLiteral("device_connection_changed"), QJsonObject{{QStringLiteral("connected"), up}});
            });
            QObject::connect(win, &EditorWindow::hostCloseRequested, win, [this, id]() {
                PushEvent(id, QStringLiteral("window_closed"), QJsonObject{});
            });

            resp.insert(QStringLiteral("ok"), true);
            resp.insert(QStringLiteral("window_id"), id);
            resp.insert(QStringLiteral("hwnd"), static_cast<double>(reinterpret_cast<uintptr_t>(entry.hwnd)));
            return resp;
        }

        const int winId = params.value(QStringLiteral("window_id")).toInt(0);
        auto it = windows.find(winId);
        if (it == windows.end() || it->second.win == nullptr) {
            resp.insert(QStringLiteral("error"), QStringLiteral("invalid window_id"));
            return resp;
        }
        WindowEntry& entry = it->second;
        EditorWindow* win = entry.win;

        if (cmd == QStringLiteral("destroy")) {
            if (entry.hostMode == ladderapp::EditorHostMode::Embedded && entry.hwnd) {
                ::ShowWindow(entry.hwnd, SW_HIDE);
                ::SetParent(entry.hwnd, nullptr);
            }
            win->setSkipClosePrompt(true);
            win->close();
            win->deleteLater();
            windows.erase(it);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("show")) {
            const bool vis = params.value(QStringLiteral("visible")).toBool(true);
            if (entry.hostMode == ladderapp::EditorHostMode::Embedded && entry.hwnd) {
                ::ShowWindow(entry.hwnd, vis ? SW_SHOW : SW_HIDE);
            } else {
                win->setVisible(vis);
            }
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("set_bounds")) {
            const int x = params.value(QStringLiteral("x")).toInt(entry.x);
            const int y = params.value(QStringLiteral("y")).toInt(entry.y);
            const int w = params.value(QStringLiteral("width")).toInt(entry.w);
            const int h = params.value(QStringLiteral("height")).toInt(entry.h);
            entry.x = x; entry.y = y; entry.w = w; entry.h = h;
            if (entry.hwnd) {
                ::MoveWindow(entry.hwnd, x, y, w, h, TRUE);
            }
            win->resize(w, h);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("set_view_mode")) {
            const int vm = params.value(QStringLiteral("view_mode")).toInt(0);
            const QString pou = params.value(QStringLiteral("target_pou")).toString();
            win->setHostViewMode(static_cast<ladderapp::EditorViewMode>(vm), pou);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("set_flags")) {
            const unsigned fl = static_cast<unsigned>(params.value(QStringLiteral("ui_flags")).toInt(0));
            win->setHostUiFlags(fl);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("set_theme")) {
            const QString theme = params.value(QStringLiteral("theme")).toString(QStringLiteral("dark"));
            win->applyHostTheme(
                theme.compare(QStringLiteral("light"), Qt::CaseInsensitive) == 0
                    ? ladderapp::Theme::Light
                    : ladderapp::Theme::Dark);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("open_project_file")) {
            const QString path = params.value(QStringLiteral("path")).toString();
            const bool ok = win->loadProjectFile(path);
            resp.insert(QStringLiteral("ok"), ok);
            if (!ok) resp.insert(QStringLiteral("error"), QStringLiteral("loadProjectFile failed"));
            return resp;
        }
        if (cmd == QStringLiteral("open_project_json")) {
            const QString text = params.value(QStringLiteral("json")).toString();
            QString why;
            const bool ok = win->loadProjectFromString(text, &why);
            resp.insert(QStringLiteral("ok"), ok);
            if (!ok) resp.insert(QStringLiteral("error"), why);
            return resp;
        }
        if (cmd == QStringLiteral("save_project_file")) {
            const QString path = params.value(QStringLiteral("path")).toString();
            const bool ok = win->saveProjectSnapshot(path);
            resp.insert(QStringLiteral("ok"), ok);
            if (!ok) resp.insert(QStringLiteral("error"), QStringLiteral("saveProjectSnapshot failed"));
            return resp;
        }
        if (cmd == QStringLiteral("get_project_json")) {
            QString why;
            const QString out = win->saveProjectToString(&why);
            resp.insert(QStringLiteral("ok"), !out.isEmpty());
            if (!out.isEmpty()) resp.insert(QStringLiteral("json"), out);
            else resp.insert(QStringLiteral("error"), why);
            return resp;
        }
        if (cmd == QStringLiteral("open_pou")) {
            const QString pou = params.value(QStringLiteral("pou")).toString();
            win->openPou(pou);
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("compile_check")) {
            const QJsonObject res = win->compileCheckCurrent();
            resp.insert(QStringLiteral("ok"), true);
            resp.insert(QStringLiteral("result"), res);
            return resp;
        }
        if (cmd == QStringLiteral("connect_device")) {
            const QString host = params.value(QStringLiteral("host")).toString();
            const quint16 port = static_cast<quint16>(params.value(QStringLiteral("port")).toInt(0));
            const bool ok = win->connectDeviceHost(host, port);
            resp.insert(QStringLiteral("ok"), ok);
            if (!ok) resp.insert(QStringLiteral("error"), QStringLiteral("invalid host or port"));
            return resp;
        }
        if (cmd == QStringLiteral("disconnect_device")) {
            win->disconnectDeviceHost();
            resp.insert(QStringLiteral("ok"), true);
            return resp;
        }
        if (cmd == QStringLiteral("download_to_device")) {
            const bool oc = params.value(QStringLiteral("online_change")).toBool(false);
            QString why;
            const bool ok = win->downloadToDeviceHost(oc, &why);
            resp.insert(QStringLiteral("ok"), ok);
            if (!ok) resp.insert(QStringLiteral("error"), why);
            return resp;
        }

        resp.insert(QStringLiteral("error"), QStringLiteral("unknown command: ") + cmd);
        return resp;
    }

    void RunPipeLoop() {
        hCmdPipe = ::CreateNamedPipeW(
            cmdPipeName.c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1,
            1024 * 1024,
            1024 * 1024,
            0,
            nullptr);
        hEvtPipe = ::CreateNamedPipeW(
            evtPipeName.c_str(),
            PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1,
            256 * 1024,
            64 * 1024,
            0,
            nullptr);
        if (hCmdPipe == INVALID_HANDLE_VALUE || hEvtPipe == INVALID_HANDLE_VALUE) {
            QMetaObject::invokeMethod(qApp, &QApplication::quit, Qt::QueuedConnection);
            return;
        }

        if (!::ConnectNamedPipe(hCmdPipe, nullptr) && ::GetLastError() != ERROR_PIPE_CONNECTED) {
            QMetaObject::invokeMethod(qApp, &QApplication::quit, Qt::QueuedConnection);
            return;
        }
        if (!::ConnectNamedPipe(hEvtPipe, nullptr) && ::GetLastError() != ERROR_PIPE_CONNECTED) {
            QMetaObject::invokeMethod(qApp, &QApplication::quit, Qt::QueuedConnection);
            return;
        }

        QByteArray reqBytes;
        while (!stopping.load(std::memory_order_acquire)) {
            if (!ReadPacket(hCmdPipe, reqBytes)) {
                break;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(reqBytes);
            QJsonObject req = doc.isObject() ? doc.object() : QJsonObject{};
            const int reqId = req.value(QStringLiteral("id")).toInt(0);

            QJsonObject resp;
            QMetaObject::invokeMethod(
                qApp,
                [this, &req, &resp]() { resp = HandleCommandOnGuiThread(req); },
                Qt::BlockingQueuedConnection);
            resp.insert(QStringLiteral("id"), reqId);

            if (!WritePacket(hCmdPipe, QJsonDocument(resp).toJson(QJsonDocument::Compact))) {
                break;
            }
        }

        {
            std::lock_guard<std::mutex> lk(evtMtx);
            if (hEvtPipe != INVALID_HANDLE_VALUE) {
                ::CloseHandle(hEvtPipe);
                hEvtPipe = INVALID_HANDLE_VALUE;
            }
        }
        if (hCmdPipe != INVALID_HANDLE_VALUE) {
            ::CloseHandle(hCmdPipe);
            hCmdPipe = INVALID_HANDLE_VALUE;
        }
        QMetaObject::invokeMethod(qApp, &QApplication::quit, Qt::QueuedConnection);
    }
};

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    ladderapp::InitEditorCoreResources();
    QApplication::setOrganizationName(QStringLiteral("LadderApp"));
    QApplication::setApplicationName(QStringLiteral("LadderEditorHost"));

    ladderapp::InstallAppTranslators();
    ladderapp::ApplySavedTheme(app);
    app.setWindowIcon(QIcon(QStringLiteral(":/res/svg/app.svg")));
    MDialog::InstallAutoChrome();
    ladderapp::InstallEditorLadderCallbacks(true);
    EditorWindow::SetQuietMode(true);

    HostServer server;
    const QStringList args = app.arguments();
    for (int i = 1; i + 1 < args.size(); ++i) {
        if (args[i] == QStringLiteral("--cmd-pipe")) {
            server.cmdPipeName = args[i + 1].toStdWString();
        } else if (args[i] == QStringLiteral("--evt-pipe")) {
            server.evtPipeName = args[i + 1].toStdWString();
        }
    }
    if (server.cmdPipeName.empty() || server.evtPipeName.empty()) {
        return 2;
    }

    std::thread ioThread([&server]() { server.RunPipeLoop(); });
    const int rc = app.exec();
    server.stopping.store(true, std::memory_order_release);
    if (ioThread.joinable()) ioThread.join();
    return rc;
}
