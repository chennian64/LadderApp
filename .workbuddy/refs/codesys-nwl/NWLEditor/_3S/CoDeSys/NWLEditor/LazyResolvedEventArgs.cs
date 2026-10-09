using System;

namespace _3S.CoDeSys.NWLEditor;

public class LazyResolvedEventArgs : EventArgs
{
	public INWLOnlineValue ResolvedOnlineValue { get; private set; }

	public LazyResolvedEventArgs(INWLOnlineValue resolvedValue)
	{
		ResolvedOnlineValue = resolvedValue;
	}
}
