using System.Collections.Generic;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class UnlockConnectionsAction : AbstractAction
{
	private IEnumerable<ICFCRoutingConnection2> _connectionsToUnlock;

	public override string Description => string.Empty;

	public UnlockConnectionsAction(IHost host, IEnumerable<ICFCRoutingConnection2> connectionsToUnlock)
		: base(host)
	{
		_connectionsToUnlock = connectionsToUnlock;
	}

	public override object Undo()
	{
		foreach (ICFCRoutingConnection2 item in _connectionsToUnlock)
		{
			item.IsLocked = true;
		}
		return null;
	}

	public override object Redo()
	{
		foreach (ICFCRoutingConnection2 item in _connectionsToUnlock)
		{
			item.IsLocked = false;
		}
		return null;
	}
}
