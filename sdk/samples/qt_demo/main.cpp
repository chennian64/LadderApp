#include "ladder_sdk.hpp"
#include "plc_ui_qt6_c.h"

#include <QApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>

#include <cstdio>
#include <string>

namespace {

const char* kDemoProjectJson = R"json({
  "format": 6,
  "ethercat": {
    "cycleUs": 5000,
    "axes": [],
    "ioBits": []
  },
  "io": {
    "mode": "virtual",
    "inputBytes": 4,
    "outputBytes": 4,
    "map": []
  },
  "pous": [
    {
      "name": "Main",
      "kind": "program",
      "language": "st",
      "text": "PROGRAM Main\nVAR\n  cnt : DINT := 0;\n  gain : REAL := 1.5;\n  in0 AT %IX0.0 : BOOL;\n  out0 AT %QX0.0 : BOOL;\nEND_VAR\ncnt := cnt + 1;\nout0 := in0;\nEND_PROGRAM\n"
    },
    {
      "name": "SafetyLd",
      "kind": "program",
      "language": "ld",
      "ladder": {
        "Cycle": 10000,
        "Rungs": [
          {
            "Type": 2,
            "Series": [
              { "Type": 16, "Contacts": { "Name": "X0", "Negated": 0, "Rising": 0, "Falling": 0 } },
              { "Type": 17, "Coil": { "Name": "Y0", "Negated": 0, "SetOnly": 0, "ResetOnly": 0 } }
            ]
          }
        ]
      }
    }
  ]
})json";

class QtHostDemoWindow : public QMainWindow {
public:
    QtHostDemoWindow() {
        setWindowTitle(QStringLiteral("Qt6 Host App + LadderApp SDK Demo"));
        resize(1380, 860);

        // 1. Start in-process Runtime (pure C SDK, zero Qt inside runtime)
        plc_rt_options_t rtOpts;
        plc_rt_options_init(&rtOpts);
        rtOpts.fake_mode = 1;
        rtOpts.io_mode = "virtual";
        rtOpts.cycle_us = 5000;
        if (runtime_.Create(rtOpts)) {
            runtime_.LoadJson(kDemoProjectJson);
            runtime_.StartEtherCat("");
            runtime_.StartScan();
            runtime_.StartDeviceServer(0, &devPort_);
        }

        auto* central = new QWidget(this);
        auto* root = new QVBoxLayout(central);

        // Top control bar (host app's own native Qt controls)
        auto* bar = new QHBoxLayout;
        lblStatus_ = new QLabel(QStringLiteral("Runtime port: %1").arg(devPort_), this);
        chkInput0_ = new QCheckBox(QStringLiteral("%IX0.0 Input"), this);
        btnPopupOwned_ = new QPushButton(QStringLiteral("弹窗模式 (Owned IDE)"), this);
        btnConnectDev_ = new QPushButton(QStringLiteral("设备管理器连入本机 Runtime"), this);
        btnCompile_ = new QPushButton(QStringLiteral("编译检查"), this);
        bar->addWidget(lblStatus_, 1);
        bar->addWidget(chkInput0_);
        bar->addWidget(btnConnectDev_);
        bar->addWidget(btnCompile_);
        bar->addWidget(btnPopupOwned_);
        root->addLayout(bar);

        // Tabbed embedded modes (in-process Qt6 + individual sub-controls)
        tabs_ = new QTabWidget(this);
        root->addWidget(tabs_, 1);

        // Tab 1: Embedded Full IDE inside a host Tab (using in-process plc_ui_qt6_c.dll)
        uiFullTab_ = plc_qt6_ui_create(
            tabs_, PLC_UI_HOST_EMBEDDED, PLC_UI_VIEW_FULL_IDE,
            PLC_UI_FLAG_HIDE_AI_DOCK, nullptr, "dark");
        if (uiFullTab_) {
            plc_qt6_ui_open_project_json(uiFullTab_, kDemoProjectJson);
            if (auto* w = static_cast<QWidget*>(plc_qt6_ui_widget(uiFullTab_))) {
                tabs_->addTab(w, QStringLiteral("内嵌完整 IDE (Tab)"));
            }
        }

        // Tab 2: Individual sub-control - Pure Ladder Canvas
        uiLadderTab_ = plc_qt6_ui_create(
            tabs_, PLC_UI_HOST_EMBEDDED, PLC_UI_VIEW_LADDER_CANVAS,
            PLC_UI_FLAG_NONE, "SafetyLd", "dark");
        if (uiLadderTab_) {
            plc_qt6_ui_open_project_json(uiLadderTab_, kDemoProjectJson);
            if (auto* w = static_cast<QWidget*>(plc_qt6_ui_widget(uiLadderTab_))) {
                tabs_->addTab(w, QStringLiteral("单子控件: 梯形图画布"));
            }
        }

        // Tab 3: Individual sub-control - Variable Monitor Table
        uiMonitorTab_ = plc_qt6_ui_create(
            tabs_, PLC_UI_HOST_EMBEDDED, PLC_UI_VIEW_VAR_MONITOR,
            PLC_UI_FLAG_NONE, "Main", "dark");
        if (uiMonitorTab_) {
            plc_qt6_ui_open_project_json(uiMonitorTab_, kDemoProjectJson);
            if (auto* w = static_cast<QWidget*>(plc_qt6_ui_widget(uiMonitorTab_))) {
                tabs_->addTab(w, QStringLiteral("单子控件: 变量监控表"));
            }
        }

        // Tab 4: Individual sub-control - Device Manager
        uiDeviceTab_ = plc_qt6_ui_create(
            tabs_, PLC_UI_HOST_EMBEDDED, PLC_UI_VIEW_DEVICE_MANAGER,
            PLC_UI_FLAG_NONE, nullptr, "dark");
        if (uiDeviceTab_) {
            if (auto* w = static_cast<QWidget*>(plc_qt6_ui_widget(uiDeviceTab_))) {
                tabs_->addTab(w, QStringLiteral("单子控件: 设备管理器"));
            }
        }

        setCentralWidget(central);

        connect(chkInput0_, &QCheckBox::toggled, this, [this](bool on) {
            runtime_.SetInputBit(-1, 0, on);
        });
        connect(btnConnectDev_, &QPushButton::clicked, this, [this]() {
            if (uiDeviceTab_ && devPort_ > 0) {
                plc_qt6_ui_connect_device(uiDeviceTab_, "127.0.0.1", devPort_);
                tabs_->setCurrentIndex(3);
            }
        });
        connect(btnCompile_, &QPushButton::clicked, this, [this]() {
            if (!uiFullTab_) return;
            char* res = nullptr;
            if (plc_qt6_ui_compile_check(uiFullTab_, &res) == PLC_OK && res) {
                QMessageBox::information(this, QStringLiteral("编译检查"), QString::fromUtf8(res));
                plc_qt6_ui_free_string(res);
            }
        });
        connect(btnPopupOwned_, &QPushButton::clicked, this, [this]() {
            OpenOwnedPopup();
        });

        auto* pollTimer = new QTimer(this);
        connect(pollTimer, &QTimer::timeout, this, &QtHostDemoWindow::RefreshRuntimeVars);
        pollTimer->start(200);
    }

    ~QtHostDemoWindow() override {
        popupUi_.Reset();
        plc_qt6_ui_destroy(uiDeviceTab_);
        plc_qt6_ui_destroy(uiMonitorTab_);
        plc_qt6_ui_destroy(uiLadderTab_);
        plc_qt6_ui_destroy(uiFullTab_);
    }

    bool RunSmokeCheck() {
        RefreshRuntimeVars();
        if (!runtime_ || devPort_ == 0 || !uiFullTab_ || !uiLadderTab_ || !uiMonitorTab_ || !uiDeviceTab_) {
            return false;
        }
        char* res = nullptr;
        if (plc_qt6_ui_compile_check(uiFullTab_, &res) != PLC_OK || !res) {
            return false;
        }
        const bool compileOk = QString::fromUtf8(res).contains(QStringLiteral("\"ok\":true"));
        plc_qt6_ui_free_string(res);
        if (!compileOk) return false;
        if (plc_qt6_ui_connect_device(uiDeviceTab_, "127.0.0.1", devPort_) != PLC_OK) {
            return false;
        }
        return true;
    }

private:
    void OpenOwnedPopup() {
        plc_ui_options_t opts;
        plc_ui_options_init(&opts);
        opts.host_mode = PLC_UI_HOST_OWNED;
        opts.parent_or_owner_hwnd = static_cast<uintptr_t>(winId());
        opts.view_mode = PLC_UI_VIEW_FULL_IDE;
        opts.width = 1100;
        opts.height = 720;
        if (popupUi_.Create(opts)) {
            popupUi_.OpenProjectJson(kDemoProjectJson);
            if (devPort_ > 0) popupUi_.ConnectDevice("127.0.0.1", devPort_);
        }
    }

    void RefreshRuntimeVars() {
        int64_t cnt = 0;
        double gain = 0.0;
        bool out0 = false;
        runtime_.ReadI64("cnt", cnt);
        runtime_.ReadF64("gain", gain);
        runtime_.GetOutputBit(-1, 0, out0);
        lblStatus_->setText(
            QStringLiteral("Runtime LA1:%1 | cnt=%2 | gain=%3 | %QX0.0=%4")
                .arg(devPort_).arg(cnt).arg(gain, 0, 'f', 2).arg(out0 ? 1 : 0));
    }

    ladderapp::sdk::PlcRuntime runtime_;
    uint16_t devPort_ = 0;
    ladderapp::sdk::PlcUi popupUi_;

    plc_qt6_ui_t uiFullTab_ = nullptr;
    plc_qt6_ui_t uiLadderTab_ = nullptr;
    plc_qt6_ui_t uiMonitorTab_ = nullptr;
    plc_qt6_ui_t uiDeviceTab_ = nullptr;

    QLabel* lblStatus_ = nullptr;
    QCheckBox* chkInput0_ = nullptr;
    QPushButton* btnPopupOwned_ = nullptr;
    QPushButton* btnConnectDev_ = nullptr;
    QPushButton* btnCompile_ = nullptr;
    QTabWidget* tabs_ = nullptr;
};

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("QtHostDemo"));
    app.setApplicationName(QStringLiteral("QtHostDemo"));

    QtHostDemoWindow w;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke") {
            const bool ok = w.RunSmokeCheck();
            std::printf("plc_qt_demo --smoke: %s\n", ok ? "PASSED" : "FAILED");
            return ok ? 0 : 1;
        }
    }
    w.show();
    return app.exec();
}
