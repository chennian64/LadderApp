using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{4B8BCC79-5980-4868-B49E-005A8148859B}")]
[StorageVersion("3.5.3.0")]
public class CFCRoutingPathTable : GenericObject2, ICFCConnectionPathTable3, ICFCConnectionPathTable2, ICFCConnectionPathTable, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("InnerDictionary")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LDictionary<ICFCRoutingConnection, CFCPointList> _innerDictionary = new LDictionary<ICFCRoutingConnection, CFCPointList>();

	public int Count
	{
		get
		{
			if (_innerDictionary == null)
			{
				return 0;
			}
			return _innerDictionary.Count();
		}
	}

	public void Clear()
	{
		ICFCRoutingConnection[] connectionsToDelete = GetConnectionsToDelete();
		for (int i = 0; i < connectionsToDelete.Count(); i++)
		{
			_innerDictionary.Remove(connectionsToDelete[i]);
		}
	}

	private ICFCRoutingConnection[] GetConnectionsToDelete()
	{
		return (from p in _innerDictionary
			where !p.Value.Any((ICFCPoint t) => t.IsControlpoint)
			select p into q
			select q.Key).ToArray();
	}

	public void CheckErrors()
	{
	}

	private bool IsJoint(int nX, int nY)
	{
		bool result = false;
		foreach (ICFCRoutingConnection key in _innerDictionary.Keys)
		{
			result = _innerDictionary[key].Any((ICFCPoint p) => p.X == nX && p.Y == nY);
		}
		return result;
	}

	private bool IsOnLine(Point startPoint, Point endPoint, Point checkPoint)
	{
		float num = endPoint.X - startPoint.X;
		if (num == 0f && startPoint.Y > endPoint.Y)
		{
			Point point = startPoint;
			startPoint = endPoint;
			endPoint = point;
		}
		float num2 = (float)(endPoint.Y - startPoint.Y) / num;
		if (float.IsInfinity(num2))
		{
			num2 = 0f;
		}
		float num3 = (float)startPoint.Y - num2 * (float)startPoint.X;
		if (num == 0f)
		{
			num3 = checkPoint.Y;
		}
		float num4;
		float num5;
		if (startPoint.X < endPoint.X)
		{
			num4 = startPoint.X;
			num5 = endPoint.X;
		}
		else
		{
			num4 = endPoint.X;
			num5 = startPoint.X;
		}
		float num6;
		float num7;
		if (startPoint.Y < endPoint.Y)
		{
			num6 = startPoint.Y;
			num7 = endPoint.Y;
		}
		else
		{
			num6 = startPoint.Y;
			num7 = endPoint.Y;
		}
		if ((double)(num2 * (float)checkPoint.X + num3) > (double)checkPoint.Y - 0.01 && (double)(num2 * (float)checkPoint.X + num3) < (double)checkPoint.Y + 0.01)
		{
			if ((float)checkPoint.X >= num4 && (float)checkPoint.X <= num5 && (float)checkPoint.Y >= num6 && (float)checkPoint.Y <= num7)
			{
				return true;
			}
			return false;
		}
		return false;
	}

	public void AddPoint(ICFCRoutingConnection connection, Point point, PointFlags flags, bool bIsJoint, bool calculatePosition)
	{
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		//IL_00db: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		CFCPointList value = null;
		bool flag = false;
		_innerDictionary.TryGetValue(connection, out value);
		if (value == null)
		{
			value = new CFCPointList();
		}
		if (!value.Any((ICFCPoint p) => p.X == point.X && p.Y == point.Y))
		{
			if (calculatePosition)
			{
				for (int i = 0; i < value.Count && i + 1 != value.Count; i++)
				{
					if (IsOnLine(value[i].ToPoint(), value[i + 1].ToPoint(), point))
					{
						value.Insert(value.IndexOf(value[i + 1]), (ICFCPoint)(object)new CFCPoint(point.X, point.Y, bIsJoint, flags));
						flag = true;
						break;
					}
				}
			}
			if (!flag)
			{
				value.Add((ICFCPoint)(object)new CFCPoint(point.X, point.Y, bIsJoint, flags));
			}
		}
		else
		{
			ICFCPoint obj = value.First((ICFCPoint p) => p.X == point.X && p.Y == point.Y);
			obj.IsJoint = bIsJoint;
			obj.Flags = flags;
		}
		_innerDictionary[connection] = value;
	}

	public ICFCPoint[] GetPoints(ICFCRoutingConnection connection)
	{
		CFCPointList value = null;
		_innerDictionary.TryGetValue(connection, out value);
		if (value == null)
		{
			value = new CFCPointList();
		}
		return value.ToArray();
	}

	public bool ContainsConnection(ICFCRoutingConnection connection)
	{
		if (_innerDictionary != null)
		{
			return _innerDictionary.Keys.Contains(connection);
		}
		return false;
	}

	public ICFCRoutingConnection[] GetConnections(long? pageId)
	{
		if (_innerDictionary != null && !pageId.HasValue)
		{
			return _innerDictionary.Keys.ToArray();
		}
		if (_innerDictionary != null && pageId.HasValue)
		{
			return _innerDictionary.Keys.Where((ICFCRoutingConnection p) => p.CorrespondingPageId.HasValue && p.CorrespondingPageId == pageId.Value).ToArray();
		}
		return (ICFCRoutingConnection[])(object)new ICFCRoutingConnection[1];
	}

	public void RemoveConnection(ICFCRoutingConnection connection)
	{
		if (_innerDictionary != null)
		{
			_innerDictionary.Remove(connection);
		}
	}

	public IEnumerable<ICFCPoint> GetControlpoints()
	{
		if (_innerDictionary.Count == 0)
		{
			yield break;
		}
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			if (!item.Value.Any((ICFCPoint p) => p.IsControlpoint))
			{
				continue;
			}
			foreach (ICFCPoint item2 in item.Value.Where((ICFCPoint p) => p.IsControlpoint))
			{
				if (item2.IsControlpoint)
				{
					yield return item2;
				}
			}
		}
	}

	public void CreateControlpoint(ICFCRoutingConnection connection, Point pointGrid)
	{
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		//IL_027e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0288: Unknown result type (might be due to invalid IL or missing references)
		//IL_028b: Unknown result type (might be due to invalid IL or missing references)
		CFCPoint point = new CFCPoint();
		point.X = pointGrid.X;
		point.Y = pointGrid.Y;
		if (!_innerDictionary.TryGetValue(connection, out var value))
		{
			return;
		}
		ICFCPoint val = value.FirstOrDefault((ICFCPoint p) => p.X == point.X && p.Y == point.Y);
		if (val != null)
		{
			val.Flags = (PointFlags)(val.Flags | 0x100);
			return;
		}
		int? num = null;
		for (int i = 0; i < value.Count && i + 1 != value.Count; i++)
		{
			if (value[i].X == value[i + 1].X && value[i].X == point.X)
			{
				if (point.Y >= value[i].Y && point.Y <= value[i + 1].Y)
				{
					point.Flags = (PointFlags)10;
					num = i + 1;
					break;
				}
				if (point.Y >= value[i + 1].Y && point.Y <= value[i].Y)
				{
					point.Flags = (PointFlags)10;
					num = i + 1;
					break;
				}
			}
			else if (value[i].Y == value[i + 1].Y && value[i].Y == point.Y)
			{
				if (point.X >= value[i].X && point.X <= value[i + 1].X)
				{
					point.Flags = (PointFlags)5;
					num = i + 1;
					break;
				}
				if (point.X >= value[i + 1].X && point.X <= value[i].X)
				{
					point.Flags = (PointFlags)5;
					num = i + 1;
					break;
				}
			}
		}
		if (num.HasValue)
		{
			point.Flags = (PointFlags)(point.Flags | 0x100 | 0x20);
			value.Insert(num.Value, (ICFCPoint)(object)point);
		}
	}

	public void ClearControlpoints()
	{
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		LList<ICFCPoint> lList = new LList<ICFCPoint>();
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			if (!item.Value.Any((ICFCPoint p) => p.IsControlpoint))
			{
				continue;
			}
			foreach (ICFCPoint item2 in item.Value.Where((ICFCPoint p) => p.IsControlpoint))
			{
				item2.Flags = (PointFlags)(item2.Flags & -257);
				if (!IsBend(item2))
				{
					lList.Add(item2);
				}
			}
		}
		foreach (ICFCPoint pointToDelete in lList)
		{
			foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item3 in _innerDictionary.Where((KeyValuePair<ICFCRoutingConnection, CFCPointList> p) => p.Value.Any((ICFCPoint t) => t.X == pointToDelete.X && t.Y == pointToDelete.Y)))
			{
				int nIndex = item3.Value.IndexOf(pointToDelete);
				item3.Value.RemoveAt(nIndex);
			}
		}
	}

	private bool IsBend(ICFCPoint point)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		if (((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)3) || ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)9) || ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)12) || ((Enum)point.Flags).HasFlag((Enum)(object)(PointFlags)6))
		{
			return true;
		}
		return false;
	}

	public ICFCLineSegment GetLineSegment(Point pointGrid)
	{
		CFCLineSegment cFCLineSegment = new CFCLineSegment();
		bool flag = false;
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			CFCPointList value = item.Value;
			for (int i = 0; i < value.Count && i + 1 != value.Count; i++)
			{
				if (value[i].X == value[i + 1].X && value[i].X == pointGrid.X)
				{
					if (((pointGrid.Y >= value[i].Y && pointGrid.Y <= value[i + 1].Y) || (pointGrid.Y >= value[i + 1].Y && pointGrid.Y <= value[i].Y)) && !flag && i > 0 && i + 1 < value.Count - 1)
					{
						cFCLineSegment.Orientation = (Orientation)1;
						cFCLineSegment.StartPoint = value[i];
						cFCLineSegment.EndPoint = value[i + 1];
						flag = true;
					}
				}
				else if (value[i].Y == value[i + 1].Y && value[i].Y == pointGrid.Y && ((pointGrid.X >= value[i].X && pointGrid.X <= value[i + 1].X) || (pointGrid.X >= value[i + 1].X && pointGrid.X <= value[i].X)) && !flag && i > 0 && i + 1 < value.Count - 1)
				{
					cFCLineSegment.Orientation = (Orientation)0;
					cFCLineSegment.StartPoint = value[i];
					cFCLineSegment.EndPoint = value[i + 1];
					flag = true;
				}
			}
		}
		if (cFCLineSegment.StartPoint == null || cFCLineSegment.EndPoint == null)
		{
			return null;
		}
		return (ICFCLineSegment)(object)cFCLineSegment;
	}

	public void ReplacePoint(IEnumerable<ICFCRoutingConnection> affectedConnections, ICFCPoint pointToBeReplaced, ICFCPoint point)
	{
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00be: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		foreach (ICFCRoutingConnection affectedConnection in affectedConnections)
		{
			if (_innerDictionary.TryGetValue(affectedConnection, out var value) && value.Contains(pointToBeReplaced))
			{
				int num = value.IndexOf(pointToBeReplaced);
				value.Remove(pointToBeReplaced);
				int num2 = value.IndexOf(point);
				if (num2 > 0)
				{
					if (!point.IsControlpoint && !point.IsJoint)
					{
						value.RemoveAt(num2);
					}
					else
					{
						value[num2].Flags = point.Flags;
					}
				}
				else if (num == 1 && value[0].X == point.X && value[0].Y == point.Y)
				{
					value[0].Flags = (PointFlags)(value[0].Flags | point.Flags);
				}
				else
				{
					value.Insert(num, point);
				}
			}
			_innerDictionary[affectedConnection] = value;
		}
	}

	public void InsertPoint(IEnumerable<ICFCRoutingConnection> affectedConnections, ICFCPoint pointBefore, ICFCPoint point)
	{
		foreach (ICFCRoutingConnection affectedConnection in affectedConnections)
		{
			if (_innerDictionary.TryGetValue(affectedConnection, out var value))
			{
				int num = value.IndexOf(pointBefore) + 1;
				if (num > 0)
				{
					value.Insert(num, point);
					_innerDictionary[affectedConnection] = value;
				}
			}
		}
	}

	public void RemovePoint(IEnumerable<ICFCRoutingConnection> affectedConnections, ICFCPoint point)
	{
		ICFCRoutingConnection[] array = affectedConnections.ToArray();
		for (int i = 0; i < affectedConnections.Count(); i++)
		{
			_innerDictionary[array[i]].RemoveAll((ICFCPoint p) => p.X == point.X && p.Y == point.Y);
		}
	}

	public void RemoveControlpoint(ICFCRoutingConnection connection, Point point)
	{
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Unknown result type (might be due to invalid IL or missing references)
		CFCPoint cFCPoint = new CFCPoint(point.X, point.Y);
		LList<ICFCPoint> lList = new LList<ICFCPoint>();
		if (_innerDictionary.TryGetValue(connection, out var value))
		{
			int num = value.IndexOf((ICFCPoint)(object)cFCPoint);
			if (num > -1)
			{
				value[num].Flags = (PointFlags)(value[num].Flags & -257);
				if (!IsBend(value[num]))
				{
					lList.Add((ICFCPoint)(object)cFCPoint);
				}
			}
		}
		foreach (ICFCPoint pointToDelete in lList)
		{
			foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in from q in _innerDictionary
				where q.Key.ConnectionId == connection.ConnectionId
				select q into p
				where p.Value.Any((ICFCPoint t) => t.X == pointToDelete.X && t.Y == pointToDelete.Y)
				select p)
			{
				int nIndex = item.Value.IndexOf(pointToDelete);
				item.Value.RemoveAt(nIndex);
			}
		}
	}

	public ICFCPoint GetPointBefore(ICFCPoint point)
	{
		ICFCPoint result = null;
		bool flag = false;
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			foreach (ICFCPoint item2 in (IEnumerable<ICFCPoint>)item.Value)
			{
				if (item2.ToPoint() == point.ToPoint())
				{
					flag = true;
					break;
				}
				result = item2;
			}
			if (flag)
			{
				break;
			}
		}
		if (flag)
		{
			return result;
		}
		return null;
	}

	public ICFCPoint GetPointAfter(ICFCPoint point)
	{
		ICFCPoint result = null;
		bool flag = false;
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			for (int i = 0; i < item.Value.Count && i + 1 != item.Value.Count; i++)
			{
				if (item.Value[i].ToPoint() == point.ToPoint() && i + 1 < item.Value.Count)
				{
					flag = true;
					result = item.Value[i + 1];
					break;
				}
				if (flag)
				{
					break;
				}
			}
		}
		if (flag)
		{
			return result;
		}
		return null;
	}

	public void ClearBut(long[] itemIds)
	{
		ICFCRoutingConnection[] connectionsToDelete = GetConnectionsToDelete();
		for (int i = 0; i < connectionsToDelete.Count(); i++)
		{
			if (!itemIds.Contains(connectionsToDelete[i].ConnectionId))
			{
				_innerDictionary.Remove(connectionsToDelete[i]);
			}
		}
	}

	public void ClearConnectionPoints(IEnumerable<ICFCRoutingConnection> affectedConnections)
	{
		foreach (ICFCRoutingConnection affectedConnection in affectedConnections)
		{
			if (affectedConnection != null)
			{
				CFCPointList value = null;
				if (_innerDictionary.TryGetValue(affectedConnection, out value))
				{
					value?.Clear();
				}
			}
		}
	}

	public ICFCRoutingConnection GetConnection(long nConnectionId)
	{
		foreach (ICFCRoutingConnection key in _innerDictionary.Keys)
		{
			if (key.ConnectionId == nConnectionId)
			{
				return key;
			}
		}
		return null;
	}

	public void CheckErrors(ICFCImplementationObject implementationObject)
	{
		LList<ICFCRoutingConnection> lList = new LList<ICFCRoutingConnection>();
		LDictionary<ICFCRoutingConnection, ICFCPoint> lDictionary = new LDictionary<ICFCRoutingConnection, ICFCPoint>();
		foreach (KeyValuePair<ICFCRoutingConnection, CFCPointList> item in _innerDictionary)
		{
			ICFCPoint currentEndpoint = ((item.Value != null) ? item.Value.Last() : null);
			if (currentEndpoint != null && lDictionary.Values.Contains(currentEndpoint))
			{
				if (!lList.Contains(item.Key))
				{
					lList.Add(item.Key);
				}
				ICFCRoutingConnection key = lDictionary.FirstOrDefault((KeyValuePair<ICFCRoutingConnection, ICFCPoint> p) => ((object)p.Value).Equals((object)currentEndpoint)).Key;
				if (key != null && !lList.Contains(key))
				{
					lList.Add(key);
				}
				continue;
			}
			lDictionary.Add(item.Key, item.Value.Last());
			if (item.Value.Count == 1 && item.Value.Last().ToPoint() == item.Key.StartPoint.ToPoint())
			{
				lList.Add(item.Key);
			}
			else
			{
				for (int i = 1; i < item.Value.Count; i++)
				{
					if (item.Key.StartPoint != null && item.Value[i].ToPoint() == item.Key.StartPoint.ToPoint())
					{
						lList.Add(item.Key);
						break;
					}
				}
			}
			if (!(implementationObject.Find(item.Key.ConnectionId) is ICFCConnection) && !lList.Contains(item.Key))
			{
				lList.Add(item.Key);
			}
		}
		if (lList.Count > 0)
		{
			lList.ForEach(delegate(ICFCRoutingConnection p)
			{
				RemoveConnection(p);
			});
		}
	}
}
