#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{CD57BA20-558B-4b98-96C1-73C6000C3087}")]
[StorageVersion("3.3.0.0")]
public class CFCItemList : GenericObject2, ICFCItemList, IEnumerable, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("InnerList")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<ICFCItem> _innerList = new LList<ICFCItem>();

	private object _owner;

	public static readonly CFCItemList Empty = new CFCItemList();

	private WeakMulticastDelegate _ehItemAdded;

	private WeakMulticastDelegate _ehItemRemoved;

	public object Owner
	{
		get
		{
			return _owner;
		}
		set
		{
			_owner = value;
		}
	}

	public ICFCItem this[int nIndex]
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

	public event CFCItemEventHandler ItemAdded
	{
		add
		{
			_ehItemAdded = WeakMulticastDelegate.CombineUnique(_ehItemAdded, (Delegate)(object)value);
		}
		remove
		{
			_ehItemAdded = WeakMulticastDelegate.Remove(_ehItemAdded, (Delegate)(object)value);
		}
	}

	public event CFCItemEventHandler ItemRemoved
	{
		add
		{
			_ehItemRemoved = WeakMulticastDelegate.CombineUnique(_ehItemRemoved, (Delegate)(object)value);
		}
		remove
		{
			_ehItemRemoved = WeakMulticastDelegate.Remove(_ehItemRemoved, (Delegate)(object)value);
		}
	}

	public override void AfterClone()
	{
		((GenericObject)this).AfterClone();
		foreach (ICFCItem inner in _innerList)
		{
			inner.OwningList = (ICFCItemList)(object)this;
		}
	}

	public override void AfterDeserialize()
	{
		((GenericObject)this).AfterDeserialize();
		foreach (ICFCItem inner in _innerList)
		{
			inner.OwningList = (ICFCItemList)(object)this;
		}
	}

	public void RemoveAt(int nIndex)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Expected O, but got Unknown
		ICFCItem val = this[nIndex];
		Debug.Assert(val != null);
		_innerList.RemoveAt(nIndex);
		OnItemRemoved(new CFCItemEventArgs(val));
		val.OwningList = null;
	}

	public void Insert(int nIndex, ICFCItem item)
	{
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected O, but got Unknown
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		if (item.OwningList != null)
		{
			throw new ArgumentException("The specified item already belongs to another list.");
		}
		_innerList.Insert(nIndex, item);
		item.OwningList = (ICFCItemList)(object)this;
		OnItemAdded(new CFCItemEventArgs(item));
	}

	public void CopyTo(Array array, int nIndex)
	{
		((ICollection)_innerList).CopyTo(array, nIndex);
	}

	public void Remove(long nId)
	{
		int num = IndexOf(nId);
		if (num >= 0)
		{
			RemoveAt(num);
		}
	}

	public void Remove(ICFCItem item)
	{
		int num = IndexOf(item);
		if (num >= 0)
		{
			RemoveAt(num);
		}
	}

	public bool Contains(long nId)
	{
		return IndexOf(nId) >= 0;
	}

	public bool Contains(ICFCItem item)
	{
		return IndexOf(item) >= 0;
	}

	public void Clear()
	{
		for (int num = _innerList.Count - 1; num >= 0; num--)
		{
			RemoveAt(num);
		}
	}

	public int IndexOf(long nId)
	{
		for (int i = 0; i < _innerList.Count; i++)
		{
			if (this[i].Id == nId)
			{
				return i;
			}
		}
		return -1;
	}

	public int IndexOf(ICFCItem item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		return IndexOf(item.Id);
	}

	public int Add(ICFCItem item)
	{
		int count = Count;
		Insert(count, item);
		return count;
	}

	public IEnumerator GetEnumerator()
	{
		return _innerList.GetEnumerator();
	}

	protected virtual void OnItemAdded(CFCItemEventArgs e)
	{
		if (_ehItemAdded != null)
		{
			_ehItemAdded.Invoke(this, e);
		}
	}

	protected virtual void OnItemRemoved(CFCItemEventArgs e)
	{
		if (_ehItemRemoved != null)
		{
			_ehItemRemoved.Invoke(this, e);
		}
	}
}
