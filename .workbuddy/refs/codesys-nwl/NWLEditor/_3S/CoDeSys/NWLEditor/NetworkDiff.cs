#define DEBUG
using System;
using System.Collections;
using System.Collections.ObjectModel;
using System.Diagnostics;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.NWLEditor;

public class NetworkDiff
{
	private INetwork _inwLeft;

	private INetwork _inwRight;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bOpposeChanges;

	private IDiffItem[] _diffItems;

	private AcceptState[] _acceptStates;

	private INWLDiffComparer _nwlDiffComparer;

	internal NetworkDiff(INetwork inwLeft, INetwork inwRight, bool bIgnoreWhitespace, bool bIgnoreComments, bool bOpposeChanges)
	{
		if (inwLeft == null)
		{
			throw new ArgumentNullException("inwLeft");
		}
		if (inwRight == null)
		{
			throw new ArgumentNullException("inwRight");
		}
		_inwLeft = inwLeft;
		_inwRight = inwRight;
		_bIgnoreWhitespace = bIgnoreWhitespace;
		_bIgnoreComments = bIgnoreComments;
		_bOpposeChanges = bOpposeChanges;
		_nwlDiffComparer = APEnvironment.CreateNWLItemsComparer();
	}

	internal DiffState GetDiffState(int nElement)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		return _diffItems[nElement].DiffState;
	}

	internal AcceptState GetAcceptState(int nElement)
	{
		return _acceptStates[nElement];
	}

	internal void SetAcceptState(int nElement, AcceptState acceptState)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Expected I4, but got Unknown
		_acceptStates[nElement] = (AcceptState)(int)acceptState;
	}

	internal void Calculate()
	{
		if (_diffItems == null || _acceptStates == null)
		{
			ReadOnlyCollection<INWLItem> readOnlyCollection = SeparateNWLItems(_inwLeft);
			ReadOnlyCollection<INWLItem> readOnlyCollection2 = SeparateNWLItems(_inwRight);
			IDiffEngine val = APEnvironment.CreateDiffEngine();
			if (_nwlDiffComparer != null)
			{
				_nwlDiffComparer.Initialize((DiffComparerParams)1);
				_diffItems = val.Compare((IList)readOnlyCollection, (IList)readOnlyCollection2, (IDiffComparer)(object)_nwlDiffComparer, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
				_acceptStates = (AcceptState[])(object)new AcceptState[_diffItems.Length];
			}
		}
	}

	private bool Equals(object leftItem, object rightItem, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		if (_nwlDiffComparer != null)
		{
			return ((IDiffComparer)_nwlDiffComparer).Equals(leftItem, rightItem, _bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties);
		}
		return false;
	}

	private ReadOnlyCollection<INWLItem> SeparateNWLItems(INetwork inw)
	{
		return new ItemSeparator(inw).List.AsReadOnly();
	}

	internal int GetVirtualItemsCount()
	{
		Calculate();
		return _diffItems.Length;
	}

	internal void ShowChangesLeftNetwork(INetwork inwLeft, int iNetworkNum)
	{
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0080: Invalid comparison between Unknown and I4
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Invalid comparison between Unknown and I4
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0050: Invalid comparison between Unknown and I4
		for (int i = 0; i < _diffItems.Length; i++)
		{
			IDiffItem val = _diffItems[i];
			if (val.LeftItem != null)
			{
				object leftItem = val.LeftItem;
				INWLItem val2 = (INWLItem)((leftItem is INWLItem) ? leftItem : null);
				Debug.Assert(val2 != null);
				INWLItem itemById = inwLeft.GetItemById(val2.Id);
				if (itemById == null)
				{
					continue;
				}
				DiffState diffState = val.DiffState;
				if ((int)diffState != 1)
				{
					if ((int)diffState == 4)
					{
						((IModification)((itemById is IModification) ? itemById : null)).Changed = true;
					}
				}
				else
				{
					((IModification)((itemById is IModification) ? itemById : null)).Added = true;
				}
			}
			else
			{
				if ((int)val.DiffState != 2)
				{
					continue;
				}
				INWLItem val3 = null;
				INWLItem val4 = null;
				int num = -1;
				INWLItem val5 = null;
				if (val.RightItem == null)
				{
					continue;
				}
				object rightItem = val.RightItem;
				INWLItem val6 = (INWLItem)((rightItem is INWLItem) ? rightItem : null);
				Debug.Assert(val6 != null);
				INWLItem val7 = val6;
				bool flag = true;
				INWLItem rightItem2 = null;
				while (true)
				{
					INWLItem itemById2 = _inwRight.GetItemById(val7.Id);
					if (itemById2 == null)
					{
						break;
					}
					INWLElementExplorer obj = APEnvironment.CreateElementExplorer();
					obj.Find(itemById2.Id, _inwRight);
					val3 = obj.Parent;
					num = obj.IndexInParent;
					if (val3 == null)
					{
						break;
					}
					if (flag)
					{
						rightItem2 = val3;
						flag = false;
					}
					val4 = inwLeft.GetItemById(val3.Id);
					if (val4 != null && Equals(val4, val3, _bIgnoreWhitespace, _bIgnoreComments, bIgnoreProperties: false))
					{
						break;
					}
					val7 = val3;
				}
				if (val4 == null)
				{
					object rightItem3 = val.RightItem;
					val6 = (INWLItem)((rightItem3 is INWLItem) ? rightItem3 : null);
					val7 = val6;
					if (val7 is IBoxTreeAssign)
					{
						IBoxTree rValue = ((IBoxTreeAssign)((val6 is IBoxTreeAssign) ? val6 : null)).RValue;
						val5 = inwLeft.GetItemById(((INWLItem)rValue).Id);
						if (val5 is IBoxTreeDemux && ((IBoxTreeDemux)((val5 is IBoxTreeDemux) ? val5 : null)).Input == null)
						{
							val5 = null;
						}
						else if (val5 != null && !Equals(val5, rValue, _bIgnoreWhitespace, _bIgnoreComments, bIgnoreProperties: false))
						{
						}
					}
					else if (val7 is IBoxTreeDemux)
					{
						IBoxTreeDemux val8 = (IBoxTreeDemux)(object)((val7 is IBoxTreeDemux) ? val7 : null);
						if (val8.Input != null)
						{
							IBoxTree input = val8.Input;
							val5 = inwLeft.GetItemById(((INWLItem)input).Id);
							if (val5 != null)
							{
								Equals(val5, input, _bIgnoreWhitespace, _bIgnoreComments, bIgnoreProperties: false);
							}
						}
					}
				}
				if (val4 != null)
				{
					if (num <= -1)
					{
						continue;
					}
					if (val4 is IBoxTreeBox)
					{
						IBoxTreeBox val9 = (IBoxTreeBox)(object)((val4 is IBoxTreeBox) ? val4 : null);
						if (val9.InputItemList.Length > num)
						{
							IBoxTree obj2 = val9.InputItemList[num];
							((IModification)((obj2 is IModification) ? obj2 : null)).DeletedAfter = true;
						}
					}
					else
					{
						if (!(val4 is IBoxTreeAssign))
						{
							continue;
						}
						IBoxTreeAssign val10 = (IBoxTreeAssign)(object)((val4 is IBoxTreeAssign) ? val4 : null);
						if (Equals(val4, rightItem2, _bIgnoreWhitespace, _bIgnoreComments, bIgnoreProperties: false))
						{
							if (val.RightItem is IOperand && val10.Outputs.List.Length >= num)
							{
								if (num == 0)
								{
									IOperand obj3 = val10.Outputs.List[0];
									((IModification)((obj3 is IModification) ? obj3 : null)).DeletedBefore = true;
								}
								else if (Equals(val10.Outputs.List[num - 1], ((IBoxTreeAssign)((val3 is IBoxTreeAssign) ? val3 : null)).Outputs.List[num - 1], _bIgnoreWhitespace, _bIgnoreComments, bIgnoreProperties: false))
								{
									IOperand obj4 = val10.Outputs.List[num - 1];
									((IModification)((obj4 is IModification) ? obj4 : null)).DeletedAfter = true;
								}
							}
							if (val.RightItem is IBoxTreeBox)
							{
								((IModification)((val10 is IModification) ? val10 : null)).DeletedBefore = true;
							}
						}
						else if (val.RightItem is IBoxTreeBox)
						{
							((IModification)((val10 is IModification) ? val10 : null)).DeletedBefore = true;
						}
					}
				}
				else if (val5 != null)
				{
					((IModification)((val5 is IModification) ? val5 : null)).DeletedAfter = true;
				}
				else if (_inwLeft.NetworkItemCount == 0)
				{
					INetwork inwLeft2 = _inwLeft;
					((IModification)((inwLeft2 is IModification) ? inwLeft2 : null)).DeletedAfter = true;
				}
			}
		}
	}

	internal void ShowChangesRightNetwork(INetwork inw)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0050: Invalid comparison between Unknown and I4
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Invalid comparison between Unknown and I4
		for (int i = 0; i < _diffItems.Length; i++)
		{
			IDiffItem val = _diffItems[i];
			if (val.RightItem == null)
			{
				continue;
			}
			object rightItem = val.RightItem;
			INWLItem val2 = (INWLItem)((rightItem is INWLItem) ? rightItem : null);
			Debug.Assert(val2 != null);
			INWLItem itemById = inw.GetItemById(val2.Id);
			if (itemById == null)
			{
				continue;
			}
			ModificationsClearer.ClearModification((IModification)(object)((itemById is IModification) ? itemById : null));
			DiffState diffState = val.DiffState;
			if ((int)diffState != 1)
			{
				if ((int)diffState == 2)
				{
					((IModification)((itemById is IModification) ? itemById : null)).Deleted = true;
				}
			}
			else
			{
				((IModification)((itemById is IModification) ? itemById : null)).Added = true;
			}
		}
	}
}
