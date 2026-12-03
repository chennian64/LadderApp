using System.Runtime.InteropServices;

namespace LadderApp.Sdk;

public sealed class PlcClient : IDisposable
{
    private IntPtr _handle;

    static PlcClient() => NativeMethods.EnsureInitialized();

    public PlcClient()
    {
        _handle = NativeMethods.plc_cli_create();
        if (_handle == IntPtr.Zero)
        {
            throw new InvalidOperationException("Failed to create plc_client_c instance.");
        }
    }

    public bool IsConnected => _handle != IntPtr.Zero && NativeMethods.plc_cli_is_connected(_handle) != 0;

    public string LastError =>
        _handle == IntPtr.Zero ? "disposed" : (Marshal.PtrToStringUTF8(NativeMethods.plc_cli_last_error(_handle)) ?? string.Empty);

    public PlcStatus Connect(string host, ushort port, int timeoutMs = 3000) =>
        NativeMethods.plc_cli_connect(_handle, host, port, timeoutMs);

    public void Disconnect()
    {
        if (_handle != IntPtr.Zero) NativeMethods.plc_cli_disconnect(_handle);
    }

    public (PlcStatus Status, string Json) Hello(int timeoutMs = 3000)
    {
        PlcStatus st = NativeMethods.plc_cli_hello(_handle, timeoutMs, out IntPtr ptr);
        return (st, NativeMethods.TakeCliString(ptr));
    }

    public (PlcStatus Status, string Json) GetState(int timeoutMs = 3000)
    {
        PlcStatus st = NativeMethods.plc_cli_get_state(_handle, timeoutMs, out IntPtr ptr);
        return (st, NativeMethods.TakeCliString(ptr));
    }

    public (PlcStatus Status, string Json) SetState(string stateText, int timeoutMs = 3000)
    {
        PlcStatus st = NativeMethods.plc_cli_set_state(_handle, stateText, timeoutMs, out IntPtr ptr);
        return (st, NativeMethods.TakeCliString(ptr));
    }

    public (PlcStatus Status, string Json) GetVars(string? namesJson = null, int timeoutMs = 3000)
    {
        PlcStatus st = NativeMethods.plc_cli_get_vars(_handle, namesJson, timeoutMs, out IntPtr ptr);
        return (st, NativeMethods.TakeCliString(ptr));
    }

    public (PlcStatus Status, string Json) SetVars(string varsJson, int timeoutMs = 3000)
    {
        PlcStatus st = NativeMethods.plc_cli_set_vars(_handle, varsJson, timeoutMs, out IntPtr ptr);
        return (st, NativeMethods.TakeCliString(ptr));
    }

    public void Dispose()
    {
        if (_handle != IntPtr.Zero)
        {
            NativeMethods.plc_cli_destroy(_handle);
            _handle = IntPtr.Zero;
        }
        GC.SuppressFinalize(this);
    }

    ~PlcClient() => Dispose();
}
