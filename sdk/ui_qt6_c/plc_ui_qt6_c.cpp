#define PLC_UI_C_EXPORTS
#include "plc_ui_qt6_c.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <cstdlib>
#include <cstring>
#include <string>

#include "EditorHostOptions.h"
#include "EditorWindow.h"
#include "MDialog.h"
#include "Theme.h"

namespace {

char* AllocCString(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (!p) return nullptr;
    std::memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
    return p;
}

}  // namespace

struct plc_qt6_ui_s {
    QPointer<EditorWindow> win;
    plc_ui_event_cb cb = nullptr;
    void* userData = nullptr;
    bool ownsWidget = true;
};

extern "C" {

PLC_UI_API plc_qt6_ui_t PLC_CALL plc_qt6_ui_create(
    void* parent_qwidget,
    int32_t host_mode,
    int32_t view_mode,
    uint32_t ui_flags,
    const char* target_pou,
    const char* theme) {
    try {
        ladderapp::InitEditorCoreResources();
        ladderapp::InstallEditorLadderCallbacks(false);
        MDialog::SetChromeEnabled(false);

        auto* parent = static_cast<QWidget*>(parent_qwidget);
        ladderapp::EditorHostOptions opts;
        opts.hostMode = static_cast<ladderapp::EditorHostMode>(host_mode);
        opts.viewMode = static_cast<ladderapp::EditorViewMode>(view_mode);
        opts.uiFlags = ui_flags;
        opts.targetPou = target_pou ? QString::fromUtf8(target_pou) : QString();
        opts.skipLayoutRestore = true;

        auto* win = new EditorWindow(opts, parent);
        win->setScopedTheme(true);
        win->setSkipClosePrompt(true);
        if (opts.hostMode == ladderapp::EditorHostMode::Embedded && parent != nullptr) {
            win->setWindowFlags(Qt::Widget);
        }
        const ladderapp::Theme th =
            (theme && std::strcmp(theme, "light") == 0) ? ladderapp::Theme::Light : ladderapp::Theme::Dark;
        win->applyHostTheme(th);

        auto* h = new plc_qt6_ui_s();
        h->win = win;
        h->ownsWidget = (parent == nullptr);

        QObject::connect(win, &EditorWindow::projectLoaded, win, [h]() {
            if (h->cb) h->cb(h->userData, "project_loaded", "{}");
        });
        QObject::connect(win, &EditorWindow::projectDirtyChanged, win, [h](bool dirty) {
            if (h->cb) {
                const std::string p = dirty ? "{\"dirty\":true}" : "{\"dirty\":false}";
                h->cb(h->userData, "dirty_changed", p.c_str());
            }
        });
        QObject::connect(win, &EditorWindow::deviceConnectionChanged, win, [h](bool up) {
            if (h->cb) {
                const std::string p = up ? "{\"connected\":true}" : "{\"connected\":false}";
                h->cb(h->userData, "device_connection_changed", p.c_str());
            }
        });
        QObject::connect(win, &EditorWindow::hostCloseRequested, win, [h]() {
            if (h->cb) h->cb(h->userData, "window_closed", "{}");
        });

        return h;
    } catch (...) {
        return nullptr;
    }
}

PLC_UI_API void PLC_CALL plc_qt6_ui_destroy(plc_qt6_ui_t ui) {
    if (!ui) return;
    ui->cb = nullptr;
    if (ui->win) {
        ui->win->setSkipClosePrompt(true);
        ui->win->close();
        delete ui->win.data();
    }
    delete ui;
}

PLC_UI_API void* PLC_CALL plc_qt6_ui_widget(plc_qt6_ui_t ui) {
    return (ui && ui->win) ? static_cast<void*>(ui->win.data()) : nullptr;
}

PLC_UI_API void PLC_CALL plc_qt6_ui_free_string(char* p) {
    std::free(p);
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_view_mode(
    plc_qt6_ui_t ui, int32_t view_mode, const char* target_pou) {
    if (!ui || !ui->win) return PLC_ERR_INVALID_ARG;
    ui->win->setHostViewMode(
        static_cast<ladderapp::EditorViewMode>(view_mode),
        target_pou ? QString::fromUtf8(target_pou) : QString());
    return PLC_OK;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_theme(
    plc_qt6_ui_t ui, const char* theme) {
    if (!ui || !ui->win) return PLC_ERR_INVALID_ARG;
    ui->win->applyHostTheme(
        (theme && std::strcmp(theme, "light") == 0) ? ladderapp::Theme::Light : ladderapp::Theme::Dark);
    return PLC_OK;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_project_file(
    plc_qt6_ui_t ui, const char* ldproj_path) {
    if (!ui || !ui->win || !ldproj_path) return PLC_ERR_INVALID_ARG;
    return ui->win->loadProjectFile(QString::fromUtf8(ldproj_path)) ? PLC_OK : PLC_ERR_IO;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_project_json(
    plc_qt6_ui_t ui, const char* project_json) {
    if (!ui || !ui->win || !project_json) return PLC_ERR_INVALID_ARG;
    QString why;
    return ui->win->loadProjectFromString(QString::fromUtf8(project_json), &why) ? PLC_OK : PLC_ERR_PARSE;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_get_project_json(
    plc_qt6_ui_t ui, char** out_project_json) {
    if (!ui || !ui->win || !out_project_json) return PLC_ERR_INVALID_ARG;
    QString why;
    const QString out = ui->win->saveProjectToString(&why);
    if (out.isEmpty()) return PLC_ERR_INTERNAL;
    *out_project_json = AllocCString(out.toUtf8().toStdString());
    return *out_project_json ? PLC_OK : PLC_ERR_INTERNAL;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_pou(
    plc_qt6_ui_t ui, const char* pou_name) {
    if (!ui || !ui->win || !pou_name) return PLC_ERR_INVALID_ARG;
    ui->win->openPou(QString::fromUtf8(pou_name));
    return PLC_OK;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_compile_check(
    plc_qt6_ui_t ui, char** out_diags_json) {
    if (!ui || !ui->win || !out_diags_json) return PLC_ERR_INVALID_ARG;
    const QJsonObject res = ui->win->compileCheckCurrent();
    *out_diags_json = AllocCString(
        QJsonDocument(res).toJson(QJsonDocument::Compact).toStdString());
    return *out_diags_json ? PLC_OK : PLC_ERR_INTERNAL;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_connect_device(
    plc_qt6_ui_t ui, const char* host, uint16_t la1_port) {
    if (!ui || !ui->win || !host || la1_port == 0) return PLC_ERR_INVALID_ARG;
    return ui->win->connectDeviceHost(QString::fromUtf8(host), la1_port) ? PLC_OK : PLC_ERR_NET;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_disconnect_device(plc_qt6_ui_t ui) {
    if (!ui || !ui->win) return PLC_ERR_INVALID_ARG;
    ui->win->disconnectDeviceHost();
    return PLC_OK;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_download_to_device(
    plc_qt6_ui_t ui, int32_t online_change) {
    if (!ui || !ui->win) return PLC_ERR_INVALID_ARG;
    QString why;
    return ui->win->downloadToDeviceHost(online_change != 0, &why) ? PLC_OK : PLC_ERR_NET;
}

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_event_callback(
    plc_qt6_ui_t ui, plc_ui_event_cb cb, void* user_data) {
    if (!ui) return PLC_ERR_INVALID_ARG;
    ui->cb = cb;
    ui->userData = user_data;
    return PLC_OK;
}

}  // extern "C"
