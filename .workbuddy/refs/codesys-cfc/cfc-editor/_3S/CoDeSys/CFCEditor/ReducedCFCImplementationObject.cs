using System;
using System.Collections;
using System.Runtime.CompilerServices;
using System.Threading;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{775B6A5D-F4A8-4E98-A804-EF6488660DF8}")]
[StorageVersion("3.5.0.0")]
internal class ReducedCFCImplementationObject : GenericObject2, ICFCRoutingImplementationObject, ICFCImplementationObject, IImplementationObject, IEmbeddedObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelSnippetProvider
{
	[TypeGuid("{64F091E1-5E34-45BC-8008-BACB4225254B}")]
	[StorageVersion("3.5.0.0")]
	private class CFCItemList : GenericObject2, ICFCItemList, IEnumerable, IGenericObject, IArchivable, ICloneable, IComparable
	{
		private object _owner;

		private LList<ICFCItem> _items;

		[CompilerGenerated]
		private CFCItemEventHandler m_ItemAdded;

		[CompilerGenerated]
		private CFCItemEventHandler m_ItemRemoved;

		public object Owner
		{
			get
			{
				return _owner;
			}
			set
			{
				throw new NotSupportedException();
			}
		}

		public int Count => _items.Count;

		public ICFCItem this[int index]
		{
			get
			{
				return _items[index];
			}
			set
			{
				throw new NotSupportedException();
			}
		}

		public event CFCItemEventHandler ItemAdded
		{
			[CompilerGenerated]
			add
			{
				//IL_0010: Unknown result type (might be due to invalid IL or missing references)
				//IL_0016: Expected O, but got Unknown
				CFCItemEventHandler val = this.m_ItemAdded;
				CFCItemEventHandler val2;
				do
				{
					val2 = val;
					CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
					val = Interlocked.CompareExchange(ref this.m_ItemAdded, value2, val2);
				}
				while (val != val2);
			}
			[CompilerGenerated]
			remove
			{
				//IL_0010: Unknown result type (might be due to invalid IL or missing references)
				//IL_0016: Expected O, but got Unknown
				CFCItemEventHandler val = this.m_ItemAdded;
				CFCItemEventHandler val2;
				do
				{
					val2 = val;
					CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
					val = Interlocked.CompareExchange(ref this.m_ItemAdded, value2, val2);
				}
				while (val != val2);
			}
		}

		public event CFCItemEventHandler ItemRemoved
		{
			[CompilerGenerated]
			add
			{
				//IL_0010: Unknown result type (might be due to invalid IL or missing references)
				//IL_0016: Expected O, but got Unknown
				CFCItemEventHandler val = this.m_ItemRemoved;
				CFCItemEventHandler val2;
				do
				{
					val2 = val;
					CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
					val = Interlocked.CompareExchange(ref this.m_ItemRemoved, value2, val2);
				}
				while (val != val2);
			}
			[CompilerGenerated]
			remove
			{
				//IL_0010: Unknown result type (might be due to invalid IL or missing references)
				//IL_0016: Expected O, but got Unknown
				CFCItemEventHandler val = this.m_ItemRemoved;
				CFCItemEventHandler val2;
				do
				{
					val2 = val;
					CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
					val = Interlocked.CompareExchange(ref this.m_ItemRemoved, value2, val2);
				}
				while (val != val2);
			}
		}

		public CFCItemList()
		{
		}

		internal CFCItemList(object owner, LList<ICFCItem> items)
		{
			if (items == null)
			{
				throw new ArgumentNullException("items");
			}
			_owner = owner;
			_items = items;
		}

		public bool Contains(ICFCItem item)
		{
			return _items.Contains(item);
		}

		public bool Contains(long id)
		{
			return IndexOf(id) >= 0;
		}

		public int IndexOf(ICFCItem item)
		{
			if (item == null)
			{
				throw new ArgumentNullException("item");
			}
			return IndexOf(item.Id);
		}

		public int IndexOf(long id)
		{
			for (int i = 0; i < _items.Count; i++)
			{
				if (_items[i].Id == id)
				{
					return i;
				}
			}
			return -1;
		}

		public int Add(ICFCItem item)
		{
			throw new NotSupportedException();
		}

		public void Insert(int nIndex, ICFCItem item)
		{
			throw new NotSupportedException();
		}

		public void Remove(ICFCItem item)
		{
			throw new NotSupportedException();
		}

		public void Remove(long nId)
		{
			throw new NotSupportedException();
		}

		public void RemoveAt(int nIndex)
		{
			throw new NotSupportedException();
		}

		public void Clear()
		{
			throw new NotSupportedException();
		}

		public void CopyTo(Array array, int index)
		{
			((ICollection)_items).CopyTo(array, index);
		}

		public IEnumerator GetEnumerator()
		{
			foreach (ICFCItem item in _items)
			{
				yield return item;
			}
		}
	}

	private ICFCImplementationObject _implObjOriginal;

	private CFCItemList _reducedItemList;

	private long _selectedPageId;

	private bool _includesPage;

	private LDictionary<long, ICFCItem> _idToPins = new LDictionary<long, ICFCItem>();

	[CompilerGenerated]
	private CFCItemEventHandler m_ItemAdded;

	[CompilerGenerated]
	private CFCItemEventHandler m_ItemRemoved;

	[CompilerGenerated]
	private CFCItemChangedEventHandler m_ItemChanged;

	public ICFCItemList Items => (ICFCItemList)(object)_reducedItemList;

	public IObject OwnerObject
	{
		get
		{
			return ((IEmbeddedObject)_implObjOriginal).OwnerObject;
		}
		set
		{
			throw new NotSupportedException();
		}
	}

	public ICFCConnectionPathTable RoutingPaths
	{
		get
		{
			//IL_0006: Unknown result type (might be due to invalid IL or missing references)
			return ((ICFCRoutingImplementationObject)_implObjOriginal).RoutingPaths;
		}
		set
		{
			//IL_0006: Unknown result type (might be due to invalid IL or missing references)
			((ICFCRoutingImplementationObject)_implObjOriginal).RoutingPaths = value;
		}
	}

	public event CFCItemEventHandler ItemAdded
	{
		[CompilerGenerated]
		add
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemEventHandler val = this.m_ItemAdded;
			CFCItemEventHandler val2;
			do
			{
				val2 = val;
				CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemAdded, value2, val2);
			}
			while (val != val2);
		}
		[CompilerGenerated]
		remove
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemEventHandler val = this.m_ItemAdded;
			CFCItemEventHandler val2;
			do
			{
				val2 = val;
				CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemAdded, value2, val2);
			}
			while (val != val2);
		}
	}

	public event CFCItemEventHandler ItemRemoved
	{
		[CompilerGenerated]
		add
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemEventHandler val = this.m_ItemRemoved;
			CFCItemEventHandler val2;
			do
			{
				val2 = val;
				CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemRemoved, value2, val2);
			}
			while (val != val2);
		}
		[CompilerGenerated]
		remove
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemEventHandler val = this.m_ItemRemoved;
			CFCItemEventHandler val2;
			do
			{
				val2 = val;
				CFCItemEventHandler value2 = (CFCItemEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemRemoved, value2, val2);
			}
			while (val != val2);
		}
	}

	public event CFCItemChangedEventHandler ItemChanged
	{
		[CompilerGenerated]
		add
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemChangedEventHandler val = this.m_ItemChanged;
			CFCItemChangedEventHandler val2;
			do
			{
				val2 = val;
				CFCItemChangedEventHandler value2 = (CFCItemChangedEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemChanged, value2, val2);
			}
			while (val != val2);
		}
		[CompilerGenerated]
		remove
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			CFCItemChangedEventHandler val = this.m_ItemChanged;
			CFCItemChangedEventHandler val2;
			do
			{
				val2 = val;
				CFCItemChangedEventHandler value2 = (CFCItemChangedEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ItemChanged, value2, val2);
			}
			while (val != val2);
		}
	}

	internal ReducedCFCImplementationObject(ICFCImplementationObject implObjOriginal, LList<ICFCItem> reducedItemList, long selectedPageId, bool includesPage)
	{
		if (implObjOriginal == null)
		{
			throw new ArgumentNullException("implObjOriginal");
		}
		if (reducedItemList == null)
		{
			throw new ArgumentNullException("reducedItemList");
		}
		_implObjOriginal = implObjOriginal;
		_reducedItemList = new CFCItemList(this, reducedItemList);
		_selectedPageId = selectedPageId;
		_includesPage = includesPage;
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem p) => p is ICFCPin);
		Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			_idToPins[item.Id] = item;
		}
	}

	public ReducedCFCImplementationObject()
	{
	}

	public ICFCItem Find(long id)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Expected O, but got Unknown
		foreach (ICFCItem reducedItem in _reducedItemList)
		{
			ICFCItem val = reducedItem;
			if (val.Id == id)
			{
				return val;
			}
		}
		_idToPins.TryGetValue(id, out var value);
		return value;
	}

	public int GetExecutionOrder(ICFCItem item)
	{
		return _implObjOriginal.GetExecutionOrder(item);
	}

	public void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCImplementationObject)(object)this);
	}

	public string GetPositionText(long position)
	{
		return ((IEmbeddedObject)_implObjOriginal).GetPositionText(position);
	}

	public string GetContentString(ref long position, ref int length, bool word)
	{
		return ((IEmbeddedObject)_implObjOriginal).GetContentString(ref position, ref length, word);
	}

	public override object Clone()
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Expected O, but got Unknown
		ICFCImplementationObject val = (ICFCImplementationObject)((ICloneable)_implObjOriginal).Clone();
		ReducedCFCImplementationObjectBuilder reducedCFCImplementationObjectBuilder = new ReducedCFCImplementationObjectBuilder(_selectedPageId, _includesPage);
		val.Accept((ICFCItemVisitor)(object)reducedCFCImplementationObjectBuilder);
		return new ReducedCFCImplementationObject(val, reducedCFCImplementationObjectBuilder.Items, _selectedPageId, _includesPage);
	}

	public string GetDeclarationSnippet()
	{
		return ((ILanguageModelSnippetProvider)_implObjOriginal).GetDeclarationSnippet();
	}

	public string GetImplementationSnippet()
	{
		return ((ILanguageModelSnippetProvider)_implObjOriginal).GetImplementationSnippet();
	}
}
