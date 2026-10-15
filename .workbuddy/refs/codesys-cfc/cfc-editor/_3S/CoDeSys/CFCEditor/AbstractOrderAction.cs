#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractOrderAction : AbstractAction
{
	private LList<SwapAction> _swapActions;

	private long _selectedPageId;

	protected long[] _itemIds;

	protected bool FirstRedo => _swapActions == null;

	public AbstractOrderAction(IHost host, long[] itemIds, long selectedPageId)
		: base(host)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (itemIds == null)
		{
			throw new ArgumentNullException("itemIds");
		}
		_itemIds = new long[itemIds.Length];
		Array.Copy(itemIds, _itemIds, itemIds.Length);
		_selectedPageId = selectedPageId;
	}

	public override object Undo()
	{
		UndoSwapping(GetModifiableImplementationObject().Items);
		return _itemIds;
	}

	protected bool CheckSwapping(ICFCImplementationObject implObj, int oldPosition, int newPosition)
	{
		if (_selectedPageId < 0)
		{
			return true;
		}
		ICFCItem obj = implObj.Items[oldPosition];
		ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
		ICFCItem obj2 = implObj.Items[newPosition];
		ICFCElement2 val2 = (ICFCElement2)(object)((obj2 is ICFCElement2) ? obj2 : null);
		if (val != null && val2 != null)
		{
			return val.OwningPageId == val2.OwningPageId;
		}
		return false;
	}

	protected void GetPositionRange(ICFCImplementationObject implObj, out int firstPosition, out int lastPosition)
	{
		if (_selectedPageId < 0)
		{
			firstPosition = 0;
			lastPosition = implObj.Items.Count - 1;
			return;
		}
		int num = -1;
		for (int i = 0; i < implObj.Items.Count; i++)
		{
			if (implObj.Items[i].Id == _selectedPageId)
			{
				num = i;
				break;
			}
		}
		Debug.Assert(num >= 0);
		firstPosition = num + 1;
		lastPosition = implObj.Items.Count - 1;
		for (int j = num + 1; j < implObj.Items.Count; j++)
		{
			if (implObj.Items[j] is ICFCPage)
			{
				lastPosition = j - 1;
				break;
			}
		}
	}

	protected void RecordSwapping(int nOldPosition, int nNewPosition)
	{
		if (_swapActions == null)
		{
			_swapActions = new LList<SwapAction>();
		}
		_swapActions.Add(new SwapAction(nOldPosition, nNewPosition));
	}

	protected void RedoSwapping(ICFCItemList list)
	{
		Debug.Assert(_swapActions != null);
		for (int i = 0; i < _swapActions.Count; i++)
		{
			_swapActions[i].Redo(list);
		}
	}

	protected void UndoSwapping(ICFCItemList list)
	{
		Debug.Assert(_swapActions != null);
		for (int num = _swapActions.Count - 1; num >= 0; num--)
		{
			_swapActions[num].Undo(list);
		}
	}
}
