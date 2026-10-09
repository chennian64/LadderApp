#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{587D6556-CFE6-4e76-9CC9-FC0DAF0C8C29}")]
[StorageVersion("3.3.0.0")]
public class SFCElementList : GenericObject2, IEnumerable
{
	[DefaultSerialization("InnerList")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<ISFCElement> _innerList = new LList<ISFCElement>();

	private WeakMulticastDelegate _ehElementAdded;

	private WeakMulticastDelegate _ehElementRemoved;

	public ISFCElement this[int nIndex]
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

	public event SFCElementEventHandler ElementAdded
	{
		add
		{
			_ehElementAdded = WeakMulticastDelegate.CombineUnique(_ehElementAdded, (Delegate)(object)value);
		}
		remove
		{
			_ehElementAdded = WeakMulticastDelegate.Remove(_ehElementAdded, (Delegate)(object)value);
		}
	}

	public event SFCElementEventHandler ElementRemoved
	{
		add
		{
			_ehElementRemoved = WeakMulticastDelegate.CombineUnique(_ehElementRemoved, (Delegate)(object)value);
		}
		remove
		{
			_ehElementRemoved = WeakMulticastDelegate.Remove(_ehElementRemoved, (Delegate)(object)value);
		}
	}

	public override void AfterClone()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Expected O, but got Unknown
		((GenericObject)this).AfterClone();
		foreach (ISFCElement inner in _innerList)
		{
			OnElementAdded(new SFCElementEventArgs(inner));
		}
	}

	public override void AfterDeserialize()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Expected O, but got Unknown
		((GenericObject)this).AfterDeserialize();
		foreach (ISFCElement inner in _innerList)
		{
			OnElementAdded(new SFCElementEventArgs(inner));
		}
	}

	public void RemoveAt(int nIndex)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Expected O, but got Unknown
		ISFCElement val = this[nIndex];
		Debug.Assert(val != null);
		_innerList.RemoveAt(nIndex);
		OnElementRemoved(new SFCElementEventArgs(val));
	}

	public void Insert(int nIndex, ISFCElement element)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Expected O, but got Unknown
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		_innerList.Insert(nIndex, element);
		OnElementAdded(new SFCElementEventArgs(element));
	}

	public void CopyTo(ISFCElement[] array, int nIndex)
	{
		_innerList.CopyTo(array, nIndex);
	}

	public void Remove(long nId)
	{
		int num = IndexOf(nId);
		if (num >= 0)
		{
			RemoveAt(num);
		}
	}

	public void Remove(ISFCElement element)
	{
		int num = IndexOf(element);
		if (num >= 0)
		{
			RemoveAt(num);
		}
	}

	public bool Contains(long nId)
	{
		return IndexOf(nId) >= 0;
	}

	public bool Contains(ISFCElement element)
	{
		return IndexOf(element) >= 0;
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
			if (((ISFCItem)this[i]).Id == nId)
			{
				return i;
			}
		}
		return -1;
	}

	public int IndexOf(ISFCElement element)
	{
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		return IndexOf(((ISFCItem)element).Id);
	}

	public int Add(ISFCElement element)
	{
		int count = Count;
		Insert(count, element);
		return count;
	}

	public IEnumerator GetEnumerator()
	{
		return _innerList.GetEnumerator();
	}

	protected virtual void OnElementAdded(SFCElementEventArgs e)
	{
		if (_ehElementAdded != null)
		{
			_ehElementAdded.Invoke(this, e);
		}
	}

	protected virtual void OnElementRemoved(SFCElementEventArgs e)
	{
		if (_ehElementRemoved != null)
		{
			_ehElementRemoved.Invoke(this, e);
		}
	}
}
