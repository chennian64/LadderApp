using System;
using System.Drawing;
using System.Threading;
using System.Windows.Forms;
using LadderApp.Sdk;

namespace LadderApp.CSharpDemo;

public sealed class MainForm : Form
{
    public const string DemoProjectJson = """
    {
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
          "text": "PROGRAM Main\nVAR\n  cnt : DINT := 0;\n  gain : REAL := 1.5;\n  msg : STRING[32] := 'dotnet';\n  in0 AT %IX0.0 : BOOL;\n  out0 AT %QX0.0 : BOOL;\nEND_VAR\ncnt := cnt + 1;\nout0 := in0;\nEND_PROGRAM\n"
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
    }
    """;

    private readonly PlcRuntime _runtime;
    private readonly PlcClient _client;
    private readonly ushort _devPort;
    private PlcUiSession? _ownedPopup;

    private readonly Label _lblLive;
    private readonly CheckBox _chkIx0;
    private readonly TabControl _tabs;
    private readonly PlcHostPanel _idePanel;
    private readonly PlcHostPanel _ladderPanel;
    private readonly PlcHostPanel _monitorPanel;
    private readonly PlcHostPanel _devicePanel;
    private readonly System.Windows.Forms.Timer _pollTimer;

    public MainForm()
    {
        Text = "C# .NET WinForms + LadderApp Soft-PLC SDK Demo";
        Width = 1400;
        Height = 880;
        StartPosition = FormStartPosition.CenterScreen;

        // 1. Create and start in-process Soft-PLC Runtime (zero Qt)
        _runtime = new PlcRuntime(new PlcRuntimeOptions
        {
            FakeMode = true,
            IoMode = "virtual",
            CycleUs = 5000,
        });
        PlcStatus loadSt = _runtime.LoadJson(DemoProjectJson);
        if (loadSt != PlcStatus.Ok)
        {
            throw new InvalidOperationException($"LoadJson failed: {loadSt} ({_runtime.LastError})");
        }
        _runtime.StartEtherCat();
        _runtime.StartScan();
        _devPort = _runtime.StartDeviceServer(0);

        // 2. Connect LA1 client to our own runtime
        _client = new PlcClient();
        _client.Connect("127.0.0.1", _devPort, 3000);

        // 3. Build host UI controls
        var topBar = new FlowLayoutPanel
        {
            Dock = DockStyle.Top,
            Height = 44,
            Padding = new Padding(8, 6, 8, 6),
            AutoSize = false,
            WrapContents = false,
        };

        _lblLive = new Label
        {
            AutoSize = true,
            Font = new Font("Consolas", 10f),
            Padding = new Padding(0, 6, 12, 0),
            Text = $"LA1:{_devPort} initializing...",
        };
        _chkIx0 = new CheckBox { Text = "%IX0.0 Input", AutoSize = true, Padding = new Padding(0, 4, 8, 0) };
        _chkIx0.CheckedChanged += (_, _) => _runtime.SetVirtualInputBit(0, _chkIx0.Checked);

        var btnPopup = new Button { Text = "弹窗模式 (Owned IDE)", AutoSize = true };
        btnPopup.Click += (_, _) => OpenOwnedIdePopup();

        var btnConnectDev = new Button { Text = "设备管理器连接 Runtime", AutoSize = true };
        var btnCompile = new Button { Text = "编译检查", AutoSize = true };

        topBar.Controls.Add(_lblLive);
        topBar.Controls.Add(_chkIx0);
        topBar.Controls.Add(btnConnectDev);
        topBar.Controls.Add(btnCompile);
        topBar.Controls.Add(btnPopup);

        // 4. Tabbed embedded modes (Panel/Tab + Sub-controls)
        _tabs = new TabControl { Dock = DockStyle.Fill };

        var tabIde = new TabPage("内嵌完整 IDE (Tab)");
        _idePanel = new PlcHostPanel
        {
            Dock = DockStyle.Fill,
            ViewMode = PlcUiViewMode.FullIde,
            UiFlags = PlcUiFlags.HideAiDock,
            ThemeName = "dark",
        };
        _idePanel.OpenProjectJson(DemoProjectJson);
        tabIde.Controls.Add(_idePanel);

        var tabLadder = new TabPage("单子控件: 梯形图画布");
        _ladderPanel = new PlcHostPanel
        {
            Dock = DockStyle.Fill,
            ViewMode = PlcUiViewMode.LadderCanvas,
            TargetPou = "SafetyLd",
            ThemeName = "dark",
        };
        _ladderPanel.OpenProjectJson(DemoProjectJson);
        tabLadder.Controls.Add(_ladderPanel);

        var tabMon = new TabPage("单子控件: 变量监控表");
        _monitorPanel = new PlcHostPanel
        {
            Dock = DockStyle.Fill,
            ViewMode = PlcUiViewMode.VarMonitor,
            TargetPou = "Main",
            ThemeName = "dark",
        };
        _monitorPanel.OpenProjectJson(DemoProjectJson);
        tabMon.Controls.Add(_monitorPanel);

        var tabDev = new TabPage("单子控件: 设备管理器");
        _devicePanel = new PlcHostPanel
        {
            Dock = DockStyle.Fill,
            ViewMode = PlcUiViewMode.DeviceManager,
            ThemeName = "dark",
        };
        _devicePanel.ConnectDevice("127.0.0.1", _devPort);
        tabDev.Controls.Add(_devicePanel);

        _tabs.TabPages.Add(tabIde);
        _tabs.TabPages.Add(tabLadder);
        _tabs.TabPages.Add(tabMon);
        _tabs.TabPages.Add(tabDev);

        btnConnectDev.Click += (_, _) =>
        {
            _devicePanel.EnsureCreated();
            _devicePanel.ConnectDevice("127.0.0.1", _devPort);
            _tabs.SelectedIndex = 3;
        };

        btnCompile.Click += (_, _) =>
        {
            _idePanel.EnsureCreated();
            if (_idePanel.Session is { } sess)
            {
                var (_, report) = sess.CompileCheck();
                MessageBox.Show(this, report, "Compile Check", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
        };

        Controls.Add(_tabs);
        Controls.Add(topBar);

        _pollTimer = new System.Windows.Forms.Timer { Interval = 200 };
        _pollTimer.Tick += (_, _) => RefreshLiveValues();
        _pollTimer.Start();
    }

    private void OpenOwnedIdePopup()
    {
        _ownedPopup?.Dispose();
        _ownedPopup = new PlcUiSession(new PlcUiOptions
        {
            HostMode = PlcUiHostMode.Owned,
            ParentOrOwnerHwnd = Handle,
            ViewMode = PlcUiViewMode.FullIde,
            UiFlags = PlcUiFlags.HideAiDock,
            Width = 1120,
            Height = 720,
            Theme = "dark",
        });
        _ownedPopup.OpenProjectJson(DemoProjectJson);
        _ownedPopup.ConnectDevice("127.0.0.1", _devPort);
    }

    private void RefreshLiveValues()
    {
        PlcVarValue[] vals = _runtime.ReadBatch(new[] { "cnt", "gain", "msg" });
        _runtime.TryGetVirtualOutputBit(0, out bool out0);
        if (vals.Length == 3 && vals[0].Found)
        {
            _lblLive.Text =
                $"LA1:{_devPort} | cnt={vals[0].Int64} | gain={vals[1].Double:F2} | msg={vals[2].Text} | %QX0.0={(out0 ? 1 : 0)}";
        }
    }

    public bool RunSmoke()
    {
        _ = Handle;
        _ = _tabs.Handle;
        foreach (TabPage tp in _tabs.TabPages) _ = tp.Handle;
        _ = _idePanel.Handle;
        _ = _ladderPanel.Handle;
        _ = _monitorPanel.Handle;
        _ = _devicePanel.Handle;
        _idePanel.EnsureCreated();
        _ladderPanel.EnsureCreated();
        _monitorPanel.EnsureCreated();
        _devicePanel.EnsureCreated();

        Thread.Sleep(50);
        _runtime.SetVirtualInputBit(0, true);
        Thread.Sleep(40);

        PlcVarValue[] batch = _runtime.ReadBatch(new[] { "cnt", "gain", "msg" });
        if (batch.Length != 3 || !batch[0].Found || batch[0].Int64 < 1 || batch[2].Text != "dotnet")
        {
            Console.Error.WriteLine($"ReadBatch failed: len={batch.Length}");
            return false;
        }
        if (!_runtime.TryGetVirtualOutputBit(0, out bool out0) || !out0)
        {
            Console.Error.WriteLine("Virtual output bit 0 not set");
            return false;
        }

        var (cliSt, cliJson) = _client.GetVars("[\"cnt\"]");
        if (cliSt != PlcStatus.Ok || !cliJson.Contains("\"cnt\""))
        {
            Console.Error.WriteLine($"PlcClient GetVars failed: {cliSt} {cliJson}");
            return false;
        }

        if (_idePanel.Session == null || _idePanel.Session.Hwnd == IntPtr.Zero)
        {
            Console.Error.WriteLine("Embedded IDE panel session/hwnd null");
            return false;
        }
        var (cmpSt, cmpJson) = _idePanel.Session.CompileCheck();
        if (cmpSt != PlcStatus.Ok || !cmpJson.Contains("\"ok\":true"))
        {
            Console.Error.WriteLine($"CompileCheck failed: {cmpSt} {cmpJson}");
            return false;
        }

        OpenOwnedIdePopup();
        if (_ownedPopup == null || _ownedPopup.Hwnd == IntPtr.Zero)
        {
            Console.Error.WriteLine("Owned popup hwnd null");
            return false;
        }
        _ownedPopup.Dispose();
        _ownedPopup = null;
        return true;
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            _pollTimer.Stop();
            _pollTimer.Dispose();
            _ownedPopup?.Dispose();
            _idePanel.Dispose();
            _ladderPanel.Dispose();
            _monitorPanel.Dispose();
            _devicePanel.Dispose();
            _client.Dispose();
            _runtime.Dispose();
        }
        base.Dispose(disposing);
    }
}
