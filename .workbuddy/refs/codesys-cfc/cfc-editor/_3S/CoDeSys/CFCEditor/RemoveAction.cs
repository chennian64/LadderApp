#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Reflection;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class RemoveAction : AbstractAction
{
	private class OwningListDescriptor
	{
		private long _ownerItemId;

		private MethodInfo _getListMethod;

		public OwningListDescriptor(ICFCItem ownerItem, string stListPropertyName)
		{
			if (ownerItem == null)
			{
				throw new ArgumentNullException("ownerItem");
			}
			if (stListPropertyName == null)
			{
				throw new ArgumentNullException("stListPropertyName");
			}
			_ownerItemId = ownerItem.Id;
			_getListMethod = ((object)ownerItem).GetType().GetProperty(stListPropertyName).GetGetMethod();
		}

		public OwningListDescriptor(ICFCImplementationObject ownerImplObj)
		{
			_ownerItemId = -1L;
			_getListMethod = typeof(ICFCImplementationObject).GetProperty("Items").GetGetMethod();
		}

		public ICFCItemList GetOwningList(ICFCImplementationObject implObj)
		{
			//IL_0040: Unknown result type (might be due to invalid IL or missing references)
			//IL_0046: Expected O, but got Unknown
			//IL_0017: Unknown result type (might be due to invalid IL or missing references)
			//IL_001d: Expected O, but got Unknown
			if (_ownerItemId >= 0)
			{
				ICFCItem val = implObj.Find(_ownerItemId);
				Debug.Assert(val != null);
				return (ICFCItemList)_getListMethod.Invoke(val, null);
			}
			return (ICFCItemList)_getListMethod.Invoke(implObj, null);
		}
	}

	private ICFCItem[] _items;

	private OwningListDescriptor[] _owningListDescriptors;

	private int[] _indices;

	private bool _bKeepConnectionPathsInTable;

	public override string Description => string.Empty;

	public RemoveAction(IHost host, long[] itemIds, bool bAutoRemoveConnectedItems, bool bKeepConnectionPathsInTable = false)
		: base(host)
	{
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Expected O, but got Unknown
		//IL_020b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0212: Expected O, but got Unknown
		//IL_02a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a9: Unknown result type (might be due to invalid IL or missing references)
		//IL_02bc: Expected I4, but got Unknown
		//IL_011c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0123: Expected O, but got Unknown
		//IL_012e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0157: Unknown result type (might be due to invalid IL or missing references)
		//IL_0161: Expected O, but got Unknown
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		LDictionary<long, OwningListDescriptor> lDictionary = new LDictionary<long, OwningListDescriptor>();
		int num = 0;
		int num2 = 0;
		_bKeepConnectionPathsInTable = bKeepConnectionPathsInTable;
		long[] array = itemIds;
		foreach (long num3 in array)
		{
			ICFCItem val = modifiableImplementationObject.Find(num3);
			Debug.Assert(val != null);
			if (val is ICFCConnection)
			{
				lDictionary[val.Id] = new OwningListDescriptor(modifiableImplementationObject);
			}
			else if (val is ICFCElement)
			{
				lDictionary[val.Id] = new OwningListDescriptor(modifiableImplementationObject);
				if (!bAutoRemoveConnectedItems)
				{
					continue;
				}
				foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(modifiableImplementationObject, (ICFCElement)val))
				{
					lDictionary[((ICFCItem)associatedConnection).Id] = new OwningListDescriptor(modifiableImplementationObject);
				}
			}
			else
			{
				if (!(val is ICFCPage))
				{
					continue;
				}
				lDictionary[val.Id] = new OwningListDescriptor(modifiableImplementationObject);
				if (!bAutoRemoveConnectedItems)
				{
					continue;
				}
				foreach (ICFCItem item in (IEnumerable)modifiableImplementationObject.Items)
				{
					ICFCItem val2 = item;
					if (!(val2 is ICFCElement2) || ((ICFCElement2)val2).OwningPageId != val.Id)
					{
						continue;
					}
					lDictionary[val2.Id] = new OwningListDescriptor(modifiableImplementationObject);
					foreach (ICFCConnection associatedConnection2 in Common.GetAssociatedConnections(modifiableImplementationObject, (ICFCElement)val2))
					{
						lDictionary[((ICFCItem)associatedConnection2).Id] = new OwningListDescriptor(modifiableImplementationObject);
					}
				}
			}
		}
		array = itemIds;
		foreach (long num4 in array)
		{
			ICFCItem val3 = modifiableImplementationObject.Find(num4);
			Debug.Assert(val3 != null);
			if (!(val3 is ICFCPin) || !bAutoRemoveConnectedItems)
			{
				continue;
			}
			ICFCPin val4 = (ICFCPin)val3;
			object owner = ((ICFCItem)val4).OwningList.Owner;
			ICFCElement val5 = (ICFCElement)((owner is ICFCElement) ? owner : null);
			Debug.Assert(val5 != null);
			if (lDictionary.ContainsKey(((ICFCItem)val5).Id))
			{
				continue;
			}
			IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(modifiableImplementationObject, val4);
			Debug.Assert(associatedConnections != null);
			if (associatedConnections.Count > 0)
			{
				foreach (ICFCConnection item2 in associatedConnections)
				{
					lDictionary[((ICFCItem)item2).Id] = new OwningListDescriptor(modifiableImplementationObject);
				}
				continue;
			}
			PinDirection direction = val4.Direction;
			switch ((int)direction)
			{
			case 0:
			case 2:
				if (val5.Inputs.Count - num - 1 >= val5.MinInputPinCount)
				{
					int num6 = val5.Inputs.IndexOf((ICFCItem)(object)val4);
					lDictionary[((ICFCItem)val4).Id] = new OwningListDescriptor((ICFCItem)(object)val5, "Inputs");
					lDictionary[val5.Texts[num6].Id] = new OwningListDescriptor((ICFCItem)(object)val5, "Texts");
					num++;
				}
				break;
			case 1:
				if (val5.Outputs.Count - num2 - 1 >= val5.MinOutputPinCount)
				{
					int num5 = val5.Outputs.IndexOf((ICFCItem)(object)val4);
					lDictionary[((ICFCItem)val4).Id] = new OwningListDescriptor((ICFCItem)(object)val5, "Outputs");
					lDictionary[val5.Texts[val5.Inputs.Count + num5].Id] = new OwningListDescriptor((ICFCItem)(object)val5, "Texts");
					num2++;
				}
				break;
			}
		}
		_items = (ICFCItem[])(object)new ICFCItem[lDictionary.Count];
		_owningListDescriptors = new OwningListDescriptor[lDictionary.Count];
		_indices = new int[lDictionary.Count];
		int num7 = 0;
		foreach (KeyValuePair<long, OwningListDescriptor> item3 in lDictionary)
		{
			_items[num7] = modifiableImplementationObject.Find(item3.Key);
			_owningListDescriptors[num7] = item3.Value;
			num7++;
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		Debug.Assert(_items != null);
		Debug.Assert(_owningListDescriptors != null);
		Debug.Assert(_indices != null);
		Debug.Assert(_items.Length == _owningListDescriptors.Length);
		Debug.Assert(_items.Length == _indices.Length);
		long[] array = new long[_items.Length];
		for (int num = _items.Length - 1; num >= 0; num--)
		{
			array[num] = _items[num].Id;
			ICFCItem val = AbstractAction.CreateCloneOfPrototypeItem<ICFCItem>(_items[num], modifiableImplementationObject, bAlwaysAssignNewIds: false);
			_owningListDescriptors[num].GetOwningList(modifiableImplementationObject).Insert(_indices[num], val);
		}
		return array;
	}

	public override object Redo()
	{
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		Debug.Assert(_items != null);
		Debug.Assert(_owningListDescriptors != null);
		Debug.Assert(_indices != null);
		Debug.Assert(_items.Length == _owningListDescriptors.Length);
		Debug.Assert(_items.Length == _indices.Length);
		for (int i = 0; i < _items.Length; i++)
		{
			if (!_bKeepConnectionPathsInTable)
			{
				if (_items[i] is ICFCConnection)
				{
					ICFCItem obj = _items[i];
					ICFCConnection val = (ICFCConnection)(object)((obj is ICFCConnection) ? obj : null);
					if (val != null && modifiableImplementationObject is ICFCRoutingImplementationObject)
					{
						Common.RemoveConnectionOutOfRoutingTable(((ICFCRoutingImplementationObject)modifiableImplementationObject).RoutingPaths, val, bConnectionDeleted: true);
					}
				}
				else if (_items[i] is ICFCPin && modifiableImplementationObject is ICFCRoutingImplementationObject)
				{
					ICFCItem obj2 = _items[i];
					object owner = ((obj2 is ICFCPin) ? obj2 : null).OwningList.Owner;
					ICFCElement val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
					if (val2 != null)
					{
						Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)(object)((modifiableImplementationObject is ICFCRoutingImplementationObject) ? modifiableImplementationObject : null), val2);
					}
				}
			}
			ICFCItemList owningList = _owningListDescriptors[i].GetOwningList(modifiableImplementationObject);
			Debug.Assert(owningList != null);
			_indices[i] = owningList.IndexOf(_items[i]);
			Debug.Assert(_indices[i] >= 0);
			owningList.RemoveAt(_indices[i]);
		}
		return _items.Select((ICFCItem p) => p.Id).ToArray();
	}
}
