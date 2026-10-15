using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ClearControlpointsAction : AbstractAction
{
	private ICFCConnectionPathTable _connectionTable;

	private ICFCRoutingImplementationObject _impl;

	public override string Description => string.Empty;

	public ClearControlpointsAction(IHost host, ICFCConnectionPathTable connectionTable, ICFCRoutingImplementationObject implementationObject)
		: base(host)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Expected O, but got Unknown
		_connectionTable = (ICFCConnectionPathTable)((ICloneable)connectionTable).Clone();
		_impl = implementationObject;
	}

	public override object Redo()
	{
		ICFCImplementationObject reducedImplementationObject = _host.GetReducedImplementationObject(includePage: false);
		ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
		if (val != null)
		{
			val.RoutingPaths.ClearControlpoints();
		}
		return null;
	}

	public override object Undo()
	{
		_impl.RoutingPaths = _connectionTable;
		return null;
	}
}
