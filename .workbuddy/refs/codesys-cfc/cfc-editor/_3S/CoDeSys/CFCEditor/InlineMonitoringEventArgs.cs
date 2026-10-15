using System;

namespace _3S.CoDeSys.CFCEditor;

public class InlineMonitoringEventArgs : EventArgs
{
	private WatchBox _watchBox;

	public WatchBox WatchBox => _watchBox;

	public InlineMonitoringEventArgs(WatchBox watchBox)
	{
		_watchBox = watchBox;
	}
}
