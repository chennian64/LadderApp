using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.OnlineUI;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterMonitoring
{
	bool InOnlineMode(OnlineState onlineState);

	void GoingOnline();

	void GoingOffline();

	void StopMonitoring();

	void ClearTablesAndUnregister(GfxEdControl gfxEdControl);

	void ReconnectMonitoringEvent(bool bDisconnectOnly);

	string MonitorValueToDisplay(IOnlineVarRef onlineVarRef, GfxCell cellMonitoring, IConverterToIEC converter, ulong ulCurrentCycle, ref bool bMonitoredValueShorten);
}
