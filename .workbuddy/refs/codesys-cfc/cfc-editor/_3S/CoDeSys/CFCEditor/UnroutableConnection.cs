using System.Drawing;

namespace _3S.CoDeSys.CFCEditor;

internal class UnroutableConnection : IUnroutableConnection
{
	public Point StartPoint { get; private set; }

	public Point EndPoint { get; private set; }

	public long ConnectionId { get; private set; }

	public UnroutableConnection(Point startPoint, Point endPoint, long connectionId)
	{
		StartPoint = startPoint;
		EndPoint = endPoint;
		ConnectionId = connectionId;
	}
}
