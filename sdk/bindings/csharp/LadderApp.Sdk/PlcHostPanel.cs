using System.Windows.Forms;

namespace LadderApp.Sdk;

/// <summary>
/// WinForms host control that embeds any LadderApp UI view (Full IDE or single sub-control)
/// as a native Win32 child window inside a Form, Panel, or TabPage.
/// </summary>
public sealed class PlcHostPanel : Panel
{
    private PlcUiSession? _session;
    private PlcUiViewMode _viewMode = PlcUiViewMode.FullIde;
    private PlcUiFlags _uiFlags = PlcUiFlags.None;
    private string? _targetPou;
    private string _theme = "dark";
    private string? _pendingProjectJson;
    private (string Host, ushort Port)? _pendingConnect;

    public PlcUiSession? Session => _session;

    public PlcUiViewMode ViewMode
    {
        get => _viewMode;
        set
        {
            _viewMode = value;
            _session?.SetViewMode(value, _targetPou);
        }
    }

    public PlcUiFlags UiFlags
    {
        get => _uiFlags;
        set
        {
            _uiFlags = value;
            _session?.SetFlags(value);
        }
    }

    public string? TargetPou
    {
        get => _targetPou;
        set
        {
            _targetPou = value;
            if (_session != null) _session.SetViewMode(_viewMode, _targetPou);
        }
    }

    public string ThemeName
    {
        get => _theme;
        set
        {
            _theme = value;
            _session?.SetTheme(value);
        }
    }

    public void OpenProjectJson(string projectJson)
    {
        _pendingProjectJson = projectJson;
        _session?.OpenProjectJson(projectJson);
    }

    public void ConnectDevice(string host, ushort port)
    {
        _pendingConnect = (host, port);
        _session?.ConnectDevice(host, port);
    }

    public void EnsureCreated()
    {
        if (_session != null || !IsHandleCreated) return;
        _session = new PlcUiSession(new PlcUiOptions
        {
            HostMode = PlcUiHostMode.Embedded,
            ParentOrOwnerHwnd = Handle,
            ViewMode = _viewMode,
            UiFlags = _uiFlags,
            TargetPou = _targetPou,
            Theme = _theme,
            X = 0,
            Y = 0,
            Width = Math.Max(100, Width),
            Height = Math.Max(100, Height),
        });
        if (!string.IsNullOrEmpty(_pendingProjectJson))
        {
            _session.OpenProjectJson(_pendingProjectJson);
        }
        if (_pendingConnect is { } c)
        {
            _session.ConnectDevice(c.Host, c.Port);
        }
    }

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        if (!DesignMode)
        {
            EnsureCreated();
        }
    }

    protected override void OnResize(EventArgs e)
    {
        base.OnResize(e);
        if (_session != null && Width > 0 && Height > 0)
        {
            _session.SetBounds(0, 0, Width, Height);
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            _session?.Dispose();
            _session = null;
        }
        base.Dispose(disposing);
    }
}
