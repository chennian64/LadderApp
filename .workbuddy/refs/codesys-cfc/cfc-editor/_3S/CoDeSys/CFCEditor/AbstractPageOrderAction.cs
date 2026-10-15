#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractPageOrderAction : AbstractAction
{
	private LList<SwapAction> _swapActions;

	protected long _pageId;

	protected bool FirstRedo => _swapActions == null;

	public AbstractPageOrderAction(IHost host, long pageId)
		: base(host)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		_pageId = pageId;
	}

	public override object Undo()
	{
		UndoSwapping(GetModifiableImplementationObject().Items);
		return new long[1] { _pageId };
	}

	protected void RecordSwapping(int oldPosition, int newPosition)
	{
		if (_swapActions == null)
		{
			_swapActions = new LList<SwapAction>();
		}
		_swapActions.Add(new SwapAction(oldPosition, newPosition));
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
