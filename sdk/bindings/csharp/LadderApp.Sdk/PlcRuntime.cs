using System.Runtime.InteropServices;
using System.Text;

namespace LadderApp.Sdk;

public sealed class PlcRuntimeOptions
{
    public int CycleUs { get; set; } = 0;
    public bool FakeMode { get; set; } = true;
    public string? IoMode { get; set; } = "virtual";
    public string? BootDir { get; set; }
    public string? NativeIncludeDir { get; set; }
    public int DeviceServerPort { get; set; } = 0;
    public int ModbusPort { get; set; } = 0;
    public int OpcUaPort { get; set; } = 0;
    public uint LogCapacity { get; set; } = 0;
}

public readonly record struct PlcVarValue(bool Found, PlcValueKind Kind, long Int64, double Double, string? Text);

public sealed class PlcRuntime : IDisposable
{
    private IntPtr _handle;
    private NativeMethods.PlcLogCallback? _logDelegate;
    private NativeMethods.PlcDiagCallback? _diagDelegate;
    private NativeMethods.PlcStateCallback? _stateDelegate;

    public event Action<string>? LogReceived;
    public event Action<string>? DiagReceived;
    public event Action<PlcRunState, PlcRunState>? StateChanged;

    static PlcRuntime() => NativeMethods.EnsureInitialized();

    public PlcRuntime(PlcRuntimeOptions? options = null)
    {
        options ??= new PlcRuntimeOptions();
        PlcRtOptionsNative native = default;
        NativeMethods.plc_rt_options_init(ref native);
        native.cycle_us = options.CycleUs;
        native.fake_mode = options.FakeMode ? 1 : 0;
        native.device_server_port = options.DeviceServerPort;
        native.modbus_port = options.ModbusPort;
        native.opcua_port = options.OpcUaPort;
        native.log_capacity = options.LogCapacity;

        IntPtr pIo = Marshal.StringToCoTaskMemUTF8(options.IoMode);
        IntPtr pBoot = Marshal.StringToCoTaskMemUTF8(options.BootDir);
        IntPtr pInc = Marshal.StringToCoTaskMemUTF8(options.NativeIncludeDir);
        try
        {
            native.io_mode = pIo;
            native.boot_dir = pBoot;
            native.native_include_dir = pInc;
            _handle = NativeMethods.plc_rt_create(ref native);
        }
        finally
        {
            Marshal.FreeCoTaskMem(pIo);
            Marshal.FreeCoTaskMem(pBoot);
            Marshal.FreeCoTaskMem(pInc);
        }

        if (_handle == IntPtr.Zero)
        {
            throw new InvalidOperationException("Failed to create plc_runtime_c instance.");
        }

        _logDelegate = (_, json) => LogReceived?.Invoke(json);
        _diagDelegate = (_, json) => DiagReceived?.Invoke(json);
        _stateDelegate = (_, oldS, newS) => StateChanged?.Invoke((PlcRunState)oldS, (PlcRunState)newS);
        NativeMethods.plc_rt_set_log_callback(_handle, _logDelegate, IntPtr.Zero);
        NativeMethods.plc_rt_set_diag_callback(_handle, _diagDelegate, IntPtr.Zero);
        NativeMethods.plc_rt_set_state_callback(_handle, _stateDelegate, IntPtr.Zero);
    }

    public string LastError =>
        _handle == IntPtr.Zero ? "disposed" : (Marshal.PtrToStringUTF8(NativeMethods.plc_rt_last_error(_handle)) ?? string.Empty);

    public static string Version =>
        Marshal.PtrToStringUTF8(NativeMethods.plc_rt_version()) ?? string.Empty;

    public static (PlcStatus Status, string ReportJson) CompileCheck(string projectJson, string? includeDir = null)
    {
        PlcStatus st = NativeMethods.plc_rt_compile_check(projectJson, includeDir, out IntPtr ptr);
        return (st, NativeMethods.TakeRtString(ptr));
    }

    public PlcStatus LoadFile(string path, string? includeDir = null) =>
        NativeMethods.plc_rt_load_file(_handle, path, includeDir);

    public PlcStatus LoadJson(string projectJson, string? includeDir = null) =>
        NativeMethods.plc_rt_load_json(_handle, projectJson, includeDir);

    public (PlcStatus Status, string ReportJson) OnlineChange(string projectJson)
    {
        PlcStatus st = NativeMethods.plc_rt_online_change(_handle, projectJson, out IntPtr ptr);
        return (st, NativeMethods.TakeRtString(ptr));
    }

    public PlcStatus StartEtherCat(string adapterName = "") =>
        NativeMethods.plc_rt_start_ethercat(_handle, adapterName);

    public PlcStatus StartScan() => NativeMethods.plc_rt_start_scan(_handle);
    public PlcStatus StopScan() => NativeMethods.plc_rt_stop_scan(_handle);
    public PlcStatus SetState(PlcRunState state) => NativeMethods.plc_rt_set_state(_handle, state);

    public PlcRunState GetState()
    {
        NativeMethods.plc_rt_get_state(_handle, out PlcRunState st);
        return st;
    }

    public PlcStatus Reset(bool cold) => NativeMethods.plc_rt_reset(_handle, cold ? 1 : 0);
    public PlcStatus SingleCycle() => NativeMethods.plc_rt_single_cycle(_handle);

    public bool TryReadInt64(string name, out long value) =>
        NativeMethods.plc_rt_read_i64(_handle, name, out value) == PlcStatus.Ok;

    public bool TryReadDouble(string name, out double value) =>
        NativeMethods.plc_rt_read_f64(_handle, name, out value) == PlcStatus.Ok;

    public bool TryReadString(string name, out string value)
    {
        byte[] buf = new byte[512];
        if (NativeMethods.plc_rt_read_str(_handle, name, buf, (nuint)buf.Length, out nuint len) != PlcStatus.Ok)
        {
            value = string.Empty;
            return false;
        }
        int copyLen = (int)Math.Min((ulong)len, (ulong)(buf.Length - 1));
        value = Encoding.UTF8.GetString(buf, 0, copyLen);
        return true;
    }

    public PlcStatus WriteInt64(string name, long value) => NativeMethods.plc_rt_write_i64(_handle, name, value);
    public PlcStatus WriteDouble(string name, double value) => NativeMethods.plc_rt_write_f64(_handle, name, value);
    public PlcStatus WriteString(string name, string value) => NativeMethods.plc_rt_write_str(_handle, name, value);

    public PlcVarValue[] ReadBatch(IReadOnlyList<string> names, int stringArenaBytes = 4096)
    {
        int n = names.Count;
        var ptrs = new IntPtr[n];
        var vals = new PlcValueNative[n];
        var found = new byte[n];
        byte[]? arena = stringArenaBytes > 0 ? new byte[stringArenaBytes] : null;
        try
        {
            for (int i = 0; i < n; i++)
            {
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(names[i]);
            }
            PlcStatus st = NativeMethods.plc_rt_read_batch(
                _handle, ptrs, (nuint)n, vals, found, arena, (nuint)(arena?.Length ?? 0));
            if (st != PlcStatus.Ok)
            {
                return Array.Empty<PlcVarValue>();
            }
            var result = new PlcVarValue[n];
            for (int i = 0; i < n; i++)
            {
                string? s = vals[i].str != IntPtr.Zero ? Marshal.PtrToStringUTF8(vals[i].str) : null;
                result[i] = new PlcVarValue(found[i] != 0, (PlcValueKind)vals[i].kind, vals[i].i64, vals[i].f64, s);
            }
            return result;
        }
        finally
        {
            for (int i = 0; i < n; i++) Marshal.FreeCoTaskMem(ptrs[i]);
        }
    }

    public PlcStatus ForceInt64(string name, long value) => NativeMethods.plc_rt_force_i64(_handle, name, value);
    public PlcStatus ReleaseForce(string name) => NativeMethods.plc_rt_release_force(_handle, name);

    public PlcStatus SetVirtualInputBit(int bitIdx, bool value, int slave = -1) =>
        NativeMethods.plc_rt_io_set_input_bit(_handle, slave, bitIdx, value ? 1 : 0);

    public bool TryGetVirtualOutputBit(int bitIdx, out bool value, int slave = -1)
    {
        PlcStatus st = NativeMethods.plc_rt_io_get_output_bit(_handle, slave, bitIdx, out int iv);
        value = iv != 0;
        return st == PlcStatus.Ok;
    }

    public ushort StartDeviceServer(ushort port = 0)
    {
        PlcStatus st = NativeMethods.plc_rt_start_device_server(_handle, port, out ushort actual);
        if (st != PlcStatus.Ok) throw new InvalidOperationException($"StartDeviceServer failed: {st} ({LastError})");
        return actual;
    }

    public void StopDeviceServer() => NativeMethods.plc_rt_stop_device_server(_handle);

    public string GetStatusJson()
    {
        NativeMethods.plc_rt_get_status_json(_handle, out IntPtr ptr);
        return NativeMethods.TakeRtString(ptr);
    }

    public string GetSymbolsJson()
    {
        NativeMethods.plc_rt_get_symbols_json(_handle, out IntPtr ptr);
        return NativeMethods.TakeRtString(ptr);
    }

    public string GetTaskStatsJson()
    {
        NativeMethods.plc_rt_get_task_stats_json(_handle, out IntPtr ptr);
        return NativeMethods.TakeRtString(ptr);
    }

    public string GetAlarmsJson(int maxEvents = 100, string? lang = null)
    {
        NativeMethods.plc_rt_get_alarms_json(_handle, (nuint)maxEvents, lang, out IntPtr ptr);
        return NativeMethods.TakeRtString(ptr);
    }

    public void Dispose()
    {
        if (_handle != IntPtr.Zero)
        {
            NativeMethods.plc_rt_set_log_callback(_handle, null, IntPtr.Zero);
            NativeMethods.plc_rt_set_diag_callback(_handle, null, IntPtr.Zero);
            NativeMethods.plc_rt_set_state_callback(_handle, null, IntPtr.Zero);
            NativeMethods.plc_rt_destroy(_handle);
            _handle = IntPtr.Zero;
        }
        GC.SuppressFinalize(this);
    }

    ~PlcRuntime() => Dispose();
}
