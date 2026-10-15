using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ExplicitRoutingAction : AbstractAction
{
	private ICFCConnectionPathTable _connectionTable;

	private ICFCRoutingImplementationObject _impl;

	public override string Description => string.Empty;

	public ExplicitRoutingAction(IHost host, ICFCConnectionPathTable connectionTable, ICFCRoutingImplementationObject implementationObject)
		: base(host)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Expected O, but got Unknown
		_connectionTable = (ICFCConnectionPathTable)((ICloneable)connectionTable).Clone();
		_impl = implementationObject;
	}

	public override object Redo()
	{
		//IL_0103: Unknown result type (might be due to invalid IL or missing references)
		//IL_009d: Unknown result type (might be due to invalid IL or missing references)
		if (_host is CFCEditor)
		{
			((CFCEditor)_host).RoutingWithTimeout = false;
		}
		IEnumerable<ICFCItem5> enumerable = from item in ((IEnumerable)((ICFCImplementationObject)_impl).Items).OfType<ICFCItem5>()
			where item.IsPartOfAGroup && item is ICFCConnection
			select item;
		IEnumerable<ICFCRoutingConnection2> source = _impl.RoutingPaths.GetConnections(Common.GetSelectedPageId(_host)).Cast<ICFCRoutingConnection2>();
		if (enumerable != null && enumerable.Count() > 0 && _impl.RoutingPaths is ICFCConnectionPathTable2)
		{
			((ICFCConnectionPathTable2)_impl.RoutingPaths).ClearBut(enumerable.Select((ICFCItem5 p) => ((ICFCItem)p).Id).ToArray());
		}
		if (source.Any((ICFCRoutingConnection2 p) => p.IsLocked))
		{
			((ICFCConnectionPathTable2)_impl.RoutingPaths).ClearBut((from q in source
				where q.IsLocked
				select q into p
				select ((ICFCRoutingConnection)p).ConnectionId).ToArray());
		}
		else
		{
			_impl.RoutingPaths.Clear();
		}
		return null;
	}

	public override object Undo()
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Expected O, but got Unknown
		if (_host is CFCEditor)
		{
			((CFCEditor)_host).RoutingWithTimeout = true;
		}
		_impl.RoutingPaths = (ICFCConnectionPathTable)((ICloneable)_connectionTable).Clone();
		return null;
	}
}
