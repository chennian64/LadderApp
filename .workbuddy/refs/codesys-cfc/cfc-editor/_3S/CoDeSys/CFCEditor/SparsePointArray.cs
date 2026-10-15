using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class SparsePointArray
{
	private const int WIDTH = 65536;

	private const int HEIGHT = 65536;

	private const int SHL = 16;

	private LDictionary<int, PointFlags> _flags = new LDictionary<int, PointFlags>();

	private LDictionary<int, short> _distances = new LDictionary<int, short>();

	private LDictionary<int, int> _connectionIndices1 = new LDictionary<int, int>();

	private LDictionary<int, LHashSet<int>> _connectionIndices2 = new LDictionary<int, LHashSet<int>>();

	private LHashSet<int> _jointCandidates = new LHashSet<int>();

	private LHashSet<int> _tempObstacles = new LHashSet<int>();

	public int Width => 65536;

	public int Height => 65536;

	private int GetIndex(int x, int y)
	{
		return (x << 16) | y;
	}

	public IEnumerable<int> GetCollisionConnections(LList<Point> startPoints, LList<Point> endPoints)
	{
		LDictionary<int, int> lDictionary = new LDictionary<int, int>(_connectionIndices1);
		LDictionary<int, LHashSet<int>> lDictionary2 = new LDictionary<int, LHashSet<int>>(_connectionIndices2);
		LHashSet<int> lHashSet = new LHashSet<int>(from p in _flags
			where ((Enum)p.Value).HasFlag((Enum)(object)(PointFlags)64)
			select p into t
			select t.Key);
		LList<int> lList = new LList<int>();
		LList<Point> lList2 = new LList<Point>(startPoints);
		lList2.AddRange(endPoints);
		foreach (Point item in lList2)
		{
			int index = GetIndex(item.X, item.Y);
			lDictionary.Remove(index);
			lDictionary2.Remove(index);
		}
		foreach (KeyValuePair<int, int> item2 in lDictionary)
		{
			if (!startPoints.Contains(GetPoint(item2.Key)) && lHashSet.Contains(item2.Key))
			{
				lList.Add(item2.Value);
			}
		}
		if (lDictionary2.Count > 0)
		{
			foreach (KeyValuePair<int, LHashSet<int>> item3 in lDictionary2)
			{
				if (!startPoints.Contains(GetPoint(item3.Key)) && lHashSet.Contains(item3.Key))
				{
					lList.AddRange(item3.Value);
				}
			}
		}
		return lList.Distinct();
	}

	internal Point GetPoint(int index)
	{
		int num = index >> 16;
		int y = index - (num << 16);
		return new Point(num, y);
	}

	public PointFlags GetPointFlags(int x, int y)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0050: Unknown result type (might be due to invalid IL or missing references)
		int index = GetIndex(x, y);
		PointFlags val = (PointFlags)0;
		if (_flags.ContainsKey(index))
		{
			val |= _flags[index];
		}
		if (_jointCandidates.Contains(index))
		{
			val = (PointFlags)(val | 0x20);
		}
		if (_tempObstacles.Contains(index))
		{
			val = (PointFlags)(val | 0x80);
		}
		return val;
	}

	public PointFlags GetPointFlags(Point point)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		return GetPointFlags(point.X, point.Y);
	}

	public IEnumerable<int> GetPointConnectionIndices(int x, int y)
	{
		int index = GetIndex(x, y);
		if (_connectionIndices1.TryGetValue(index, out var value))
		{
			yield return value;
		}
		else
		{
			if (!_connectionIndices2.TryGetValue(index, out var value2))
			{
				yield break;
			}
			foreach (int item in value2)
			{
				yield return item;
			}
		}
	}

	public IEnumerable<int> GetPointConnectionIndices(Point point)
	{
		return GetPointConnectionIndices(point.X, point.Y);
	}

	public bool HasPointConnectionIndex(Point point, int connectionIndex)
	{
		return HasPointConnectionIndex(point.X, point.Y, connectionIndex);
	}

	public bool HasPointConnectionIndex(int x, int y, int connectionIndex)
	{
		int index = GetIndex(x, y);
		if (_connectionIndices1.TryGetValue(index, out var value))
		{
			return value == connectionIndex;
		}
		if (_connectionIndices2.TryGetValue(index, out var value2))
		{
			return value2.Contains(connectionIndex);
		}
		return false;
	}

	public void ClearConnectionIndices(int connectionIndex)
	{
		if (_connectionIndices1.ContainsValue(connectionIndex))
		{
			LList<KeyValuePair<int, int>> lList = new LList<KeyValuePair<int, int>>();
			foreach (KeyValuePair<int, int> item in _connectionIndices1.Where((KeyValuePair<int, int> p) => p.Value == connectionIndex))
			{
				lList.Add(item);
			}
			lList.ForEach(delegate(KeyValuePair<int, int> p)
			{
				_connectionIndices1.Remove(p.Key);
			});
		}
		else
		{
			if (!_connectionIndices2.Values.Any((LHashSet<int> p) => p.Any((int t) => t == connectionIndex)))
			{
				return;
			}
			LList<KeyValuePair<int, LHashSet<int>>> lList2 = new LList<KeyValuePair<int, LHashSet<int>>>();
			foreach (KeyValuePair<int, LHashSet<int>> item2 in _connectionIndices2.Where((KeyValuePair<int, LHashSet<int>> p) => p.Value.Any((int t) => t == connectionIndex)))
			{
				item2.Value.Remove(connectionIndex);
				if (item2.Value.Count == 1)
				{
					_connectionIndices1.Add(item2.Key, item2.Value.First());
					lList2.Add(item2);
				}
			}
			lList2.ForEach(delegate(KeyValuePair<int, LHashSet<int>> p)
			{
				_connectionIndices2.Remove(p.Key);
			});
		}
	}

	public short GetDistance(int x, int y)
	{
		int index = GetIndex(x, y);
		if (_distances.TryGetValue(index, out var value))
		{
			return value;
		}
		return short.MaxValue;
	}

	public short GetDistance(Point point)
	{
		return GetDistance(point.X, point.Y);
	}

	public IEnumerable<Point> GetCeckpoints()
	{
		return (from p in _flags
			where ((Enum)p.Value).HasFlag((Enum)(object)(PointFlags)256)
			select GetPoint(p.Key)).ToArray();
	}

	public void SetPointFlags(Point pointGrid, PointFlags flags)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		SetPointFlags(pointGrid.X, pointGrid.Y, flags);
	}

	public void SetPointFlags(int x, int y, PointFlags flags)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Invalid comparison between Unknown and I4
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Invalid comparison between Unknown and I4
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		int index = GetIndex(x, y);
		PointFlags val = (PointFlags)(flags & -161);
		bool flag = (flags & 0x20) > 0;
		bool flag2 = (flags & 0x80) > 0;
		if ((int)val != 0 && _flags.ContainsKey(index))
		{
			_flags[index] = val;
			if (flag)
			{
				_jointCandidates.Add(index);
			}
			if (flag2)
			{
				_tempObstacles.Add(index);
			}
		}
	}

	public void AddPointFlags(int x, int y, PointFlags flags, int connectionIndex)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Invalid comparison between Unknown and I4
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Invalid comparison between Unknown and I4
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		int index = GetIndex(x, y);
		PointFlags val = (PointFlags)(flags & -161);
		bool num = (flags & 0x20) > 0;
		bool flag = (flags & 0x80) > 0;
		if ((int)val != 0)
		{
			if (_flags.ContainsKey(index))
			{
				_flags[index] |= val;
			}
			else
			{
				_flags[index] = val;
			}
		}
		if (num)
		{
			_jointCandidates.Add(index);
		}
		if (flag)
		{
			_tempObstacles.Add(index);
		}
		if (connectionIndex < 0)
		{
			return;
		}
		LHashSet<int> lHashSet;
		if (_connectionIndices1.TryGetValue(index, out var value))
		{
			if (value != connectionIndex)
			{
				lHashSet = new LHashSet<int>();
				lHashSet.Add(value);
				lHashSet.Add(connectionIndex);
				_connectionIndices2[index] = lHashSet;
				_connectionIndices1.Remove(index);
			}
		}
		else if (_connectionIndices2.TryGetValue(index, out lHashSet))
		{
			lHashSet.Add(connectionIndex);
		}
		else
		{
			_connectionIndices1.Add(index, connectionIndex);
		}
	}

	public void AddPointFlags(Point point, PointFlags flags, int connectionIndex)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		AddPointFlags(point.X, point.Y, flags, connectionIndex);
	}

	public bool IsBend(int x, int y)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		int index = GetIndex(x, y);
		if (_flags.TryGetValue(index, out var value))
		{
			if (((Enum)value).HasFlag((Enum)(object)(PointFlags)3) || ((Enum)value).HasFlag((Enum)(object)(PointFlags)9) || ((Enum)value).HasFlag((Enum)(object)(PointFlags)12) || ((Enum)value).HasFlag((Enum)(object)(PointFlags)6))
			{
				result = true;
			}
			return result;
		}
		return false;
	}

	public bool IsJoint(int x, int y)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		int index = GetIndex(x, y);
		PointFlags val = _flags[index];
		if (((Enum)val).HasFlag((Enum)(object)(PointFlags)16))
		{
			result = true;
		}
		return result;
	}

	private void ClearPointFlags(int index, PointFlags flags)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Invalid comparison between Unknown and I4
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between Unknown and I4
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0070: Unknown result type (might be due to invalid IL or missing references)
		PointFlags val = (PointFlags)(flags & -161);
		bool num = (flags & 0x20) > 0;
		bool flag = (flags & 0x80) > 0;
		if ((int)val != 0 && _flags.ContainsKey(index))
		{
			PointFlags val2 = _flags[index];
			val2 &= ~val;
			if ((int)val2 == 0)
			{
				_flags.Remove(index);
				_connectionIndices1.Remove(index);
				_connectionIndices2.Remove(index);
			}
			else
			{
				_flags[index] = val2;
			}
		}
		if (num)
		{
			_jointCandidates.Remove(index);
		}
		if (flag)
		{
			_tempObstacles.Remove(index);
		}
	}

	public void ClearPointFlags(int x, int y, PointFlags flags)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		ClearPointFlags(GetIndex(x, y), flags);
	}

	public void ClearPointFlags(Point point, PointFlags flags)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		ClearPointFlags(point.X, point.Y, flags);
	}

	public void ClearPointFlags(PointFlags flags)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Invalid comparison between Unknown and I4
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		PointFlags val = (PointFlags)(flags & -161);
		bool flag = (flags & 0x20) > 0;
		bool flag2 = (flags & 0x80) > 0;
		if ((int)val != 0)
		{
			foreach (int item in new LList<int>(_flags.Keys))
			{
				ClearPointFlags(item, val);
			}
		}
		if (flag)
		{
			_jointCandidates.Clear();
		}
		if (flag2)
		{
			_tempObstacles.Clear();
		}
	}

	public void ClearPointFlags()
	{
		_flags.Clear();
	}

	public void SetDistance(int x, int y, short nDistance)
	{
		int index = GetIndex(x, y);
		if (_distances.ContainsKey(index) && nDistance == short.MaxValue)
		{
			_distances.Remove(index);
		}
		else
		{
			_distances[index] = nDistance;
		}
	}

	public void SetDistance(Point point, short nDistance)
	{
		SetDistance(point.X, point.Y, nDistance);
	}

	public void ClearDistances()
	{
		_distances.Clear();
	}

	public Rectangle GetBoundingRectangle()
	{
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		int num = int.MaxValue;
		int num2 = int.MaxValue;
		int num3 = int.MinValue;
		int num4 = int.MinValue;
		foreach (KeyValuePair<int, PointFlags> flag in _flags)
		{
			int key = flag.Key;
			int val = key >> 16;
			int val2 = key & 0xFFFF;
			if ((int)flag.Value != 0)
			{
				num = Math.Min(num, val);
				num2 = Math.Min(num2, val2);
				num3 = Math.Max(num3, val);
				num4 = Math.Max(num4, val2);
			}
		}
		return new Rectangle(num, num2, num3 - num, num4 - num2);
	}
}
