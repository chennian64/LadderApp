#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{584EFFBC-813E-443A-BF78-AD9C8D49DB41}")]
[StorageVersion("3.5.3.0")]
public class CFCPointList : GenericObject2, ICFCPointList, IList<ICFCPoint>, ICollection<ICFCPoint>, IEnumerable<ICFCPoint>, IEnumerable, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("InnerList")]
	[StorageVersion("3.5.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<ICFCPoint> _innerList = new LList<ICFCPoint>();

	public ICFCPoint this[int nIndex]
	{
		get
		{
			return _innerList[nIndex];
		}
		set
		{
			RemoveAt(nIndex);
			Insert(nIndex, value);
		}
	}

	public int Count => _innerList.Count;

	public bool IsReadOnly => false;

	public void RemoveAt(int nIndex)
	{
		Debug.Assert(this[nIndex] != null);
		_innerList.RemoveAt(nIndex);
	}

	public void Insert(int nIndex, ICFCPoint point)
	{
		if (point == null)
		{
			throw new ArgumentNullException("point");
		}
		_innerList.Insert(nIndex, point);
	}

	public void Remove(ICFCPoint point)
	{
		int num = IndexOf(point);
		if (num >= 0)
		{
			RemoveAt(num);
		}
	}

	public bool Contains(ICFCPoint point)
	{
		return IndexOf(point) >= 0;
	}

	public void Clear()
	{
		for (int num = _innerList.Count - 1; num >= 0; num--)
		{
			RemoveAt(num);
		}
	}

	public int IndexOf(int x, int y)
	{
		for (int i = 0; i < _innerList.Count; i++)
		{
			if (this[i].X == x && this[i].Y == y)
			{
				return i;
			}
		}
		return -1;
	}

	public int IndexOf(ICFCPoint point)
	{
		if (point == null)
		{
			throw new ArgumentNullException("item");
		}
		return IndexOf(point.X, point.Y);
	}

	public bool Any(Func<ICFCPoint, bool> predicate)
	{
		return _innerList.Any(predicate);
	}

	public ICFCPoint First(Func<ICFCPoint, bool> predicate)
	{
		return _innerList.First(predicate);
	}

	public ICFCPoint FirstOrDefault(Func<ICFCPoint, bool> predicate)
	{
		return _innerList.FirstOrDefault(predicate);
	}

	public ICFCPoint Last()
	{
		if (Count == 0)
		{
			return null;
		}
		return _innerList[Count - 1];
	}

	public ICFCPoint[] ToArray()
	{
		return _innerList.ToArray();
	}

	public IEnumerable<ICFCPoint> Where(Func<ICFCPoint, bool> predicate)
	{
		return _innerList.Where(predicate);
	}

	public int RemoveAll(Predicate<ICFCPoint> match)
	{
		return _innerList.RemoveAll(match);
	}

	public void Add(ICFCPoint point)
	{
		int count = Count;
		Insert(count, point);
	}

	public void CopyTo(ICFCPoint[] array, int arrayIndex)
	{
		((ICollection)_innerList).CopyTo((Array)array, arrayIndex);
	}

	bool ICollection<ICFCPoint>.Remove(ICFCPoint item)
	{
		return _innerList.Remove(item);
	}

	IEnumerator<ICFCPoint> IEnumerable<ICFCPoint>.GetEnumerator()
	{
		return _innerList.GetEnumerator();
	}

	IEnumerator IEnumerable.GetEnumerator()
	{
		return _innerList.GetEnumerator();
	}
}
