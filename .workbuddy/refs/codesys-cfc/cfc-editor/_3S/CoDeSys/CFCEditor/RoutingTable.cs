#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class RoutingTable : IRoutingTable
{
	private class EndPoint
	{
		internal readonly Point Point;

		internal readonly int Index;

		internal readonly Point OriginalEndPoint;

		internal bool Primary => Point != OriginalEndPoint;

		internal EndPoint(Point point, int index, Point originalEndPoint)
		{
			Point = point;
			Index = index;
			OriginalEndPoint = originalEndPoint;
		}

		public override bool Equals(object obj)
		{
			if (obj == null || !(obj is EndPoint))
			{
				return false;
			}
			if (((EndPoint)obj).Point.X == Point.X)
			{
				return ((EndPoint)obj).Point.Y == Point.Y;
			}
			return false;
		}

		public override int GetHashCode()
		{
			return (Point.X + Point.Y).GetHashCode();
		}
	}

	private const int SHL = 16;

	private SparsePointArray _points = new SparsePointArray();

	private LQueue<Point> _broadcast = new LQueue<Point>();

	private LList<Point> _startPoints = new LList<Point>();

	private LList<Point> _originalStartPoints = new LList<Point>();

	private LList<Point> _originalEndPoints = new LList<Point>();

	private LList<Point> _endPoints = new LList<Point>();

	private LList<long> _connectionIds = new LList<long>();

	private LHashSet<int> _collisions = new LHashSet<int>();

	private LList<long> _offsetConnectionIds = new LList<long>();

	private LList<IUnroutableConnection> _unroutableConnections = new LList<IUnroutableConnection>();

	private LHashSet<Point> _intermediateEndPoints = new LHashSet<Point>();

	private IEnumerable<EndPoint> _duplicates;

	private LList<int> _lockedConnectionIndices = new LList<int>();

	private long? _nPageId;

	private static bool _init = true;

	public IEnumerable<IUnroutableConnection> UnroutableConnections => _unroutableConnections;

	internal int GetIndex(int x, int y)
	{
		return (x << 16) | y;
	}

	public IEnumerable<long> GetCollisionConnectionIds(int x, int y)
	{
		IEnumerable<int> pointConnectionIndices = _points.GetPointConnectionIndices(x, y);
		if (pointConnectionIndices == null || pointConnectionIndices.Count() == 0)
		{
			yield break;
		}
		foreach (int connectionIndex in pointConnectionIndices)
		{
			if (_collisions.Contains(connectionIndex) && _endPoints != null && _endPoints.Any((Point p) => GetIndex(p.X, p.Y) == connectionIndex))
			{
				int index = _endPoints.IndexOf(_endPoints.First((Point p) => GetIndex(p.X, p.Y) == connectionIndex));
				yield return _connectionIds[index];
			}
		}
	}

	public IEnumerable<long> GetCollisionConnectionIds()
	{
		if (_collisions == null || _collisions.Count() == 0)
		{
			yield break;
		}
		foreach (int connectionIndex in _collisions)
		{
			if (_originalEndPoints != null && _originalEndPoints.Any((Point p) => GetIndex(p.X, p.Y) == connectionIndex))
			{
				int index = _originalEndPoints.IndexOf(_originalEndPoints.First((Point p) => GetIndex(p.X, p.Y) == connectionIndex));
				yield return _connectionIds[index];
			}
		}
	}

	public IEnumerable<Point> GetCeckpoints()
	{
		return _points.GetCeckpoints();
	}

	private ICFCPoint CloneCFCPoint(Point? newPoint, ICFCPoint originalPoint)
	{
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		ICFCPoint obj = APEnvironment.CreateCFCPoint();
		obj.X = (newPoint.HasValue ? newPoint.Value.X : originalPoint.X);
		obj.Y = (newPoint.HasValue ? newPoint.Value.Y : originalPoint.Y);
		obj.Flags = originalPoint.Flags;
		obj.IsJoint = originalPoint.IsJoint;
		return obj;
	}

	public void InitFromPathTable(Point? startPointConnection, ICFCConnectionPathTable paths, bool bClearPointFlags)
	{
		//IL_018f: Unknown result type (might be due to invalid IL or missing references)
		//IL_015f: Unknown result type (might be due to invalid IL or missing references)
		//IL_02cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_02d1: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0214: Unknown result type (might be due to invalid IL or missing references)
		//IL_021b: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_0201: Unknown result type (might be due to invalid IL or missing references)
		//IL_023c: Unknown result type (might be due to invalid IL or missing references)
		bool hasValue = startPointConnection.HasValue;
		if (bClearPointFlags)
		{
			_points.ClearPointFlags();
		}
		ICFCRoutingConnection[] connections = paths.GetConnections(_nPageId);
		foreach (ICFCRoutingConnection val in connections)
		{
			ICFCPoint[] points = paths.GetPoints(val);
			int num = _connectionIds.IndexOf(val.ConnectionId);
			if (num < 0)
			{
				continue;
			}
			Point point = _originalEndPoints[num];
			Point point2 = _originalStartPoints[num];
			if (val.IsUnroutable)
			{
				if (points != null && points.Count() == 2)
				{
					UnroutableConnection item = new UnroutableConnection(points.First().ToPoint(), points.Last().ToPoint(), GetIndex(points.Last().X, points.Last().Y));
					_unroutableConnections.Add((IUnroutableConnection)(object)item);
				}
				continue;
			}
			bool flag = hasValue && val.StartPoint.ToPoint() == startPointConnection.Value;
			bool flag2 = false;
			if (points == null || points.Length == 0)
			{
				continue;
			}
			int num2 = 0;
			if (((!(point2 != Point.Empty) || !(points.First().ToPoint() != point2)) && (!(point != Point.Empty) || !(points.Last().ToPoint() != point))) || !(val is ICFCRoutingConnection2) || ((ICFCRoutingConnection2)val).IsLocked)
			{
				num2 = ((!(val is ICFCRoutingConnection2) || !((ICFCRoutingConnection2)val).IsLocked) ? GetIndex(points.Last().X, points.Last().Y) : GetIndex(point.X, point.Y));
			}
			else
			{
				flag2 = true;
				num2 = GetIndex(point.X, point.Y);
			}
			for (int j = 0; j < points.Length && j + 1 != points.Length; j++)
			{
				ICFCPoint val2 = points[j];
				if (hasValue && j > 0)
				{
					val2.Flags = (PointFlags)(val2.Flags | 0x20);
				}
				else if (!flag || j == 0)
				{
					val2.Flags = (PointFlags)(val2.Flags & -33);
				}
				_points.AddPointFlags((flag2 && j == 0) ? point2 : val2.ToPoint(), val2.Flags, num2);
				if (points[j].IsControlpoint)
				{
					_points.AddPointFlags((flag2 && j == 0) ? point2 : val2.ToPoint(), (PointFlags)256, num2);
				}
				ICFCPoint val3 = null;
				if (flag2 && j == 0)
				{
					val3 = CloneCFCPoint(point2, points[j]);
				}
				CalcIntermediatePoints(val3 ?? points[j], points[j + 1], num2, flag);
			}
			PointFlags flags = points.Last().Flags;
			Point point3 = (flag2 ? point : points.Last().ToPoint());
			_points.AddPointFlags(point3, flags, num2);
		}
	}

	private void CalcIntermediatePoints(ICFCPoint startPoint, ICFCPoint endPoint, int index, bool inclJoints)
	{
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0076: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
		int num = 0;
		int num2 = 0;
		PointFlags val;
		if (startPoint.Y == endPoint.Y)
		{
			val = (PointFlags)37;
			if (startPoint.X < endPoint.X)
			{
				num = startPoint.X;
				num2 = endPoint.X;
			}
			else
			{
				num = endPoint.X;
				num2 = startPoint.X;
			}
		}
		else
		{
			val = (PointFlags)42;
			if (startPoint.Y < endPoint.Y)
			{
				num = startPoint.Y;
				num2 = endPoint.Y;
			}
			else
			{
				num = endPoint.Y;
				num2 = startPoint.Y;
			}
		}
		if (!inclJoints)
		{
			val = (PointFlags)(val & -33);
		}
		for (int i = num + 1; i < num2; i++)
		{
			if (num + 1 >= num2)
			{
				break;
			}
			Point point = (((Enum)val).HasFlag((Enum)(object)(PointFlags)5) ? new Point(i, startPoint.Y) : new Point(startPoint.X, i));
			if (!(point == endPoint.ToPoint()))
			{
				_points.AddPointFlags(point, val, index);
			}
		}
		if (num + 1 == num2 && ((Enum)val).HasFlag((Enum)(object)(PointFlags)5))
		{
			if (!((Enum)startPoint.Flags).HasFlag((Enum)(object)(PointFlags)4))
			{
				_points.AddPointFlags(startPoint.ToPoint(), (PointFlags)4, index);
			}
			if (!((Enum)endPoint.Flags).HasFlag((Enum)(object)(PointFlags)1))
			{
				_points.AddPointFlags(endPoint.ToPoint(), (PointFlags)1, index);
			}
		}
	}

	public void AddOffsetConnection(long nConnectionId)
	{
		_offsetConnectionIds.Add(nConnectionId);
	}

	public void AddConnection(Point startPoint, Point originalStartPoint, Point endPoint, Point originalEndPoint, long connectionId)
	{
		_startPoints.Add(startPoint);
		_originalStartPoints.Add(originalStartPoint);
		_originalEndPoints.Add(originalEndPoint);
		_endPoints.Add(endPoint);
		_connectionIds.Add(connectionId);
		Debug.Assert(_startPoints.Count == _endPoints.Count);
		Debug.Assert(_startPoints.Count == _connectionIds.Count);
	}

	public void AddObstacle(Rectangle rect)
	{
		for (int i = rect.Left; i < rect.Left + rect.Width; i++)
		{
			for (int j = rect.Top; j < rect.Top + rect.Height; j++)
			{
				_points.AddPointFlags(i, j, (PointFlags)64, -1);
			}
		}
	}

	private bool IsIntermediateEndPoint(int candidateX, int candidateY)
	{
		return IsIntermediateEndPoint(new Point(candidateX, candidateY));
	}

	private bool IsIntermediateEndPoint(Point candidate)
	{
		return _intermediateEndPoints.Contains(candidate);
	}

	public bool RouteAllConnections(DateTime? breakAfter, TimeSpan? maxBroadcastTime, ICFCRoutingImplementationObject implObject, TimeSpan? breakAfterAdvancedMode, long? nPageId, LHashSet<long> invalidatedConnections)
	{
		//IL_007c: Unknown result type (might be due to invalid IL or missing references)
		//IL_075d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0797: Unknown result type (might be due to invalid IL or missing references)
		_nPageId = nPageId;
		LList<int> lList = new LList<int>();
		LList<KeyValuePair<int, Point>> lList2 = new LList<KeyValuePair<int, Point>>();
		LList<Point> lList3 = new LList<Point>();
		Debug.Assert(_startPoints.Count == _endPoints.Count);
		if (implObject != null && implObject.RoutingPaths is ICFCConnectionPathTable3)
		{
			ICFCConnectionPathTable routingPaths = implObject.RoutingPaths;
			((ICFCConnectionPathTable3)((routingPaths is ICFCConnectionPathTable3) ? routingPaths : null)).CheckErrors((ICFCImplementationObject)(object)implObject);
		}
		for (int i = 0; i < _startPoints.Count; i++)
		{
			if (implObject != null && implObject.RoutingPaths is ICFCConnectionPathTable3)
			{
				ICFCRoutingConnection connection = ((ICFCConnectionPathTable3)implObject.RoutingPaths).GetConnection(_connectionIds[i]);
				ICFCRoutingConnection2 val = (ICFCRoutingConnection2)(object)((connection is ICFCRoutingConnection2) ? connection : null);
				if (val != null)
				{
					if (val.IsLocked && invalidatedConnections.Contains(((ICFCRoutingConnection)val).ConnectionId))
					{
						ICFCPoint[] points = implObject.RoutingPaths.GetPoints((ICFCRoutingConnection)(object)val);
						if (_originalStartPoints[i] != _startPoints[i] && !_offsetConnectionIds.Contains(((ICFCRoutingConnection)val).ConnectionId))
						{
							ICFCPoint val2 = points.Last();
							lList.Add(i);
							implObject.RoutingPaths.RemovePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { (ICFCRoutingConnection)(object)val }, val2);
							lList3.Add(_originalStartPoints[i]);
						}
						else if (_originalEndPoints[i] != _endPoints[i] && !_offsetConnectionIds.Contains(((ICFCRoutingConnection)val).ConnectionId))
						{
							ICFCPoint val3 = points.First();
							lList.Add(i);
							implObject.RoutingPaths.RemovePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { (ICFCRoutingConnection)(object)val }, val3);
							points = implObject.RoutingPaths.GetPoints((ICFCRoutingConnection)(object)val);
							lList3.Add(_originalStartPoints[i]);
							if (points != null)
							{
								_intermediateEndPoints.Add(points.First().ToPoint());
							}
						}
						else
						{
							invalidatedConnections.Remove(((ICFCRoutingConnection)val).ConnectionId);
						}
					}
					else if (!val.IsLocked && invalidatedConnections.Contains(((ICFCRoutingConnection)val).ConnectionId))
					{
						lList.Add(i);
						implObject.RoutingPaths.RemoveConnection((ICFCRoutingConnection)(object)val);
					}
					else
					{
						_lockedConnectionIndices.Add(i);
					}
				}
				else if (val == null)
				{
					lList.Add(i);
				}
			}
			else if (implObject != null)
			{
				ICFCRoutingConnection val4 = Common.CreateCFCRoutingConnection(_connectionIds[i], _nPageId);
				if (!implObject.RoutingPaths.ContainsConnection(val4))
				{
					lList.Add(i);
				}
			}
			else
			{
				lList.Add(i);
			}
		}
		int num = lList.Count;
		_unroutableConnections.Clear();
		bool flag = true;
		DateTime? obj;
		if (!breakAfterAdvancedMode.HasValue)
		{
			obj = null;
		}
		else
		{
			DateTime now = DateTime.Now;
			TimeSpan? timeSpan = breakAfterAdvancedMode;
			obj = now + timeSpan;
		}
		DateTime? breakAfterTotalAdvancedMode = obj;
		while (lList.Count > 0)
		{
			lList2 = new LList<KeyValuePair<int, Point>>();
			if (_init && implObject != null)
			{
				if (implObject.RoutingPaths.Count > 0 && num == 0)
				{
					InitFromPathTable(null, implObject.RoutingPaths, bClearPointFlags: false);
					_init = false;
					break;
				}
				_init = false;
			}
			Point startPoint = _startPoints[lList[0]];
			Point startPointOriginal = _originalStartPoints[lList[0]];
			Point point = _originalEndPoints[lList[0]];
			LList<EndPoint> lList4 = new LList<EndPoint>();
			LHashSet<Point> lHashSet = new LHashSet<Point>();
			LList<Point> lList5 = new LList<Point>();
			int index = GetIndex(point.X, point.Y);
			lList4.Add(new EndPoint(_endPoints[lList[0]], index, _originalEndPoints[lList[0]]));
			lHashSet.Add(_endPoints[lList[0]]);
			lList5.Add(_endPoints[lList[0]]);
			lList2.Add(new KeyValuePair<int, Point>(index, _originalEndPoints[lList[0]]));
			lList.RemoveAt(0);
			for (int j = 0; j < lList.Count; j++)
			{
				if (startPoint == _startPoints[lList[j]])
				{
					long num2 = _connectionIds[lList[j]];
					if ((implObject != null && !implObject.RoutingPaths.ContainsConnection(Common.CreateCFCRoutingConnection(num2, _nPageId))) || invalidatedConnections.Contains(num2))
					{
						int index2 = lList[j];
						int index3 = GetIndex(_originalEndPoints[index2].X, _originalEndPoints[index2].Y);
						lList4.Add(new EndPoint(_endPoints[index2], index3, _originalEndPoints[index2]));
						lHashSet.Add(_endPoints[index2]);
						lList5.Add(_endPoints[index2]);
						lList2.Add(new KeyValuePair<int, Point>(index3, _originalEndPoints[index2]));
						lList.RemoveAt(j);
						j--;
					}
				}
			}
			foreach (int lockedConnectionIndex in _lockedConnectionIndices)
			{
				if (startPoint == _startPoints[lockedConnectionIndex])
				{
					lList5.Add(_originalEndPoints[lockedConnectionIndex]);
				}
			}
			_points.ClearPointFlags(startPoint, (PointFlags)64);
			foreach (EndPoint item in lList4)
			{
				_points.ClearPointFlags(item.OriginalEndPoint, (PointFlags)64);
			}
			_points.AddPointFlags(startPoint.X, startPoint.Y - 1, (PointFlags)128, -1);
			_points.AddPointFlags(startPoint.X, startPoint.Y + 1, (PointFlags)128, -1);
			foreach (Point item2 in lList5)
			{
				Point point2 = new Point(item2.X, item2.Y - 1);
				Point point3 = new Point(item2.X, item2.Y + 1);
				if (!lHashSet.Contains(point2) && !IsIntermediateEndPoint(item2))
				{
					_points.AddPointFlags(point2, (PointFlags)128, -1);
				}
				if (!lHashSet.Contains(point3) && !IsIntermediateEndPoint(item2))
				{
					_points.AddPointFlags(point3, (PointFlags)128, -1);
				}
			}
			_points.AddPointFlags(startPoint, _points.GetPointFlags(startPoint), index);
			foreach (EndPoint item3 in lList4)
			{
				_points.AddPointFlags(item3.Point, _points.GetPointFlags(item3.Point), item3.Index);
			}
			_points.ClearPointFlags((PointFlags)32);
			StartBroadcast(startPoint);
			short num3 = 0;
			foreach (Point item4 in lList5)
			{
				short num4 = (short)(Math.Abs(startPoint.X - item4.X) + Math.Abs(startPoint.Y - item4.Y));
				if (num4 > num3)
				{
					num3 = num4;
				}
			}
			DateTime? breakAfter2 = ((!maxBroadcastTime.HasValue || !maxBroadcastTime.HasValue) ? null : new DateTime?(DateTime.Now + maxBroadcastTime.Value));
			if (!PerformBroadcast(lList5, (short)(2 * num3), breakAfter, breakAfter2, breakAfterTotalAdvancedMode))
			{
				foreach (EndPoint item5 in lList4)
				{
					AddUnroutableConnection(startPointOriginal, item5.OriginalEndPoint, lList2);
					num--;
				}
				flag = false;
				break;
			}
			InitFromPathTable(lList3.Contains(startPointOriginal) ? new Point?(startPointOriginal) : null, implObject.RoutingPaths, bClearPointFlags: false);
			_duplicates = (from p in lList4
				group p by p).SelectMany((IGrouping<EndPoint, EndPoint> grp) => grp.Skip(1));
			foreach (EndPoint duplicate in _duplicates)
			{
				_points.AddPointFlags(duplicate.Point, (PointFlags)32, -1);
			}
			foreach (EndPoint item6 in lList4.OrderByDescending((EndPoint p) => p.Primary))
			{
				if (!Acknowledge(item6, (startPoint.X + item6.Point.X) / 2, startPoint))
				{
					AddUnroutableConnection(startPointOriginal, item6.OriginalEndPoint, lList2);
					num--;
				}
			}
			_points.AddPointFlags(startPoint, (PointFlags)64, -1);
			foreach (EndPoint item7 in lList4)
			{
				_points.AddPointFlags(item7.OriginalEndPoint, (PointFlags)64, -1);
			}
			foreach (KeyValuePair<int, Point> routedCons in lList2)
			{
				IEnumerable<Point> enumerable = WalkConnection(routedCons.Key, startPointOriginal, routedCons.Value, bCompleteRoute: true);
				if (enumerable != null && !enumerable.Any((Point p) => p.X == startPointOriginal.X && p.Y == startPointOriginal.Y))
				{
					((LList<Point>)enumerable).Insert(0, startPointOriginal);
				}
				FillRoutingPathTable(_connectionIds[_originalEndPoints.IndexOf(routedCons.Value)], enumerable, implObject.RoutingPaths);
				Func<IUnroutableConnection, bool> predicate = (IUnroutableConnection p) => p.StartPoint == startPoint && p.EndPoint == routedCons.Value;
				if (_unroutableConnections.Any(predicate))
				{
					_unroutableConnections.Remove(_unroutableConnections.First(predicate));
				}
			}
			_points.ClearPointFlags((PointFlags)128);
		}
		if (num > 0)
		{
			CheckJointsOnLockedConnections(implObject, nPageId);
		}
		if ((num == 0 || !flag) && _startPoints.Count > 0)
		{
			InitFromPathTable(null, implObject.RoutingPaths, bClearPointFlags: false);
		}
		if (_init)
		{
			_init = false;
		}
		if (!flag)
		{
			foreach (int item8 in lList)
			{
				Point startPoint2 = _startPoints[item8];
				Point endPoint = _endPoints[item8];
				AddUnroutableConnection(startPoint2, endPoint, lList2);
			}
		}
		CheckCollisions();
		SaveUnroutableConnections(implObject);
		return flag;
	}

	private void CheckJointsOnLockedConnections(ICFCRoutingImplementationObject implementationObject, long? nPageId)
	{
		ICFCRoutingConnection[] connections = implementationObject.RoutingPaths.GetConnections(nPageId);
		if (connections == null)
		{
			return;
		}
		foreach (ICFCRoutingConnection item in connections.Where((ICFCRoutingConnection p) => p is ICFCRoutingConnection2 && ((ICFCRoutingConnection2)p).IsLocked))
		{
			ICFCPoint[] points = implementationObject.RoutingPaths.GetPoints(item);
			foreach (ICFCPoint val in points)
			{
				if (val.IsJoint && !IsJointByConnections(val.ToPoint()))
				{
					_points.ClearPointFlags(val.X, val.Y, (PointFlags)16);
					val.IsJoint = false;
				}
			}
		}
	}

	private bool IsJointByConnections(Point pt)
	{
		int num = 0;
		if (GetConnectionIds(pt.X, pt.Y - 1).Any())
		{
			num++;
		}
		if (GetConnectionIds(pt.X, pt.Y + 1).Any())
		{
			num++;
		}
		if (GetConnectionIds(pt.X - 1, pt.Y).Any())
		{
			num++;
		}
		if (GetConnectionIds(pt.X + 1, pt.Y).Any())
		{
			num++;
		}
		return num >= 3;
	}

	private void AddUnroutableConnection(Point startPoint, Point endPoint, LList<KeyValuePair<int, Point>> routedConnections)
	{
		int index = GetIndex(endPoint.X, endPoint.Y);
		_unroutableConnections.Add((IUnroutableConnection)(object)new UnroutableConnection(startPoint, endPoint, _connectionIds[_originalEndPoints.IndexOf(endPoint)]));
		routedConnections.RemoveAll((KeyValuePair<int, Point> p) => p.Key == index);
		_points.ClearConnectionIndices(index);
	}

	private void SaveUnroutableConnections(ICFCRoutingImplementationObject implObject)
	{
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_009e: Unknown result type (might be due to invalid IL or missing references)
		foreach (UnroutableConnection unroutableConnection in _unroutableConnections)
		{
			GetIndex(unroutableConnection.EndPoint.X, unroutableConnection.EndPoint.Y);
			ICFCRoutingConnection val = null;
			if (implObject.RoutingPaths is ICFCConnectionPathTable3)
			{
				val = ((ICFCConnectionPathTable3)implObject.RoutingPaths).GetConnection(unroutableConnection.ConnectionId);
				if (val != null)
				{
					((ICFCConnectionPathTable3)implObject.RoutingPaths).ClearConnectionPoints((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { val });
					if (val is ICFCRoutingConnection2 && ((ICFCRoutingConnection2)val).IsLocked)
					{
						((ICFCRoutingConnection2)val).IsLocked = false;
					}
				}
				else
				{
					val = Common.CreateCFCRoutingConnection(_connectionIds[_endPoints.IndexOf(unroutableConnection.EndPoint)], _nPageId);
				}
			}
			else
			{
				val = Common.CreateCFCRoutingConnection(_connectionIds[_endPoints.IndexOf(unroutableConnection.EndPoint)], _nPageId);
			}
			implObject.RoutingPaths.RemoveConnection(val);
			val.IsUnroutable = true;
			val.StartPoint = CreateCFCPoint(unroutableConnection.StartPoint);
			implObject.RoutingPaths.AddPoint(val, unroutableConnection.StartPoint, (PointFlags)0, false, false);
			implObject.RoutingPaths.AddPoint(val, unroutableConnection.EndPoint, (PointFlags)0, false, false);
		}
		if (_unroutableConnections.Count > 0)
		{
			InitFromPathTable(null, implObject.RoutingPaths, bClearPointFlags: true);
		}
	}

	private void FillRoutingPathTable(long connectionId, IEnumerable<Point> route, ICFCConnectionPathTable routingTable)
	{
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_0115: Unknown result type (might be due to invalid IL or missing references)
		//IL_011a: Unknown result type (might be due to invalid IL or missing references)
		//IL_011c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0120: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_0126: Unknown result type (might be due to invalid IL or missing references)
		//IL_021e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0223: Unknown result type (might be due to invalid IL or missing references)
		//IL_0229: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0142: Unknown result type (might be due to invalid IL or missing references)
		//IL_014c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ba: Unknown result type (might be due to invalid IL or missing references)
		if (route == null)
		{
			return;
		}
		ICFCRoutingConnection val = Common.CreateCFCRoutingConnection(connectionId, _nPageId);
		if (routingTable is ICFCConnectionPathTable3)
		{
			val = ((ICFCConnectionPathTable3)routingTable).GetConnection(connectionId);
			((ICFCConnectionPathTable3)routingTable).ClearConnectionPoints((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { val });
		}
		else
		{
			val = Common.CreateCFCRoutingConnection(connectionId, _nPageId);
		}
		if (val == null)
		{
			val = Common.CreateCFCRoutingConnection(connectionId, _nPageId);
		}
		Point point = route.First();
		Point lastHandledPoint = point;
		val.StartPoint = CreateCFCPoint(point);
		PointFlags pointFlags = _points.GetPointFlags(point);
		routingTable.AddPoint(val, point, pointFlags, false, false);
		foreach (Point item in route)
		{
			bool flag = IsJoint(item.X, item.Y);
			Direction direction = GetDirection(lastHandledPoint, item);
			if (IsBend(item.X, item.Y, direction, connectionId) || flag)
			{
				pointFlags = _points.GetPointFlags(item);
				pointFlags = (PointFlags)(pointFlags & -65);
				ICFCPoint val2 = CreateCFCPoint(item, pointFlags);
				CheckPointFlags(val2);
				if (flag)
				{
					val2.Flags = (PointFlags)(val2.Flags & -257);
					foreach (long item2 in from p in GetConnectionIds(item.X, item.Y)
						where p != connectionId
						select p)
					{
						ICFCRoutingConnection val3 = Common.CreateCFCRoutingConnection(item2, _nPageId);
						if (routingTable.ContainsConnection(val3))
						{
							routingTable.AddPoint(val3, item, val2.Flags, true, true);
						}
					}
				}
				routingTable.AddPoint(val, item, val2.Flags, flag, flag);
			}
			lastHandledPoint = item;
		}
		point = route.Last();
		pointFlags = _points.GetPointFlags(point);
		routingTable.AddPoint(val, point, pointFlags, false, false);
	}

	internal bool CheckPointFlags(ICFCPoint point)
	{
		return false | CheckRightConnection(point) | CheckLeftConnection(point) | CheckTopConnection(point) | CheckBottomConnection(point);
	}

	private bool CheckRightConnection(ICFCPoint point)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		Point point2 = new Point(point.X + 1, point.Y);
		int num = GetLeftConnectionIds(point2.X, point2.Y).Count();
		if (num == 0 && ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)4))
		{
			point.Flags = (PointFlags)(point.Flags & -5);
			return true;
		}
		if (num > 0 && !((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)4))
		{
			point.Flags = (PointFlags)(point.Flags | 4);
			return true;
		}
		return false;
	}

	private bool CheckLeftConnection(ICFCPoint point)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		Point point2 = new Point(point.X - 1, point.Y);
		int num = GetRightConnectionIds(point2.X, point2.Y).Count();
		if (num == 0 && ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)1))
		{
			point.Flags = (PointFlags)(point.Flags & -2);
			return true;
		}
		if (num > 0 && !((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)1))
		{
			point.Flags = (PointFlags)(point.Flags | 1);
			return true;
		}
		return false;
	}

	private bool CheckTopConnection(ICFCPoint point)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		Point point2 = new Point(point.X, point.Y - 1);
		int num = GetBottomConnectionIds(point2.X, point2.Y).Count();
		if (num == 0 && ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)2))
		{
			point.Flags = (PointFlags)(point.Flags & -3);
			return true;
		}
		if (num > 0 && !((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)2))
		{
			point.Flags = (PointFlags)(point.Flags | 2);
			return true;
		}
		return false;
	}

	private bool CheckBottomConnection(ICFCPoint point)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		Point point2 = new Point(point.X, point.Y + 1);
		int num = GetTopConnectionIds(point2.X, point2.Y).Count();
		if (num == 0 && ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)8))
		{
			point.Flags = (PointFlags)(point.Flags & -9);
			return true;
		}
		if (num > 0 && !((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)8))
		{
			point.Flags = (PointFlags)(point.Flags | 8);
			return true;
		}
		return false;
	}

	internal Direction GetDirection(Point lastHandledPoint, Point pt)
	{
		Direction result = Direction.None;
		if (lastHandledPoint.X == pt.X)
		{
			if (pt.Y > lastHandledPoint.Y)
			{
				result = Direction.FromTop;
			}
			else if (pt.Y < lastHandledPoint.Y)
			{
				result = Direction.FromBottom;
			}
		}
		else if (lastHandledPoint.Y == pt.Y)
		{
			if (pt.X > lastHandledPoint.X)
			{
				result = Direction.FromLeft;
			}
			else if (pt.X < lastHandledPoint.X)
			{
				result = Direction.FromRight;
			}
		}
		return result;
	}

	private ICFCPoint CreateCFCPoint(Point point)
	{
		ICFCPoint obj = APEnvironment.CreateCFCPoint();
		obj.X = point.X;
		obj.Y = point.Y;
		return obj;
	}

	private ICFCPoint CreateCFCPoint(Point point, PointFlags flags)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		ICFCPoint obj = CreateCFCPoint(point);
		obj.Flags = flags;
		return obj;
	}

	public PointFlags GetPointFlags(Point pointGrid)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return _points.GetPointFlags(pointGrid);
	}

	public void SetPointFlags(Point pointGrid, PointFlags flags)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		_points.SetPointFlags(pointGrid.X, pointGrid.Y, flags);
	}

	public IEnumerable<long> GetConnectionIds(int x, int y)
	{
		LList<long> lList = new LList<long>();
		lList.AddRange(GetLeftConnectionIds(x, y));
		lList.AddRange(GetRightConnectionIds(x, y));
		lList.AddRange(GetTopConnectionIds(x, y));
		lList.AddRange(GetBottomConnectionIds(x, y));
		return lList.Distinct();
	}

	public IEnumerable<long> GetLeftConnectionIds(int x, int y)
	{
		return GetConnectionIds(x, y, -1, 0, (PointFlags)1);
	}

	public IEnumerable<long> GetTopConnectionIds(int x, int y)
	{
		return GetConnectionIds(x, y, 0, -1, (PointFlags)2);
	}

	public IEnumerable<long> GetRightConnectionIds(int x, int y)
	{
		return GetConnectionIds(x, y, 1, 0, (PointFlags)4);
	}

	public IEnumerable<long> GetBottomConnectionIds(int x, int y)
	{
		return GetConnectionIds(x, y, 0, 1, (PointFlags)8);
	}

	private IEnumerable<long> GetConnectionIds(int x, int y, int xOffset, int yOffset, PointFlags flagToCheck)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		if ((_points.GetPointFlags(x, y) & flagToCheck) == 0)
		{
			yield break;
		}
		foreach (int connectionIndex in _points.GetPointConnectionIndices(x, y))
		{
			if (_points.HasPointConnectionIndex(x + xOffset, y + yOffset, connectionIndex) && _originalEndPoints != null && _originalEndPoints.Any((Point p) => GetIndex(p.X, p.Y) == connectionIndex))
			{
				int index = _originalEndPoints.IndexOf(_originalEndPoints.First((Point p) => GetIndex(p.X, p.Y) == connectionIndex));
				yield return _connectionIds[index];
			}
		}
	}

	public void CheckCollisions()
	{
		LList<Point> startPoints = new LList<Point>(_startPoints.Union(_originalStartPoints));
		foreach (int collisionConnection in _points.GetCollisionConnections(startPoints, _originalEndPoints))
		{
			if (!_collisions.Contains(collisionConnection))
			{
				_collisions.Add(collisionConnection);
			}
		}
	}

	public bool IsJoint(int x, int y)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Invalid comparison between Unknown and I4
		return (_points.GetPointFlags(x, y) & 0x10) > 0;
	}

	public bool IsBend(int x, int y, Direction direction, long connectionId)
	{
		IEnumerable<long> topConnectionIds = GetTopConnectionIds(x, y);
		IEnumerable<long> leftConnectionIds = GetLeftConnectionIds(x, y);
		IEnumerable<long> rightConnectionIds = GetRightConnectionIds(x, y);
		IEnumerable<long> bottomConnectionIds = GetBottomConnectionIds(x, y);
		switch (direction)
		{
		case Direction.FromTop:
		case Direction.FromBottom:
			if (leftConnectionIds.Contains(connectionId) || rightConnectionIds.Contains(connectionId))
			{
				return true;
			}
			return false;
		case Direction.FromLeft:
		case Direction.FromRight:
			if (topConnectionIds.Contains(connectionId) || bottomConnectionIds.Contains(connectionId))
			{
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	public bool IsControlpoint(int x, int y)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		return ((Enum)_points.GetPointFlags(x, y)).HasFlag((Enum)(object)(PointFlags)256);
	}

	private void StartBroadcast(Point startPoint)
	{
		_points.ClearDistances();
		_broadcast.Clear();
		_broadcast.Enqueue(startPoint);
		_points.SetDistance(startPoint, 0);
	}

	private bool PerformBroadcast(LList<Point> endPoints, short nMaxDistance, DateTime? breakAfterTotal, DateTime? breakAfter, DateTime? breakAfterTotalAdvancedMode)
	{
		//IL_00d0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00da: Unknown result type (might be due to invalid IL or missing references)
		//IL_017e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0188: Unknown result type (might be due to invalid IL or missing references)
		//IL_022c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0236: Unknown result type (might be due to invalid IL or missing references)
		//IL_02d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_02e3: Unknown result type (might be due to invalid IL or missing references)
		LList<Point> lList = new LList<Point>(endPoints);
		if (nMaxDistance > 500)
		{
			nMaxDistance = 500;
		}
		while (_broadcast.Count > 0)
		{
			if (breakAfterTotalAdvancedMode.HasValue && breakAfterTotalAdvancedMode.HasValue)
			{
				DateTime now = DateTime.Now;
				DateTime? dateTime = breakAfterTotalAdvancedMode;
				if (now > dateTime)
				{
					return false;
				}
			}
			Point point = _broadcast.Dequeue();
			short distance = _points.GetDistance(point);
			if (lList.Remove(point) && lList.Count == 0)
			{
				return true;
			}
			if (distance > nMaxDistance)
			{
				return true;
			}
			if (point.Y - 1 >= 0 && _points.GetDistance(point.X, point.Y - 1) == short.MaxValue && ((_points.GetPointFlags(point.X, point.Y - 1) & 0xC0) == 0 || IsIntermediateEndPoint(point.X, point.Y - 1)))
			{
				Point point2 = new Point(point.X, point.Y - 1);
				if (IsAllowed(endPoints, point2, (PointFlags)10))
				{
					_broadcast.Enqueue(point2);
					_points.SetDistance(point2, (short)(distance + 1));
				}
			}
			if (point.Y + 1 >= 0 && _points.GetDistance(point.X, point.Y + 1) == short.MaxValue && ((_points.GetPointFlags(point.X, point.Y + 1) & 0xC0) == 0 || IsIntermediateEndPoint(point.X, point.Y + 1)))
			{
				Point point3 = new Point(point.X, point.Y + 1);
				if (IsAllowed(endPoints, point3, (PointFlags)10))
				{
					_broadcast.Enqueue(point3);
					_points.SetDistance(point3, (short)(distance + 1));
				}
			}
			if (point.X - 1 >= 0 && _points.GetDistance(point.X - 1, point.Y) == short.MaxValue && ((_points.GetPointFlags(point.X - 1, point.Y) & 0xC0) == 0 || IsIntermediateEndPoint(point.X - 1, point.Y)))
			{
				Point point4 = new Point(point.X - 1, point.Y);
				if (IsAllowed(endPoints, point4, (PointFlags)5))
				{
					_broadcast.Enqueue(point4);
					_points.SetDistance(point4, (short)(distance + 1));
				}
			}
			if (point.X + 1 >= 0 && _points.GetDistance(point.X + 1, point.Y) == short.MaxValue && ((_points.GetPointFlags(point.X + 1, point.Y) & 0xC0) == 0 || IsIntermediateEndPoint(point.X + 1, point.Y)))
			{
				Point point5 = new Point(point.X + 1, point.Y);
				if (IsAllowed(endPoints, point5, (PointFlags)5))
				{
					_broadcast.Enqueue(point5);
					_points.SetDistance(point5, (short)(distance + 1));
				}
			}
		}
		return true;
	}

	private bool IsAllowed(IList<Point> endPoints, Point point, PointFlags flags)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		if (((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)flags))
		{
			IList<Point> that = (from p in _points.GetPointConnectionIndices(point)
				select _points.GetPoint(p)).ToList();
			if (endPoints.SequenceContain(that))
			{
				return true;
			}
			return false;
		}
		return true;
	}

	private bool Acknowledge(EndPoint endPoint, int nMidPointX, Point startPoint)
	{
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_014d: Unknown result type (might be due to invalid IL or missing references)
		//IL_014f: Invalid comparison between Unknown and I4
		//IL_015c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0163: Unknown result type (might be due to invalid IL or missing references)
		//IL_0165: Invalid comparison between Unknown and I4
		Point point = endPoint.Point;
		Direction direction = Direction.FromRight;
		bool flag = false;
		bool flag2 = true;
		int index = _endPoints.IndexOf(endPoint.Point);
		long nConnectionId = _connectionIds[index];
		if (_endPoints[index] == _originalEndPoints[index] && _points.GetPointConnectionIndices(endPoint.Point).Any((int p) => p != endPoint.Index))
		{
			return false;
		}
		IEnumerable<int> enumerable = from p in _points.GetPointConnectionIndices(startPoint)
			where p != GetIndex(endPoint.Point.X, endPoint.Point.Y)
			select p;
		if (enumerable.Count() > 0 && endPoint.Primary)
		{
			foreach (int item in enumerable)
			{
				Point point2 = _points.GetPoint(item);
				int index2 = _originalEndPoints.IndexOf(point2);
				if (_startPoints[index2] != startPoint)
				{
					return false;
				}
			}
		}
		short distance;
		while ((distance = _points.GetDistance(point)) >= 0)
		{
			bool flag3 = (_points.GetPointFlags(point) & 0x20) > 0;
			flag3 |= (_points.GetPointFlags(point) & 0x10) > 0;
			_points.AddPointFlags(point, (PointFlags)32, -1);
			switch (direction)
			{
			case Direction.FromRight:
				if (!flag2)
				{
					_points.AddPointFlags(point, (PointFlags)4, endPoint.Index);
				}
				if (flag3 && PerformJoint(point, endPoint.Index, startPoint))
				{
					return true;
				}
				if (distance == 0)
				{
					return true;
				}
				if (point.X == nMidPointX)
				{
					flag = true;
					nMidPointX = (startPoint.X + nMidPointX) / 2;
				}
				if (flag)
				{
					if (CanAcknowlegdeTo(point.X, point.Y - 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
					{
						_points.AddPointFlags(point, (PointFlags)2, endPoint.Index);
						point = new Point(point.X, point.Y - 1);
						direction = Direction.FromBottom;
						flag = false;
						break;
					}
					if (CanAcknowlegdeTo(point.X, point.Y + 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
					{
						_points.AddPointFlags(point, (PointFlags)8, endPoint.Index);
						point = new Point(point.X, point.Y + 1);
						direction = Direction.FromTop;
						flag = false;
						break;
					}
					if (!CanAcknowlegdeTo(point.X - 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
					{
						return false;
					}
					_points.AddPointFlags(point, (PointFlags)1, endPoint.Index);
					point = new Point(point.X - 1, point.Y);
				}
				else if (CanAcknowlegdeTo(point.X - 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)1, endPoint.Index);
					point = new Point(point.X - 1, point.Y);
				}
				else if (CanAcknowlegdeTo(point.X, point.Y - 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)2, endPoint.Index);
					point = new Point(point.X, point.Y - 1);
					direction = Direction.FromBottom;
				}
				else
				{
					if (!CanAcknowlegdeTo(point.X, point.Y + 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
					{
						return false;
					}
					_points.AddPointFlags(point, (PointFlags)8, endPoint.Index);
					point = new Point(point.X, point.Y + 1);
					direction = Direction.FromTop;
				}
				break;
			case Direction.FromLeft:
				if (!flag2)
				{
					_points.AddPointFlags(point, (PointFlags)1, endPoint.Index);
				}
				if (flag3 && PerformJoint(point, endPoint.Index, startPoint))
				{
					return true;
				}
				if (distance == 0)
				{
					return true;
				}
				if (CanAcknowlegdeTo(point.X + 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)4, endPoint.Index);
					point = new Point(point.X + 1, point.Y);
					break;
				}
				if (CanAcknowlegdeTo(point.X, point.Y - 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)2, endPoint.Index);
					point = new Point(point.X, point.Y - 1);
					direction = Direction.FromBottom;
					break;
				}
				if (CanAcknowlegdeTo(point.X, point.Y + 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)8, endPoint.Index);
					point = new Point(point.X, point.Y + 1);
					direction = Direction.FromTop;
					break;
				}
				return false;
			case Direction.FromTop:
				if (!flag2)
				{
					_points.AddPointFlags(point, (PointFlags)2, endPoint.Index);
				}
				if (flag3 && PerformJoint(point, endPoint.Index, startPoint))
				{
					return true;
				}
				if (distance == 0)
				{
					return true;
				}
				if (CanAcknowlegdeTo(point.X, point.Y + 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)8, endPoint.Index);
					point = new Point(point.X, point.Y + 1);
					break;
				}
				if (CanAcknowlegdeTo(point.X - 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)1, endPoint.Index);
					point = new Point(point.X - 1, point.Y);
					direction = Direction.FromRight;
					break;
				}
				if (CanAcknowlegdeTo(point.X + 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)4, endPoint.Index);
					point = new Point(point.X + 1, point.Y);
					direction = Direction.FromLeft;
					break;
				}
				return false;
			case Direction.FromBottom:
				if (!flag2)
				{
					_points.AddPointFlags(point, (PointFlags)8, endPoint.Index);
				}
				if (flag3 && PerformJoint(point, endPoint.Index, startPoint))
				{
					return true;
				}
				if (distance == 0)
				{
					return true;
				}
				if (CanAcknowlegdeTo(point.X, point.Y - 1, (short)(distance - 1), bHorizontal: false, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)2, endPoint.Index);
					point = new Point(point.X, point.Y - 1);
					break;
				}
				if (CanAcknowlegdeTo(point.X - 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)1, endPoint.Index);
					point = new Point(point.X - 1, point.Y);
					direction = Direction.FromRight;
					break;
				}
				if (CanAcknowlegdeTo(point.X + 1, point.Y, (short)(distance - 1), bHorizontal: true, nConnectionId))
				{
					_points.AddPointFlags(point, (PointFlags)4, endPoint.Index);
					point = new Point(point.X + 1, point.Y);
					direction = Direction.FromLeft;
					break;
				}
				return false;
			default:
				return false;
			}
			flag2 = false;
		}
		return true;
	}

	private bool CanAcknowlegdeTo(int nNeighborPointX, int nNeighborPointY, short nRequiredDistance, bool bHorizontal, long nConnectionId)
	{
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Unknown result type (might be due to invalid IL or missing references)
		//IL_0070: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		//IL_0096: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_0076: Unknown result type (might be due to invalid IL or missing references)
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Unknown result type (might be due to invalid IL or missing references)
		if (nNeighborPointX < 0 || nNeighborPointY < 0 || nNeighborPointX >= _points.Width || nNeighborPointY >= _points.Height)
		{
			return false;
		}
		if (_points.GetDistance(nNeighborPointX, nNeighborPointY) != nRequiredDistance)
		{
			return false;
		}
		PointFlags pointFlags = _points.GetPointFlags(nNeighborPointX, nNeighborPointY);
		if ((pointFlags & 0xC0) != 0)
		{
			return false;
		}
		if (_startPoints.Contains(new Point(nNeighborPointX, nNeighborPointY)))
		{
			return true;
		}
		if (bHorizontal && (pointFlags & 5) != 0 && (pointFlags & 0x20) == 0 && !((Enum)pointFlags).HasFlag((Enum)(object)(PointFlags)16))
		{
			return false;
		}
		if (!bHorizontal && (pointFlags & 0xA) != 0 && (pointFlags & 0x20) == 0 && (pointFlags & 0x10) == 0)
		{
			return false;
		}
		IEnumerable<long> connectionIds = GetConnectionIds(nNeighborPointX, nNeighborPointY);
		if (connectionIds != null && connectionIds.Contains(nConnectionId))
		{
			return false;
		}
		return true;
	}

	private bool PerformJoint(Point point, int connectionIndex, Point startPoint)
	{
		//IL_00d8: Unknown result type (might be due to invalid IL or missing references)
		int connectionIndex2 = 0;
		bool flag = false;
		foreach (int s in _points.GetPointConnectionIndices(point))
		{
			if (s != connectionIndex || (_duplicates.Any((EndPoint p) => GetIndex(p.Point.X, p.Point.Y) == s) && s == connectionIndex))
			{
				connectionIndex2 = s;
				flag = true;
				break;
			}
		}
		if (!flag)
		{
			return false;
		}
		_points.AddPointFlags(point, (PointFlags)16, connectionIndex);
		_points.ClearPointFlags(point, (PointFlags)256);
		IEnumerable<Point> enumerable = WalkConnection(connectionIndex2, point, startPoint, bCompleteRoute: false);
		if (enumerable != null)
		{
			foreach (Point item in enumerable)
			{
				_points.AddPointFlags(item, _points.GetPointFlags(item), connectionIndex);
			}
			return true;
		}
		return false;
	}

	internal IEnumerable<Point> WalkConnection(int connectionIndex, Point firstPoint, Point matchPoint, bool bCompleteRoute)
	{
		//IL_009e: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0119: Unknown result type (might be due to invalid IL or missing references)
		//IL_0197: Unknown result type (might be due to invalid IL or missing references)
		//IL_013c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ba: Unknown result type (might be due to invalid IL or missing references)
		LList<Point> lList = new LList<Point>();
		Point point = new Point(firstPoint.X - 1, firstPoint.Y);
		LList<Point> lList2 = null;
		if (!bCompleteRoute && !((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)(PointFlags)128) && (int)_points.GetPointFlags(point) != 0)
		{
			lList2 = WalkConnection(connectionIndex, point, matchPoint, Direction.FromRight);
			lList2?.Insert(0, new Point(firstPoint.X - 1, firstPoint.Y));
		}
		LList<Point> lList3 = null;
		Point point2 = new Point(firstPoint.X + 1, firstPoint.Y);
		if (!((Enum)_points.GetPointFlags(point2)).HasFlag((Enum)(object)(PointFlags)128) && (int)_points.GetPointFlags(point2) != 0)
		{
			lList3 = WalkConnection(connectionIndex, point2, matchPoint, Direction.FromLeft);
			lList3?.Insert(0, new Point(firstPoint.X + 1, firstPoint.Y));
		}
		LList<Point> lList4 = null;
		Point point3 = new Point(firstPoint.X, firstPoint.Y - 1);
		if (!bCompleteRoute && !((Enum)_points.GetPointFlags(point3)).HasFlag((Enum)(object)(PointFlags)128) && (int)_points.GetPointFlags(point3) != 0)
		{
			lList4 = WalkConnection(connectionIndex, point3, matchPoint, Direction.FromBottom);
			lList4?.Insert(0, new Point(firstPoint.X, firstPoint.Y - 1));
		}
		LList<Point> lList5 = null;
		Point point4 = new Point(firstPoint.X, firstPoint.Y + 1);
		if (!bCompleteRoute && !((Enum)_points.GetPointFlags(point4)).HasFlag((Enum)(object)(PointFlags)128) && (int)_points.GetPointFlags(point4) != 0)
		{
			lList5 = WalkConnection(connectionIndex, point4, matchPoint, Direction.FromTop);
			lList5?.Insert(0, new Point(firstPoint.X, firstPoint.Y + 1));
		}
		lList = lList2;
		if (lList == null || (lList != null && lList3 != null && lList3.Count < lList.Count))
		{
			lList = lList3;
		}
		if (lList == null || (lList != null && lList4 != null && lList4.Count < lList.Count))
		{
			lList = lList4;
		}
		if (lList == null || (lList != null && lList5 != null && lList5.Count < lList.Count))
		{
			lList = lList5;
		}
		return lList;
	}

	private LList<Point> WalkConnection(int connectionIndex, Point firstPoint, Point matchPoint, Direction direction)
	{
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0124: Unknown result type (might be due to invalid IL or missing references)
		//IL_0193: Unknown result type (might be due to invalid IL or missing references)
		Point point = firstPoint;
		LList<Point> lList = new LList<Point>();
		if (firstPoint == matchPoint)
		{
			return lList;
		}
		while (true)
		{
			if (direction != 0)
			{
				Point point2 = new Point(point.X - 1, point.Y);
				if (_points.HasPointConnectionIndex(point2, connectionIndex) && !lList.Contains(point2) && ((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)(PointFlags)1))
				{
					point = point2;
					direction = Direction.FromRight;
					lList.Add(point);
					if (point == matchPoint)
					{
						return lList;
					}
					continue;
				}
			}
			if (direction != Direction.FromTop)
			{
				Point point3 = new Point(point.X, point.Y - 1);
				if (_points.HasPointConnectionIndex(point3, connectionIndex) && !lList.Contains(point3) && ((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)(PointFlags)2))
				{
					point = point3;
					direction = Direction.FromBottom;
					lList.Add(point);
					if (point == matchPoint)
					{
						return lList;
					}
					continue;
				}
			}
			if (direction != Direction.FromRight)
			{
				Point point4 = new Point(point.X + 1, point.Y);
				if (_points.HasPointConnectionIndex(point4, connectionIndex) && !lList.Contains(point4) && ((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)(PointFlags)4))
				{
					point = point4;
					direction = Direction.FromLeft;
					lList.Add(point);
					if (point == matchPoint)
					{
						return lList;
					}
					continue;
				}
			}
			if (direction == Direction.FromBottom)
			{
				break;
			}
			Point point5 = new Point(point.X, point.Y + 1);
			if (!_points.HasPointConnectionIndex(point5, connectionIndex) || lList.Contains(point5) || !((Enum)_points.GetPointFlags(point)).HasFlag((Enum)(object)(PointFlags)8))
			{
				break;
			}
			point = point5;
			direction = Direction.FromTop;
			lList.Add(point);
			if (point == matchPoint)
			{
				return lList;
			}
		}
		return null;
	}

	public Rectangle GetBoundingRectangle()
	{
		return _points.GetBoundingRectangle();
	}

	internal bool IsStartOrEndpoint(Point pointToCheck)
	{
		if (_startPoints.Contains(pointToCheck))
		{
			return true;
		}
		if (_endPoints.Contains(pointToCheck))
		{
			return true;
		}
		return false;
	}
}
