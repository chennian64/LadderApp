using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class RemoveControlpointAction : AbstractRoutingAction
{
	private IEnumerable<long> _existingConnections;

	private Point _pointGrid;

	private RoutingTable _routingTable;

	public override string Description => string.Empty;

	public RemoveControlpointAction(IHost host, ICFCRoutingImplementationObject implementationObject, RoutingTable routingtable, IEnumerable<long> existingConnections, Point pointGrid)
		: base(host, implementationObject)
	{
		_existingConnections = existingConnections;
		_pointGrid = pointGrid;
		_routingTable = routingtable;
	}

	public override object Redo()
	{
		foreach (long existingConnection in _existingConnections)
		{
			ICFCRoutingConnection val = Common.CreateCFCRoutingConnection(existingConnection, _host);
			_impl.RoutingPaths.RemoveControlpoint(val, _pointGrid);
		}
		_routingTable.InitFromPathTable(null, _impl.RoutingPaths, bClearPointFlags: true);
		return null;
	}
}
