using System.Reflection;
using System.Runtime.InteropServices;

namespace LadderApp.Sdk;

public enum PlcStatus : int
{
    Ok = 0,
    InvalidArg = -1,
    NotLoaded = -2,
    Parse = -3,
    Compile = -4,
    State = -5,
    NotFound = -6,
    TypeMismatch = -7,
    EtherCat = -8,
    Net = -9,
    Busy = -10,
    Unsupported = -11,
    Io = -12,
    Timeout = -13,
    Forbidden = -14,
    Internal = -100,
}

public enum PlcRunState : int
{
    Stopped = 0,
    Running = 1,
    Paused = 2,
}

public enum PlcValueKind : int
{
    Int = 0,
    Real = 1,
    Str = 2,
}

public enum PlcTaskAction : int
{
    Start = 0,
    Stop = 1,
    Reset = 2,
}

public enum PlcUiHostMode : int
{
    Standalone = 0,
    Owned = 1,
    Embedded = 2,
}

public enum PlcUiViewMode : int
{
    FullIde = 0,
    PouEditor = 1,
    DeviceManager = 2,
    VarMonitor = 3,
    TraceView = 4,
    LadderCanvas = 5,
}

[Flags]
public enum PlcUiFlags : uint
{
    None = 0u,
    HideMenuBar = 1u << 0,
    HideToolBars = 1u << 1,
    HideStatusBar = 1u << 2,
    HideExplorer = 1u << 3,
    HideToolbox = 1u << 4,
    HideBottomDocks = 1u << 5,
    HideRunControl = 1u << 6,
    HideAiDock = 1u << 7,
    ReadOnly = 1u << 8,
}

[StructLayout(LayoutKind.Sequential)]
internal struct PlcValueNative
{
    public int kind;
    public int reserved;
    public long i64;
    public double f64;
    public IntPtr str;
}

[StructLayout(LayoutKind.Sequential)]
internal struct PlcRtOptionsNative
{
    public uint struct_size;
    public int cycle_us;
    public int fake_mode;
    public IntPtr io_mode;
    public IntPtr boot_dir;
    public IntPtr native_include_dir;
    public int device_server_port;
    public int modbus_port;
    public int opcua_port;
    public uint log_capacity;
}

[StructLayout(LayoutKind.Sequential)]
internal struct PlcUiOptionsNative
{
    public uint struct_size;
    public int host_mode;
    public IntPtr parent_or_owner_hwnd;
    public int view_mode;
    public uint ui_flags;
    public IntPtr target_pou;
    public IntPtr theme;
    public IntPtr language;
    public IntPtr host_exe_path;
    public int x;
    public int y;
    public int width;
    public int height;
}

internal static class NativeMethods
{
    private const string RtDll = "plc_runtime_c.dll";
    private const string CliDll = "plc_client_c.dll";
    private const string UiDll = "plc_ui_c.dll";

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool SetDllDirectoryW(string lpPathName);

    private static string? _resolvedBinDir;

    static NativeMethods()
    {
        _resolvedBinDir = FindNativeBinDir();
        if (!string.IsNullOrEmpty(_resolvedBinDir))
        {
            SetDllDirectoryW(_resolvedBinDir);
        }
        NativeLibrary.SetDllImportResolver(typeof(NativeMethods).Assembly, ResolveDll);
    }

    private static IntPtr ResolveDll(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
    {
        if (!string.IsNullOrEmpty(_resolvedBinDir))
        {
            string candidate = Path.Combine(_resolvedBinDir, libraryName);
            if (File.Exists(candidate) && NativeLibrary.TryLoad(candidate, out IntPtr handle))
            {
                return handle;
            }
        }
        return IntPtr.Zero;
    }

    private static string? FindNativeBinDir()
    {
        string? envDir = Environment.GetEnvironmentVariable("LADDERAPP_SDK_BIN_DIR");
        if (!string.IsNullOrEmpty(envDir) && File.Exists(Path.Combine(envDir, RtDll)))
        {
            return envDir;
        }
        string baseDir = AppContext.BaseDirectory;
        if (File.Exists(Path.Combine(baseDir, RtDll)))
        {
            return baseDir;
        }
        DirectoryInfo? cur = new DirectoryInfo(baseDir);
        for (int i = 0; i < 8 && cur != null; i++, cur = cur.Parent)
        {
            foreach (string cfg in new[] { "Debug", "Release" })
            {
                string p = Path.Combine(cur.FullName, "build", "sdk", cfg);
                if (File.Exists(Path.Combine(p, RtDll)))
                {
                    return p;
                }
            }
        }
        return null;
    }

    public static void EnsureInitialized() { }

    internal static string TakeRtString(IntPtr ptr)
    {
        if (ptr == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(ptr) ?? string.Empty; }
        finally { plc_rt_free_string(ptr); }
    }

    internal static string TakeCliString(IntPtr ptr)
    {
        if (ptr == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(ptr) ?? string.Empty; }
        finally { plc_cli_free_string(ptr); }
    }

    internal static string TakeUiString(IntPtr ptr)
    {
        if (ptr == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(ptr) ?? string.Empty; }
        finally { plc_ui_free_string(ptr); }
    }

    // ---- Callbacks ----
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void PlcLogCallback(IntPtr userData, [MarshalAs(UnmanagedType.LPUTF8Str)] string entryJson);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void PlcDiagCallback(IntPtr userData, [MarshalAs(UnmanagedType.LPUTF8Str)] string entryJson);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void PlcStateCallback(IntPtr userData, int oldState, int newState);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void PlcUiEventCallback(
        IntPtr userData,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string eventName,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string payloadJson);

    // ---- Runtime C API ----
    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_rt_options_init(ref PlcRtOptionsNative opts);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_rt_create(ref PlcRtOptionsNative opts);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_rt_destroy(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_rt_last_error(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_rt_version();

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_rt_free_string(IntPtr p);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_load_file(
        IntPtr rt,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string projectPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? includeDir);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_load_json(
        IntPtr rt,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string projectJson,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? includeDir);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_online_change(
        IntPtr rt,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string projectJson,
        out IntPtr outReportJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_compile_check(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string projectJson,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? includeDir,
        out IntPtr outDiagsJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_start_ethercat(
        IntPtr rt,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string adapterName);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_start_scan(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_stop_scan(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_set_state(IntPtr rt, PlcRunState state);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_get_state(IntPtr rt, out PlcRunState outState);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_get_status_json(IntPtr rt, out IntPtr outStatusJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_reset(IntPtr rt, int cold);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_single_cycle(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_read_i64(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, out long outVal);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_read_f64(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, out double outVal);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_read_str(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        byte[] outBuf, nuint bufSize, out nuint outLen);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_write_i64(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, long val);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_write_f64(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, double val);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_write_str(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string val);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_read_batch(
        IntPtr rt,
        IntPtr[] names,
        nuint count,
        [Out] PlcValueNative[] outVals,
        [Out] byte[] outFound,
        byte[]? strArena,
        nuint strArenaBytes);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_force_i64(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, long val);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_release_force(
        IntPtr rt, [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_io_set_input_bit(
        IntPtr rt, int slave, int bitIdx, int value);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_io_get_output_bit(
        IntPtr rt, int slave, int bitIdx, out int outValue);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_start_device_server(
        IntPtr rt, ushort port, out ushort outActualPort);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_rt_stop_device_server(IntPtr rt);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_get_symbols_json(IntPtr rt, out IntPtr outJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_get_task_stats_json(IntPtr rt, out IntPtr outJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_get_alarms_json(
        IntPtr rt, nuint maxEvents, [MarshalAs(UnmanagedType.LPUTF8Str)] string? lang, out IntPtr outJson);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_set_log_callback(IntPtr rt, PlcLogCallback? cb, IntPtr userData);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_set_diag_callback(IntPtr rt, PlcDiagCallback? cb, IntPtr userData);

    [DllImport(RtDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_rt_set_state_callback(IntPtr rt, PlcStateCallback? cb, IntPtr userData);

    // ---- Remote LA1 Client C API ----
    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_cli_create();

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_cli_destroy(IntPtr cli);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_cli_last_error(IntPtr cli);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_cli_free_string(IntPtr p);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_connect(
        IntPtr cli, [MarshalAs(UnmanagedType.LPUTF8Str)] string host, ushort port, int timeoutMs);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_cli_disconnect(IntPtr cli);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int plc_cli_is_connected(IntPtr cli);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_hello(IntPtr cli, int timeoutMs, out IntPtr outRespJson);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_get_state(IntPtr cli, int timeoutMs, out IntPtr outRespJson);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_set_state(
        IntPtr cli, [MarshalAs(UnmanagedType.LPUTF8Str)] string stateText, int timeoutMs, out IntPtr outRespJson);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_get_vars(
        IntPtr cli, [MarshalAs(UnmanagedType.LPUTF8Str)] string? namesJson, int timeoutMs, out IntPtr outRespJson);

    [DllImport(CliDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_cli_set_vars(
        IntPtr cli, [MarshalAs(UnmanagedType.LPUTF8Str)] string varsJson, int timeoutMs, out IntPtr outRespJson);

    // ---- UI C API ----
    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_ui_options_init(ref PlcUiOptionsNative opts);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_ui_create(ref PlcUiOptionsNative opts);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_ui_destroy(IntPtr ui);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_ui_last_error(IntPtr ui);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr plc_ui_last_create_error();

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void plc_ui_free_string(IntPtr p);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint plc_ui_get_hwnd(IntPtr ui);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_show(IntPtr ui, int visible);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_set_bounds(IntPtr ui, int x, int y, int width, int height);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_set_view_mode(
        IntPtr ui, int viewMode, [MarshalAs(UnmanagedType.LPUTF8Str)] string? targetPou);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_set_flags(IntPtr ui, uint uiFlags);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_set_theme(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string theme);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_open_project_file(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string ldprojPath);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_open_project_json(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string projectJson);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_save_project_file(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string ldprojPath);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_get_project_json(IntPtr ui, out IntPtr outProjectJson);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_open_pou(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string pouName);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_compile_check(IntPtr ui, out IntPtr outDiagsJson);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_connect_device(
        IntPtr ui, [MarshalAs(UnmanagedType.LPUTF8Str)] string host, ushort la1Port);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_disconnect_device(IntPtr ui);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_download_to_device(IntPtr ui, int onlineChange);

    [DllImport(UiDll, CallingConvention = CallingConvention.Cdecl)]
    internal static extern PlcStatus plc_ui_set_event_callback(
        IntPtr ui, PlcUiEventCallback? cb, IntPtr userData);
}
