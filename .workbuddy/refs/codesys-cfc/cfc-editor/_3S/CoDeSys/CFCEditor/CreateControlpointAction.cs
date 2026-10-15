using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CreateControlpointAction : AbstractRoutingAction
{
	private IEnumerable<long> _existingConnections;

	private Point _pointGrid;

	public override string Description => string.Empty;

	public CreateControlpointAction(IHost host, ICFCRoutingImplementationObject implementationObject, IEnumerable<long> existingConnections, Point pointGrid)
		: base(host, implementationObject)
	{
		_existingConnections = existingConnections;
		_pointGrid = pointGrid;
	}

	public override object Redo()
	{
		foreach (long existingConnection in _existingConnections)
		{
			ICFCRoutingConnection val = Common.CreateCFCRoutingConnection(existingConnection, _host);
			_impl.RoutingPaths.CreateControlpoint(val, _pointGrid);
		}
		return null;
	}
}
