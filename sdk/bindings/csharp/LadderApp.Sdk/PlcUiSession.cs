using System.Runtime.InteropServices;

namespace LadderApp.Sdk;

public sealed class PlcUiOptions
{
    public PlcUiHostMode HostMode { get; set; } = PlcUiHostMode.Standalone;
    public IntPtr ParentOrOwnerHwnd { get; set; } = IntPtr.Zero;
    public PlcUiViewMode ViewMode { get; set; } = PlcUiViewMode.FullIde;
    public PlcUiFlags UiFlags { get; set; } = PlcUiFlags.None;
    public string? TargetPou { get; set; }
    public string Theme { get; set; } = "dark";
    public string? Language { get; set; }
    public string? HostExePath { get; set; }
    public int X { get; set; }
    public int Y { get; set; }
    public int Width { get; set; } = 1280;
    public int Height { get; set; } = 800;
}

public sealed class PlcUiSession : IDisposable
{
    private IntPtr _handle;
    private NativeMethods.PlcUiEventCallback? _eventDelegate;

    public event Action<string, string>? EventReceived;

    static PlcUiSession() => NativeMethods.EnsureInitialized();

    public PlcUiSession(PlcUiOptions options)
    {
        PlcUiOptionsNative native = default;
        NativeMethods.plc_ui_options_init(ref native);
        native.host_mode = (int)options.HostMode;
        native.parent_or_owner_hwnd = options.ParentOrOwnerHwnd;
        native.view_mode = (int)options.ViewMode;
        native.ui_flags = (uint)options.UiFlags;
        native.x = options.X;
        native.y = options.Y;
        native.width = options.Width;
        native.height = options.Height;

        IntPtr pPou = Marshal.StringToCoTaskMemUTF8(options.TargetPou);
        IntPtr pTheme = Marshal.StringToCoTaskMemUTF8(options.Theme);
        IntPtr pLang = Marshal.StringToCoTaskMemUTF8(options.Language);
        IntPtr pExe = Marshal.StringToCoTaskMemUTF8(options.HostExePath);
        try
        {
            native.target_pou = pPou;
            native.theme = pTheme;
            native.language = pLang;
            native.host_exe_path = pExe;
            _handle = NativeMethods.plc_ui_create(ref native);
        }
        finally
        {
            Marshal.FreeCoTaskMem(pPou);
            Marshal.FreeCoTaskMem(pTheme);
            Marshal.FreeCoTaskMem(pLang);
            Marshal.FreeCoTaskMem(pExe);
        }

        if (_handle == IntPtr.Zero)
        {
            string err = Marshal.PtrToStringUTF8(NativeMethods.plc_ui_last_create_error()) ?? "unknown error";
            throw new InvalidOperationException($"plc_ui_create failed: {err}");
        }

        _eventDelegate = (_, ev, payload) => EventReceived?.Invoke(ev, payload);
        NativeMethods.plc_ui_set_event_callback(_handle, _eventDelegate, IntPtr.Zero);
    }

    public IntPtr Hwnd => _handle == IntPtr.Zero ? IntPtr.Zero : (IntPtr)NativeMethods.plc_ui_get_hwnd(_handle);

    public string LastError =>
        _handle == IntPtr.Zero ? "disposed" : (Marshal.PtrToStringUTF8(NativeMethods.plc_ui_last_error(_handle)) ?? string.Empty);

    public PlcStatus Show(bool visible) => NativeMethods.plc_ui_show(_handle, visible ? 1 : 0);
    public PlcStatus SetBounds(int x, int y, int width, int height) =>
        NativeMethods.plc_ui_set_bounds(_handle, x, y, width, height);
    public PlcStatus SetViewMode(PlcUiViewMode mode, string? targetPou = null) =>
        NativeMethods.plc_ui_set_view_mode(_handle, (int)mode, targetPou);
    public PlcStatus SetFlags(PlcUiFlags flags) => NativeMethods.plc_ui_set_flags(_handle, (uint)flags);
    public PlcStatus SetTheme(string theme) => NativeMethods.plc_ui_set_theme(_handle, theme);

    public PlcStatus OpenProjectFile(string path) => NativeMethods.plc_ui_open_project_file(_handle, path);
    public PlcStatus OpenProjectJson(string json) => NativeMethods.plc_ui_open_project_json(_handle, json);
    public PlcStatus SaveProjectFile(string path) => NativeMethods.plc_ui_save_project_file(_handle, path);
    public PlcStatus OpenPou(string pouName) => NativeMethods.plc_ui_open_pou(_handle, pouName);

    public (PlcStatus Status, string Json) GetProjectJson()
    {
        PlcStatus st = NativeMethods.plc_ui_get_project_json(_handle, out IntPtr ptr);
        return (st, NativeMethods.TakeUiString(ptr));
    }

    public (PlcStatus Status, string Json) CompileCheck()
    {
        PlcStatus st = NativeMethods.plc_ui_compile_check(_handle, out IntPtr ptr);
        return (st, NativeMethods.TakeUiString(ptr));
    }

    public PlcStatus ConnectDevice(string host, ushort la1Port) =>
        NativeMethods.plc_ui_connect_device(_handle, host, la1Port);
    public PlcStatus DisconnectDevice() => NativeMethods.plc_ui_disconnect_device(_handle);
    public PlcStatus DownloadToDevice(bool onlineChange = false) =>
        NativeMethods.plc_ui_download_to_device(_handle, onlineChange ? 1 : 0);

    public void Dispose()
    {
        if (_handle != IntPtr.Zero)
        {
            NativeMethods.plc_ui_set_event_callback(_handle, null, IntPtr.Zero);
            NativeMethods.plc_ui_destroy(_handle);
            _handle = IntPtr.Zero;
        }
        GC.SuppressFinalize(this);
    }

    ~PlcUiSession() => Dispose();
}
