#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

public class CFCDiff
{
	private ICFCImplementationObject _implObjLeft;

	private ICFCImplementationObject _implObjRight;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bOpposeChanges;

	private LList<IDiffItem> _diffItems;

	private AcceptState[] _acceptStates;

	private int _nAdditionsCount;

	private int _nDeletionsCount;

	private int _nChangesCount;

	private LDictionary<long, int> _dictIdToIndexLeft;

	private LDictionary<long, int> _dictIdToIndexRight;

	private LDictionary<int, long> _dictIndexToPage;

	private ICFCItemComparer _cfcDiffComparer;

	internal int AdditionsCount => _nAdditionsCount;

	internal int DeletionsCount => _nDeletionsCount;

	internal int ChangesCount => _nChangesCount;

	public event ShadowItemCreatedEventHandler ShadowItemCreated;

	internal CFCDiff(ICFCImplementationObject implObjLeft, ICFCImplementationObject implObjRight, bool bIgnoreWhitespace, bool bIgnoreComments, bool bOpposeChanges)
	{
		if (implObjLeft == null)
		{
			throw new ArgumentNullException("implObjLeft");
		}
		if (implObjRight == null)
		{
			throw new ArgumentNullException("implObjRight");
		}
		_implObjLeft = implObjLeft;
		_implObjRight = implObjRight;
		_bIgnoreWhitespace = bIgnoreWhitespace;
		_bIgnoreComments = bIgnoreComments;
		_bOpposeChanges = bOpposeChanges;
		_dictIdToIndexLeft = new LDictionary<long, int>();
		_dictIdToIndexRight = new LDictionary<long, int>();
		_dictIndexToPage = new LDictionary<int, long>();
	}

	protected virtual void OnShadowItemCreated(ShadowItemEventArgs e)
	{
		if (this.ShadowItemCreated != null)
		{
			this.ShadowItemCreated(this, e);
		}
	}

	internal DiffState GetDiffState(int nVirtualLine)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		return _diffItems[nVirtualLine].DiffState;
	}

	internal AcceptState GetAcceptState(int nVirtualLine)
	{
		return _acceptStates[nVirtualLine];
	}

	internal void SetAcceptState(int nVirtualLine, AcceptState acceptState, ICFCImplementationObject newImpl)
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Expected I4, but got Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Expected I4, but got Unknown
		_ = _diffItems[nVirtualLine];
		_acceptStates[nVirtualLine] = (AcceptState)(int)acceptState;
		if (_dictIndexToPage.ContainsKey(nVirtualLine) && IsPageFullyAccepted(nVirtualLine, acceptState, out var nPageId))
		{
			IDiffItem val = _diffItems.FirstOrDefault((IDiffItem p) => p.LeftItem is ICFCPage && ((ICFCItem)(ICFCPage)p.LeftItem).Id == nPageId);
			if (val != null)
			{
				int num = _diffItems.IndexOf(val);
				_acceptStates[num] = (AcceptState)(int)acceptState;
				ICFCItem virtualLeftItem = GetVirtualLeftItem(num);
				ICFCItem obj = newImpl.Find(virtualLeftItem.Id);
				ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((obj is ICFCModification) ? obj : null));
				((ICFCModification)((obj is ICFCModification) ? obj : null)).Accepted = true;
			}
		}
	}

	private bool IsPageOriented(ICFCImplementationObject impl)
	{
		if (TypeGuidAttribute.FromObject((object)impl).Guid == Common.GUID_PAGEORIENTED_CFCIMPLEMENTATIONOBJECT)
		{
			return true;
		}
		return false;
	}

	internal bool ExecutionOrderChanged(ICFCElement leftElement, ICFCElement rightElement)
	{
		return _cfcDiffComparer.OnlyExecutionOrderChanged(leftElement, rightElement, _bIgnoreWhitespace, _bIgnoreComments, false);
	}

	public void Calculate()
	{
		//IL_0300: Unknown result type (might be due to invalid IL or missing references)
		//IL_03a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_033b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0341: Invalid comparison between Unknown and I4
		//IL_038a: Unknown result type (might be due to invalid IL or missing references)
		//IL_08dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_08e3: Invalid comparison between Unknown and I4
		//IL_08fc: Unknown result type (might be due to invalid IL or missing references)
		//IL_0902: Invalid comparison between Unknown and I4
		//IL_096f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0974: Unknown result type (might be due to invalid IL or missing references)
		//IL_0976: Unknown result type (might be due to invalid IL or missing references)
		//IL_0979: Unknown result type (might be due to invalid IL or missing references)
		//IL_098f: Expected I4, but got Unknown
		if (_diffItems != null && _acceptStates != null)
		{
			return;
		}
		bool flag = IsPageOriented(_implObjLeft) && IsPageOriented(_implObjRight);
		_dictIndexToPage = new LDictionary<int, long>();
		ReadOnlyCollection<ICFCItem> readOnlyCollection = null;
		ReadOnlyCollection<ICFCItem> readOnlyCollection2 = null;
		IDiffEngine3 val = APEnvironment.CreateDiffEngine();
		_cfcDiffComparer = APEnvironment.CreateCFCItemComparer();
		_cfcDiffComparer.Initialize(_implObjLeft, _implObjRight);
		_diffItems = new LList<IDiffItem>();
		if (val == null || _cfcDiffComparer == null)
		{
			return;
		}
		if (!flag)
		{
			foreach (Guid eXECUTIONORDER_ELEMENT_GUID in Common.EXECUTIONORDER_ELEMENT_GUIDS)
			{
				readOnlyCollection = SeparateItems(_implObjLeft, eXECUTIONORDER_ELEMENT_GUID);
				readOnlyCollection2 = SeparateItems(_implObjRight, eXECUTIONORDER_ELEMENT_GUID);
				_diffItems.AddRange(((IDiffEngine)val).Compare((IList)readOnlyCollection, (IList)readOnlyCollection2, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges));
			}
		}
		else
		{
			ICFCPage[] array = ((IEnumerable)_implObjLeft.Items).OfType<ICFCPage>().ToArray();
			ICFCPage[] array2 = ((IEnumerable)_implObjRight.Items).OfType<ICFCPage>().ToArray();
			int num = Math.Max(array.Count(), array2.Count());
			_diffItems.AddRange(((IDiffEngine)val).Compare((IList)array, (IList)array2, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges));
			for (int i = 0; i < num; i++)
			{
				foreach (Guid eXECUTIONORDER_ELEMENT_GUID2 in Common.EXECUTIONORDER_ELEMENT_GUIDS)
				{
					if (i < array.Count())
					{
						readOnlyCollection = SeparateItems(_implObjLeft, array[i], eXECUTIONORDER_ELEMENT_GUID2);
					}
					if (i < array2.Count())
					{
						readOnlyCollection2 = SeparateItems(_implObjRight, array2[i], eXECUTIONORDER_ELEMENT_GUID2);
					}
					if (readOnlyCollection == null)
					{
						readOnlyCollection = new List<ICFCItem>().AsReadOnly();
					}
					if (readOnlyCollection2 == null)
					{
						readOnlyCollection2 = new List<ICFCItem>().AsReadOnly();
					}
					IDiffItem[] array3 = ((IDiffEngine)val).Compare((IList)readOnlyCollection, (IList)readOnlyCollection2, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
					_diffItems.AddRange(array3);
					IDiffItem[] array4 = array3;
					foreach (IDiffItem item in array4)
					{
						if (i < array.Length)
						{
							_dictIndexToPage[_diffItems.IndexOf(item)] = ((ICFCItem)array[i]).Id;
						}
					}
					readOnlyCollection = (readOnlyCollection2 = null);
				}
			}
		}
		_ = _diffItems.Count;
		LDictionary<IDiffItem, long> lDictionary = new LDictionary<IDiffItem, long>();
		foreach (IDiffItem item3 in _diffItems.Where((IDiffItem diff) => diff.LeftItem != null && diff.LeftItem is ICFCPage && diff.RightItem != null && diff.RightItem is ICFCPage))
		{
			bool flag2 = false;
			object leftItem = item3.LeftItem;
			ICFCPage val2 = (ICFCPage)((leftItem is ICFCPage) ? leftItem : null);
			object rightItem = item3.RightItem;
			ICFCPage val3 = (ICFCPage)((rightItem is ICFCPage) ? rightItem : null);
			if ((int)item3.DiffState == 0)
			{
				IDiffItem val4 = val.CompareObject((object)val2.Description, (object)val3.Description, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
				flag2 = (int)val4.DiffState > 0;
				lDictionary[val4] = ((ICFCItem)val2).Id;
				IDiffItem val5 = val.CompareObject((object)val2.Name, (object)val3.Name, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
				if (!flag2 && (int)val5.DiffState != 0)
				{
					flag2 = true;
				}
				lDictionary[val5] = ((ICFCItem)val2).Id;
			}
			if ((int)item3.DiffState == 0)
			{
				IEnumerable<ICFCElement> pageElements = Common.GetPageElements(_implObjLeft, val2);
				IEnumerable<ICFCElement> pageElements2 = Common.GetPageElements(_implObjRight, val3);
				if (((IDiffEngine)val).Compare((IList)pageElements.ToList(), (IList)pageElements2.ToList(), (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges).Any((IDiffItem p) => (int)p.DiffState > 0) && !flag2)
				{
					flag2 = true;
				}
			}
			if (flag2)
			{
				((ICFCModification)((val2 is ICFCModification) ? val2 : null)).Changed = true;
			}
		}
		if (lDictionary.Count > 0)
		{
			_diffItems.AddRange(lDictionary.Select((KeyValuePair<IDiffItem, long> p) => p.Key));
			foreach (KeyValuePair<IDiffItem, long> item4 in lDictionary)
			{
				_diffItems.Add(item4.Key);
				_dictIndexToPage[_diffItems.IndexOf(item4.Key)] = item4.Value;
			}
		}
		LList<ICFCElement> lList = new LList<ICFCElement>();
		LList<ICFCElement> lList2 = new LList<ICFCElement>();
		if (!flag)
		{
			foreach (ICFCElement item5 in from p in ((IEnumerable)_implObjLeft.Items).OfType<ICFCElement>()
				where !_diffItems.Any(delegate(IDiffItem t)
				{
					if (t.LeftItem is ICFCElement)
					{
						object leftItem5 = t.LeftItem;
						return ((leftItem5 is ICFCElement) ? leftItem5 : null) == p;
					}
					return false;
				}) && p is ICFCItem4 && !((ICFCItem4)p).HasExecutionOrder && p != null
				select p)
			{
				lList.Add(item5);
			}
			foreach (ICFCElement item6 in from p in ((IEnumerable)_implObjRight.Items).OfType<ICFCElement>()
				where !_diffItems.Any((IDiffItem t) => t.RightItem is ICFCElement && t.RightItem == p) && p is ICFCItem4 && !((ICFCItem4)p).HasExecutionOrder && p != null
				select p)
			{
				lList2.Add(item6);
			}
			_diffItems.AddRange(((IDiffEngine)val).Compare((IList)lList, (IList)lList2, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges));
		}
		else
		{
			ICFCPage[] array5 = ((IEnumerable)_implObjLeft.Items).OfType<ICFCPage>().ToArray();
			ICFCPage[] array6 = ((IEnumerable)_implObjRight.Items).OfType<ICFCPage>().ToArray();
			int num2 = Math.Min(array5.Count(), array6.Count());
			for (int k = 0; k < num2; k++)
			{
				foreach (ICFCElement item7 in from p in Common.GetPageElements(_implObjLeft, array5[k])
					where !_diffItems.Any(delegate(IDiffItem t)
					{
						if (t.LeftItem is ICFCElement)
						{
							object leftItem4 = t.LeftItem;
							return ((leftItem4 is ICFCElement) ? leftItem4 : null) == p;
						}
						return false;
					}) && p is ICFCItem4 && !((ICFCItem4)p).HasExecutionOrder && p != null
					select p)
				{
					lList.Add(item7);
				}
				foreach (ICFCElement item8 in from p in Common.GetPageElements(_implObjRight, array6[k])
					where !_diffItems.Any((IDiffItem t) => t.RightItem is ICFCElement && t.RightItem == p) && p is ICFCItem4 && !((ICFCItem4)p).HasExecutionOrder && p != null
					select p)
				{
					lList2.Add(item8);
				}
				IDiffItem[] array7 = ((IDiffEngine)val).Compare((IList)lList, (IList)lList2, (IDiffComparer)(object)_cfcDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
				_diffItems.AddRange(array7);
				IDiffItem[] array4 = array7;
				foreach (IDiffItem item2 in array4)
				{
					if (k < array5.Length)
					{
						_dictIndexToPage[_diffItems.IndexOf(item2)] = ((ICFCItem)array5[k]).Id;
					}
				}
			}
		}
		if (!_bIgnoreWhitespace)
		{
			IEnumerable<IDiffItem> enumerable = _diffItems.Where((IDiffItem p) => (int)p.DiffState == 0);
			LDictionary<IDiffItem, IDiffItem> lDictionary2 = new LDictionary<IDiffItem, IDiffItem>();
			foreach (IDiffItem item9 in enumerable)
			{
				object leftItem2 = item9.LeftItem;
				object obj = ((leftItem2 is ICFCItem) ? leftItem2 : null);
				object rightItem2 = item9.RightItem;
				ICFCItem val6 = (ICFCItem)((rightItem2 is ICFCItem) ? rightItem2 : null);
				Debug.Assert(obj != null);
				Debug.Assert(val6 != null);
				if (((ICFCItem)obj).Bounds != val6.Bounds)
				{
					lDictionary2[item9] = (IDiffItem)(object)((IDiffEngine2)val).CreateDiffItem(item9.LeftItem, item9.RightItem, (DiffState)4);
				}
			}
			foreach (KeyValuePair<IDiffItem, IDiffItem> item10 in lDictionary2)
			{
				int num3 = -1;
				num3 = _diffItems.IndexOf(item10.Key);
				if (num3 > -1)
				{
					_diffItems.RemoveAt(num3);
					if (num3 > _diffItems.Count)
					{
						num3 = _diffItems.Count;
					}
					_diffItems.Insert(num3, item10.Value);
				}
			}
		}
		foreach (IDiffItem item11 in _diffItems.Where((IDiffItem p) => (int)p.DiffState == 1 || (int)p.DiffState == 2))
		{
			if ((int)item11.DiffState == 2)
			{
				object rightItem3 = item11.RightItem;
				CreateShadowItem((ICFCItem)((rightItem3 is ICFCItem) ? rightItem3 : null), bLeft: true);
			}
			else if ((int)item11.DiffState == 1)
			{
				object leftItem3 = item11.LeftItem;
				CreateShadowItem((ICFCItem)((leftItem3 is ICFCItem) ? leftItem3 : null), bLeft: false);
			}
		}
		_acceptStates = (AcceptState[])(object)new AcceptState[_diffItems.Count];
		_nAdditionsCount = 0;
		_nDeletionsCount = 0;
		_nChangesCount = 0;
		foreach (IDiffItem diffItem in _diffItems)
		{
			DiffState diffState = diffItem.DiffState;
			switch (diffState - 1)
			{
			case 0:
				_nAdditionsCount++;
				break;
			case 3:
				_nChangesCount++;
				break;
			case 1:
				_nDeletionsCount++;
				break;
			}
		}
	}

	public bool IsPageFullyAccepted(int nVirtualElement, AcceptState acceptState, out long nPageId)
	{
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_007c: Invalid comparison between I4 and Unknown
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		bool result = true;
		nPageId = _dictIndexToPage[nVirtualElement];
		foreach (int item in from p in _dictIndexToPage
			where p.Value == _dictIndexToPage[nVirtualElement]
			select p.Key)
		{
			if ((int)_acceptStates[item] != (int)acceptState && (int)_diffItems[item].DiffState != 0)
			{
				result = false;
				break;
			}
		}
		return result;
	}

	private void CompareInputs(IDiffEngine3 diffEngine, IDiffComparer comparer, IDiffItem diffItem, bool bPageOriented)
	{
		object leftItem = diffItem.LeftItem;
		ICFCElement val = (ICFCElement)((leftItem is ICFCElement) ? leftItem : null);
		object rightItem = diffItem.RightItem;
		ICFCElement val2 = (ICFCElement)((rightItem is ICFCElement) ? rightItem : null);
		long value = -1L;
		if (bPageOriented)
		{
			value = _dictIndexToPage[_diffItems.IndexOf(diffItem)];
		}
		if (val != null && val.Inputs.Count > 0)
		{
			for (int i = 0; i < val.Inputs.Count; i++)
			{
				ICFCItem4 val3 = ((val == null) ? null : Common.GetConnectedInputItem(_implObjLeft, val, i));
				ICFCItem4 val4 = ((val2 == null) ? null : Common.GetConnectedInputItem(_implObjRight, val2, i));
				if (val3 != null)
				{
					if (val3.HasExecutionOrder)
					{
						continue;
					}
					if (val2 != null && val4 != null)
					{
						IDiffItem di = diffEngine.CompareObject((object)val3, (object)val4, comparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
						if (!_diffItems.Any((IDiffItem p) => p.LeftItem == di.LeftItem))
						{
							_diffItems.Add(di);
							if (val3 is ICFCElement2 && bPageOriented)
							{
								_dictIndexToPage[_diffItems.IndexOf(di)] = value;
							}
							CompareInputs(diffEngine, comparer, di, bPageOriented);
						}
					}
					else
					{
						IDiffItem item = (IDiffItem)(object)((IDiffEngine2)diffEngine).CreateDiffItem((object)val3, (object)null, (DiffState)1);
						_diffItems.Add(item);
						if (val3 is ICFCElement2 && bPageOriented)
						{
							_dictIndexToPage[_diffItems.IndexOf(item)] = value;
						}
						CreateShadowItem((ICFCItem)(object)val3, bLeft: false);
					}
				}
				else if (val4 != null && !val4.HasExecutionOrder)
				{
					IDiffItem item2 = (IDiffItem)(object)((IDiffEngine2)diffEngine).CreateDiffItem((object)null, (object)val4, (DiffState)2);
					_diffItems.Add(item2);
					if (val is ICFCElement2 && bPageOriented)
					{
						_dictIndexToPage[_diffItems.IndexOf(item2)] = value;
					}
					CreateShadowItem((ICFCItem)(object)val4, bLeft: true);
				}
			}
		}
		else
		{
			if (val2 == null || val2.Inputs.Count <= 0)
			{
				return;
			}
			for (int j = 0; j < val2.Inputs.Count; j++)
			{
				ICFCItem4 obj = ((val == null) ? null : Common.GetConnectedInputItem(_implObjLeft, val, j));
				ICFCItem4 val5 = ((val2 == null) ? null : Common.GetConnectedInputItem(_implObjRight, val2, j));
				if (obj == null && val5 != null && !val5.HasExecutionOrder)
				{
					IDiffItem item3 = (IDiffItem)(object)((IDiffEngine2)diffEngine).CreateDiffItem((object)null, (object)val5, (DiffState)2);
					_diffItems.Add(item3);
					if (val5 is ICFCElement2 && bPageOriented)
					{
						_dictIndexToPage[_diffItems.IndexOf(item3)] = value;
					}
					CreateShadowItem((ICFCItem)(object)val5, bLeft: true);
				}
			}
		}
	}

	private void CreateShadowItem(ICFCItem itemToClone, bool bLeft)
	{
		if (_bOpposeChanges)
		{
			object obj = ((ICloneable)itemToClone).Clone();
			ICFCItem item = (ICFCItem)((obj is ICFCItem) ? obj : null);
			OnShadowItemCreated(new ShadowItemEventArgs(item, bLeft));
		}
	}

	internal int GetLeftDiffIndex(long id)
	{
		if (_dictIdToIndexLeft.TryGetValue(id, out var value))
		{
			return value;
		}
		return -1;
	}

	internal void ReplaceLeftDiffId(long oldId, long newId, int index)
	{
		if (index > -1)
		{
			_dictIdToIndexLeft.ChangeKey(oldId, newId);
		}
	}

	internal void RemoveLeftDiffId(long id)
	{
		_dictIdToIndexLeft.Remove(id);
	}

	internal void AddLeftDiffId(long id)
	{
		int num = _dictIdToIndexLeft.Values.Max();
		_dictIdToIndexLeft.Add(id, num + 1);
	}

	internal int GetRightDiffIndex(long id)
	{
		if (_dictIdToIndexRight.TryGetValue(id, out var value))
		{
			return value;
		}
		return -1;
	}

	private ReadOnlyCollection<ICFCItem> SeparateItems(ICFCImplementationObject implObj, Guid searchGuid)
	{
		LList<ICFCItem> lList = new LList<ICFCItem>();
		foreach (ICFCItem4 item in from ICFCItem4 p in (IEnumerable)implObj.Items
			orderby implObj.GetExecutionOrder((ICFCItem)(object)p)
			select p)
		{
			ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((item is ICFCModification) ? item : null));
			if (TypeGuidAttribute.FromObject((object)item).Guid == searchGuid)
			{
				lList.Add((ICFCItem)(object)item);
			}
		}
		return lList.AsReadOnly();
	}

	private ReadOnlyCollection<ICFCItem> SeparateItems(ICFCImplementationObject implObj, ICFCPage page, Guid searchGuid)
	{
		LList<ICFCItem> lList = new LList<ICFCItem>();
		lList.Add((ICFCItem)(object)page);
		foreach (ICFCItem4 item in Common.GetPageElements(implObj, page, searchGuid).Cast<ICFCItem4>())
		{
			ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((item is ICFCModification) ? item : null));
			lList.Add((ICFCItem)(object)item);
		}
		return lList.AsReadOnly();
	}

	internal int GetVirtualItemCount()
	{
		Calculate();
		return _diffItems.Count;
	}

	internal void ReplaceImplementationObject(ICFCImplementationObject impl, bool bLeft)
	{
		if (bLeft)
		{
			_implObjLeft = impl;
		}
		else
		{
			_implObjRight = impl;
		}
	}

	internal ICFCImplementationObject GetVirtualLeftCFCImplementationObject()
	{
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		//IL_008c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ee: Unknown result type (might be due to invalid IL or missing references)
		//IL_011f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0181: Unknown result type (might be due to invalid IL or missing references)
		Calculate();
		object obj = ((ICloneable)_implObjLeft).Clone();
		ICFCImplementationObject val = (ICFCImplementationObject)((obj is ICFCImplementationObject) ? obj : null);
		((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_implObjLeft).OwnerObject;
		for (int i = 0; i < val.Items.Count; i++)
		{
			if (_implObjLeft.Items[i] is ICFCModification && ((ICFCModification)_implObjLeft.Items[i]).IsModified)
			{
				ICFCItem obj2 = val.Items[i];
				((ICFCModification)((obj2 is ICFCModification) ? obj2 : null)).Added = ((ICFCModification)_implObjLeft.Items[i]).Added;
				ICFCItem obj3 = val.Items[i];
				((ICFCModification)((obj3 is ICFCModification) ? obj3 : null)).Accepted = ((ICFCModification)_implObjLeft.Items[i]).Accepted;
				ICFCItem obj4 = val.Items[i];
				((ICFCModification)((obj4 is ICFCModification) ? obj4 : null)).Changed = ((ICFCModification)_implObjLeft.Items[i]).Changed;
				ICFCItem obj5 = val.Items[i];
				((ICFCModification)((obj5 is ICFCModification) ? obj5 : null)).Deleted = ((ICFCModification)_implObjLeft.Items[i]).Deleted;
				ICFCItem obj6 = val.Items[i];
				((ICFCModification)((obj6 is ICFCModification) ? obj6 : null)).DeletedAfter = ((ICFCModification)_implObjLeft.Items[i]).DeletedAfter;
				ICFCItem obj7 = val.Items[i];
				((ICFCModification)((obj7 is ICFCModification) ? obj7 : null)).DeletedBefore = ((ICFCModification)_implObjLeft.Items[i]).DeletedBefore;
			}
		}
		for (int j = 0; j < _diffItems.Count; j++)
		{
			ICFCItem virtualLeftItem = GetVirtualLeftItem(j);
			if (virtualLeftItem != null && !_dictIdToIndexLeft.ContainsKey(virtualLeftItem.Id))
			{
				_dictIdToIndexLeft.Add(virtualLeftItem.Id, j);
			}
		}
		return val;
	}

	internal ICFCImplementationObject GetVirtualRightCFCImplementationObject()
	{
		Calculate();
		ICFCImplementationObject implObjRight = _implObjRight;
		for (int i = 0; i < _diffItems.Count; i++)
		{
			ICFCItem virtualRightItem = GetVirtualRightItem(i);
			if (virtualRightItem != null && virtualRightItem != null && !_dictIdToIndexRight.ContainsKey(virtualRightItem.Id))
			{
				_dictIdToIndexRight.Add(virtualRightItem.Id, i);
			}
		}
		return implObjRight;
	}

	internal IDiffItem GetDiffItem(int nIndex)
	{
		return _diffItems[nIndex];
	}

	internal IDiffItem GetDiffItem(ICFCItem item)
	{
		if (_diffItems.Any((IDiffItem p) => p.LeftItem == item))
		{
			return _diffItems.FirstOrDefault((IDiffItem p) => p.LeftItem == item);
		}
		if (_diffItems.Any((IDiffItem p) => p.RightItem == item))
		{
			return _diffItems.FirstOrDefault((IDiffItem p) => p.RightItem == item);
		}
		return null;
	}

	internal ICFCItem GetVirtualRightItem(int nIndex)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected I4, but got Unknown
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Expected O, but got Unknown
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0070: Expected O, but got Unknown
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		//IL_0096: Invalid comparison between Unknown and I4
		//IL_0108: Unknown result type (might be due to invalid IL or missing references)
		//IL_010e: Expected O, but got Unknown
		//IL_00d0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d6: Expected O, but got Unknown
		Calculate();
		IDiffItem val = _diffItems[nIndex];
		object rightItem = val.RightItem;
		ModificationsClearerVisitor.ClearModification((ICFCModification)((rightItem is ICFCModification) ? rightItem : null));
		DiffState diffState = val.DiffState;
		switch ((int)diffState)
		{
		case 1:
			return null;
		case 2:
			if (val.RightItem != null)
			{
				object rightItem3 = val.RightItem;
				((ICFCModification)((rightItem3 is ICFCModification) ? rightItem3 : null)).Deleted = true;
				return (ICFCItem)val.RightItem;
			}
			return null;
		case 0:
			if (val.RightItem == null)
			{
				return null;
			}
			return (ICFCItem)val.RightItem;
		case 4:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					if (val.LeftItem != null)
					{
						object leftItem = val.LeftItem;
						((ICFCModification)((leftItem is ICFCModification) ? leftItem : null)).Accepted = true;
					}
					if (val.RightItem != null)
					{
						object rightItem2 = val.RightItem;
						((ICFCModification)((rightItem2 is ICFCModification) ? rightItem2 : null)).Accepted = true;
						return (ICFCItem)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.LeftItem != null)
			{
				object leftItem2 = val.LeftItem;
				new ModificationsClearerVisitor((ICFCItem)((leftItem2 is ICFCItem) ? leftItem2 : null));
				object leftItem3 = val.LeftItem;
				((ICFCModification)((leftItem3 is ICFCModification) ? leftItem3 : null)).Changed = true;
				return (ICFCItem)val.LeftItem;
			}
			return null;
		}
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}

	internal ICFCItem GetVirtualLeftItem(int nIndex)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Expected I4, but got Unknown
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0142: Unknown result type (might be due to invalid IL or missing references)
		//IL_0143: Unknown result type (might be due to invalid IL or missing references)
		//IL_007c: Unknown result type (might be due to invalid IL or missing references)
		//IL_007d: Unknown result type (might be due to invalid IL or missing references)
		//IL_01aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b0: Expected O, but got Unknown
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Expected O, but got Unknown
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Invalid comparison between Unknown and I4
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_0148: Invalid comparison between Unknown and I4
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Invalid comparison between Unknown and I4
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0156: Expected O, but got Unknown
		//IL_0126: Unknown result type (might be due to invalid IL or missing references)
		//IL_012c: Expected O, but got Unknown
		//IL_00ee: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f4: Expected O, but got Unknown
		Calculate();
		IDiffItem val = _diffItems[nIndex];
		DiffState diffState = val.DiffState;
		switch ((int)diffState)
		{
		case 1:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			object leftItem5 = val.LeftItem;
			((ICFCModification)((leftItem5 is ICFCModification) ? leftItem5 : null)).Added = true;
			return (ICFCItem)val.LeftItem;
		}
		case 4:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					if (val.LeftItem != null)
					{
						object leftItem3 = val.LeftItem;
						((ICFCModification)((leftItem3 is ICFCModification) ? leftItem3 : null)).Accepted = true;
					}
					if (val.RightItem != null)
					{
						if (val.RightItem is ICFCItem)
						{
							object rightItem2 = val.RightItem;
							new ModificationsClearerVisitor((ICFCItem)((rightItem2 is ICFCItem) ? rightItem2 : null));
							object leftItem4 = val.LeftItem;
							new ModificationsClearerVisitor((ICFCItem)((leftItem4 is ICFCItem) ? leftItem4 : null));
						}
						object rightItem3 = val.RightItem;
						((ICFCModification)((rightItem3 is ICFCModification) ? rightItem3 : null)).Accepted = true;
						return (ICFCItem)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.RightItem != null)
			{
				object rightItem4 = val.RightItem;
				new ModificationsClearerVisitor((ICFCItem)((rightItem4 is ICFCItem) ? rightItem4 : null));
				object rightItem5 = val.RightItem;
				((ICFCModification)((rightItem5 is ICFCModification) ? rightItem5 : null)).Changed = true;
				return (ICFCItem)val.RightItem;
			}
			return null;
		}
		case 2:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					return (ICFCItem)val.RightItem;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			return null;
		}
		case 0:
		{
			object leftElement = (object)/*isinst with value type is only supported in some contexts*/;
			object rightItem = val.RightItem;
			if (ExecutionOrderChanged((ICFCElement)leftElement, (ICFCElement)((rightItem is ICFCElement) ? rightItem : null)))
			{
				object leftItem = val.LeftItem;
				new ModificationsClearerVisitor((ICFCItem)((leftItem is ICFCItem) ? leftItem : null));
				object leftItem2 = val.LeftItem;
				((ICFCModification)((leftItem2 is ICFCModification) ? leftItem2 : null)).Changed = true;
			}
			return (ICFCItem)val.LeftItem;
		}
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}
}
