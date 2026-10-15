using System;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ConnectionRoutingVisitor : AbstractCFCItemVisitor
{
	private GfxEdAdapter _adapter;

	private Rectangle? _filterRect;

	private RoutingTable _routingTable = new RoutingTable();

	private LList<ICFCConnection> _connections = new LList<ICFCConnection>();

	public RoutingTable RoutingTable => _routingTable;

	public ICFCConnection[] Connections => _connections.ToArray();

	public ConnectionRoutingVisitor(GfxEdAdapter adapter, Rectangle? filterRect)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
		_filterRect = filterRect;
	}

	protected override void DoAction(ICFCConnection item)
	{
		AddConnection(item);
	}

	protected override void DoAction(ICFCPin item)
	{
		AddObstacle(((ICFCItem)item).Id);
	}

	protected override void DoAction(ICFCText item)
	{
		AddObstacle(((ICFCItem)item).Id);
	}

	protected override bool DoAction(ICFCElement item)
	{
		AddObstacle(((ICFCItem)item).Id);
		return true;
	}

	private void AddObstacle(long nItemId)
	{
		GfxCell cellForItem = _adapter.GetCellForItem(nItemId);
		if (cellForItem != null)
		{
			Rectangle absoluteBounds = cellForItem.AbsoluteBounds;
			Rectangle rect = _adapter.PixelToGrid(absoluteBounds);
			_routingTable.AddObstacle(rect);
		}
	}

	private void AddConnection(ICFCConnection connection)
	{
		GfxCell cellForItem = _adapter.GetCellForItem(connection.SourcePinId);
		GfxCell cellForItem2 = _adapter.GetCellForItem(connection.DestinationPinId);
		ICFCConnectionPathTable routingPaths = _adapter.Host.RoutingImplementationObject.RoutingPaths;
		ICFCConnectionPathTable3 val = (ICFCConnectionPathTable3)(object)((routingPaths is ICFCConnectionPathTable3) ? routingPaths : null);
		ICFCRoutingConnection2 val2 = null;
		ICFCPoint[] array = null;
		if (val != null)
		{
			ICFCRoutingConnection connection2 = val.GetConnection(((ICFCItem)connection).Id);
			val2 = (ICFCRoutingConnection2)(object)((connection2 is ICFCRoutingConnection2) ? connection2 : null);
			if (val2 != null)
			{
				array = ((ICFCConnectionPathTable)val).GetPoints((ICFCRoutingConnection)(object)val2);
			}
		}
		if (cellForItem == null || cellForItem2 == null)
		{
			return;
		}
		Point absoluteLocation = cellForItem.AbsoluteLocation;
		Point absoluteLocation2 = cellForItem2.AbsoluteLocation;
		if (!ApplyFilter(absoluteLocation) && !ApplyFilter(absoluteLocation2))
		{
			return;
		}
		Point point = _adapter.PixelToGrid(absoluteLocation);
		Point point2 = _adapter.PixelToGrid(absoluteLocation2);
		if (val2 != null && val2.IsLocked && array != null && array.Count() > 1)
		{
			Point point3 = array.First().ToPoint();
			Point point4 = array.Last().ToPoint();
			int num = array.Count();
			if (point3 != point && point4 != point2)
			{
				Point empty = Point.Empty;
				empty.X = point.X - point3.X;
				empty.Y = point.Y - point3.Y;
				OffsetPoints(array, empty);
				((ICFCRoutingConnection)val2).StartPoint = array.First();
				_routingTable.AddOffsetConnection(((ICFCRoutingConnection)val2).ConnectionId);
				_routingTable.AddConnection(point, point, point2, point2, ((ICFCItem)connection).Id);
			}
			else if (point3 != point)
			{
				Point endPoint = array[1].ToPoint();
				_routingTable.AddConnection(point, point, endPoint, point2, ((ICFCItem)connection).Id);
			}
			else if (point4 != point2)
			{
				Point startPoint = array[num - 2].ToPoint();
				_routingTable.AddConnection(startPoint, point, point2, point2, ((ICFCItem)connection).Id);
			}
			else
			{
				_routingTable.AddConnection(point, point, point2, point2, ((ICFCItem)connection).Id);
			}
		}
		else
		{
			_routingTable.AddConnection(point, point, point2, point2, ((ICFCItem)connection).Id);
		}
		_connections.Add(connection);
	}

	private void OffsetPoints(ICFCPoint[] points, Point offset)
	{
		for (int i = 0; i < points.Length; i++)
		{
			ICFCPoint obj = points[i];
			obj.X += offset.X;
			ICFCPoint obj2 = points[i];
			obj2.Y += offset.Y;
		}
	}

	private bool ApplyFilter(Rectangle rectangleInPixels)
	{
		if (_filterRect.HasValue)
		{
			return _filterRect.Value.IntersectsWith(rectangleInPixels);
		}
		return true;
	}

	private bool ApplyFilter(Point pointInPixels)
	{
		if (_filterRect.HasValue)
		{
			return _filterRect.Value.Contains(pointInPixels);
		}
		return true;
	}
}
