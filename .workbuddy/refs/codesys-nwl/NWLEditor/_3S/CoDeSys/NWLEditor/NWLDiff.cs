#define DEBUG
using System;
using System.Collections;
using System.Collections.ObjectModel;
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLDiff
{
	private INWLImplementationObject _implObjLeft;

	private INWLImplementationObject _implObjRight;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bOpposeChanges;

	private IDiffItem[] _diffItems;

	private AcceptState[] _acceptStates;

	private int _nAdditionsCount;

	private int _nDeletionsCount;

	private int _nChangesCount;

	private bool _bRejectCompare;

	internal int AdditionsCount => _nAdditionsCount;

	internal int DeletionsCount => _nDeletionsCount;

	internal int ChangesCount
	{
		get
		{
			if (_bRejectCompare)
			{
				return 1;
			}
			return _nChangesCount;
		}
	}

	internal NWLDiff(INWLImplementationObject implObjLeft, INWLImplementationObject implObjRight, bool bIgnoreWhitespace, bool bIgnoreComments, bool bOpposeChanges)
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
	}

	internal DiffState GetDiffState(int nVirtualLine)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		return _diffItems[nVirtualLine].DiffState;
	}

	internal AcceptState GetAcceptState(int nVirtualLine)
	{
		return _acceptStates[nVirtualLine];
	}

	internal void SetAcceptState(int nVirtualLine, AcceptState acceptState)
	{
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Expected I4, but got Unknown
		IDiffItem val = _diffItems[nVirtualLine];
		if (val.LeftItem is INetwork)
		{
			object leftItem = val.LeftItem;
			new ModificationsClearer((INetwork)((leftItem is INetwork) ? leftItem : null));
		}
		_acceptStates[nVirtualLine] = (AcceptState)(int)acceptState;
	}

	internal void RejectCompare()
	{
		_bRejectCompare = true;
	}

	private void Calculate()
	{
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bc: Expected I4, but got Unknown
		if ((_diffItems != null && _acceptStates != null) || _bRejectCompare)
		{
			return;
		}
		ReadOnlyCollection<INetwork> readOnlyCollection = SeparateNetworks(_implObjLeft);
		ReadOnlyCollection<INetwork> readOnlyCollection2 = SeparateNetworks(_implObjRight);
		IDiffEngine val = APEnvironment.CreateDiffEngine();
		IDiffComparer val2 = (IDiffComparer)(object)APEnvironment.CreateNWLItemsComparer();
		_diffItems = val.Compare((IList)readOnlyCollection, (IList)readOnlyCollection2, val2, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
		_acceptStates = (AcceptState[])(object)new AcceptState[_diffItems.Length];
		_nAdditionsCount = 0;
		_nDeletionsCount = 0;
		_nChangesCount = 0;
		IDiffItem[] diffItems = _diffItems;
		for (int i = 0; i < diffItems.Length; i++)
		{
			DiffState diffState = diffItems[i].DiffState;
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

	private ReadOnlyCollection<INetwork> SeparateNetworks(INWLImplementationObject implObj)
	{
		LList<INetwork> lList = new LList<INetwork>();
		lList.AddRange(implObj.NetworkList);
		return lList.AsReadOnly();
	}

	internal int GetVirtualNetworkCount()
	{
		Calculate();
		return _diffItems.Length;
	}

	internal INWLImplementationObject GetVirtualLeftNWLImplementationObject()
	{
		//IL_0050: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Invalid comparison between Unknown and I4
		Calculate();
		INWLImplementationObject val = APEnvironment.CreateNWLImplementationObject();
		if (_implObjLeft != null)
		{
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_implObjLeft).OwnerObject;
		}
		for (int i = 0; i < _diffItems.Length; i++)
		{
			INetwork val2 = GetVirtualLeftNetwork(i);
			if (val2 == null)
			{
				val2 = APEnvironment.CreateNetwork();
			}
			if (_bOpposeChanges && (int)_diffItems[i].DiffState == 4 && (int)_acceptStates[i] == 0 && _diffItems[i].LeftItem != null && _diffItems[i].RightItem != null)
			{
				object leftItem = _diffItems[i].LeftItem;
				object inwLeft = ((leftItem is INetwork) ? leftItem : null);
				object rightItem = _diffItems[i].RightItem;
				NetworkDiff networkDiff = new NetworkDiff((INetwork)inwLeft, (INetwork)((rightItem is INetwork) ? rightItem : null), _bIgnoreWhitespace, _bIgnoreComments, _bOpposeChanges);
				networkDiff.Calculate();
				networkDiff.ShowChangesLeftNetwork(val2, i);
			}
			val.AppendNetwork(val2);
		}
		return val;
	}

	internal INWLImplementationObject GetVirtualRightNWLImplementationObject()
	{
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Invalid comparison between Unknown and I4
		Calculate();
		INWLImplementationObject val = APEnvironment.CreateNWLImplementationObject();
		if (_implObjRight != null)
		{
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_implObjRight).OwnerObject;
		}
		for (int i = 0; i < _diffItems.Length; i++)
		{
			INetwork val2 = GetVirtualRightNetwork(i);
			if (val2 == null)
			{
				val2 = APEnvironment.CreateNetwork();
			}
			if (_bOpposeChanges && (int)_diffItems[i].DiffState == 4 && (int)_acceptStates[i] == 0 && _diffItems[i].LeftItem != null && _diffItems[i].RightItem != null)
			{
				object leftItem = _diffItems[i].LeftItem;
				object inwLeft = ((leftItem is INetwork) ? leftItem : null);
				object rightItem = _diffItems[i].RightItem;
				NetworkDiff networkDiff = new NetworkDiff((INetwork)inwLeft, (INetwork)((rightItem is INetwork) ? rightItem : null), _bIgnoreWhitespace, _bIgnoreComments, _bOpposeChanges);
				networkDiff.Calculate();
				networkDiff.ShowChangesRightNetwork(val2);
			}
			val.AppendNetwork(val2);
		}
		return val;
	}

	internal INetwork GetVirtualLeftNetwork(int nIndex)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Expected I4, but got Unknown
		//IL_0165: Unknown result type (might be due to invalid IL or missing references)
		//IL_016b: Expected O, but got Unknown
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_013d: Unknown result type (might be due to invalid IL or missing references)
		//IL_013e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_0079: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Expected O, but got Unknown
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Invalid comparison between Unknown and I4
		//IL_0141: Unknown result type (might be due to invalid IL or missing references)
		//IL_0143: Invalid comparison between Unknown and I4
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0081: Invalid comparison between Unknown and I4
		//IL_014b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0151: Expected O, but got Unknown
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_0127: Expected O, but got Unknown
		//IL_00fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_0100: Expected O, but got Unknown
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
			object leftItem = val.LeftItem;
			((IModification)((leftItem is IModification) ? leftItem : null)).Added = true;
			return (INetwork)val.LeftItem;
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
						object leftItem2 = val.LeftItem;
						((IModification)((leftItem2 is IModification) ? leftItem2 : null)).Accepted = true;
					}
					if (val.RightItem != null)
					{
						if (val.RightItem is INetwork)
						{
							object rightItem = val.RightItem;
							new ModificationsClearer((INetwork)((rightItem is INetwork) ? rightItem : null));
						}
						if (val.LeftItem is Network)
						{
							object leftItem3 = val.LeftItem;
							new ModificationsClearer((INetwork)((leftItem3 is INetwork) ? leftItem3 : null));
						}
						object rightItem2 = val.RightItem;
						((IModification)((rightItem2 is IModification) ? rightItem2 : null)).Accepted = true;
						return (INetwork)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.LeftItem != null)
			{
				object leftItem4 = val.LeftItem;
				((IModification)((leftItem4 is IModification) ? leftItem4 : null)).Changed = true;
				return (INetwork)val.LeftItem;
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
					return (INetwork)val.RightItem;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			return null;
		}
		case 0:
			return (INetwork)val.LeftItem;
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}

	internal INetwork GetVirtualRightNetwork(int nIndex)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Expected I4, but got Unknown
		//IL_008c: Unknown result type (might be due to invalid IL or missing references)
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Expected O, but got Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Expected O, but got Unknown
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_0092: Invalid comparison between Unknown and I4
		//IL_0103: Unknown result type (might be due to invalid IL or missing references)
		//IL_0109: Expected O, but got Unknown
		//IL_00cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d2: Expected O, but got Unknown
		Calculate();
		IDiffItem val = _diffItems[nIndex];
		object rightItem = val.RightItem;
		ModificationsClearer.ClearModification((IModification)((rightItem is IModification) ? rightItem : null));
		DiffState diffState = val.DiffState;
		switch ((int)diffState)
		{
		case 1:
			return null;
		case 2:
			if (val.RightItem != null)
			{
				object rightItem4 = val.RightItem;
				((IModification)((rightItem4 is IModification) ? rightItem4 : null)).Deleted = true;
				return (INetwork)val.RightItem;
			}
			return null;
		case 0:
			if (val.RightItem == null)
			{
				return null;
			}
			return (INetwork)val.RightItem;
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
						((IModification)((leftItem is IModification) ? leftItem : null)).Accepted = true;
					}
					if (val.RightItem != null)
					{
						object rightItem2 = val.RightItem;
						((IModification)((rightItem2 is IModification) ? rightItem2 : null)).Accepted = true;
						return (INetwork)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.LeftItem == null && val.RightItem != null)
			{
				object rightItem3 = val.RightItem;
				((IModification)((rightItem3 is IModification) ? rightItem3 : null)).Deleted = true;
			}
			if (val.RightItem != null)
			{
				return (INetwork)val.RightItem;
			}
			return null;
		}
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}
}
