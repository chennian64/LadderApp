using System;
using System.Collections;

namespace Inovance.InoPro.InoControls;

internal class UndoManager
{
	private Buffer _buffer;

	private UndoableAction _clearDirtyAction;

	private CompoundAction _compoundAction;

	private int _nCompoundActionCount;

	private int _nUndoCount;

	private int _nUndoPos;

	private ArrayList _undoList = new ArrayList(100);

	internal Buffer Buffer => _buffer;

	public bool CanRedo => _nUndoPos != _nUndoCount;

	public bool CanUndo => _nUndoPos > 0;

	public bool InsideCompoundAction => _nCompoundActionCount > 0;

	private UndoableAction LastAction
	{
		get
		{
			if (_compoundAction != null)
			{
				int count = _compoundAction.UndoList.Count;
				if (count != 0)
				{
					return (UndoableAction)_compoundAction.UndoList[count - 1];
				}
				return null;
			}
			if (_nUndoCount == 0 || _nUndoPos == 0)
			{
				return null;
			}
			return (UndoableAction)_undoList[_nUndoPos - 1];
		}
	}

	public UndoManager(Buffer buffer)
	{
		_buffer = buffer;
	}

	private void AddAction(UndoableAction action)
	{
		int index = _nUndoPos++;
		_undoList.Insert(index, action);
		for (int num = _nUndoCount - 1; num >= _nUndoPos; num--)
		{
			_undoList.RemoveAt(num);
		}
		if (_nUndoPos > _buffer.Properties.UndoCount)
		{
			_undoList.RemoveAt(0);
			_nUndoPos--;
		}
		_nUndoCount = _nUndoPos;
	}

	public void BeginCompoundAction()
	{
		if (_nCompoundActionCount == 0)
		{
			_compoundAction = new CompoundAction();
		}
		_nCompoundActionCount++;
	}

	public void BufferSaved()
	{
		if (_clearDirtyAction != null)
		{
			_clearDirtyAction.ClearDirty = false;
			_clearDirtyAction = null;
		}
	}

	public void Clear()
	{
		_undoList.Clear();
		_compoundAction = null;
		_nUndoPos = 0;
		_nUndoCount = 0;
	}

	public void ContentInserted(int nOffset, int nLength, string stText, bool bClearDirty, bool mergeAction)
	{
		UndoableAction lastAction = LastAction;
		if (mergeAction && !bClearDirty && lastAction is InsertAction)
		{
			InsertAction insertAction = (InsertAction)lastAction;
			if (insertAction.Offset == nOffset)
			{
				insertAction.Text = stText + insertAction.Text;
				insertAction.Length += nLength;
				return;
			}
			if (insertAction.Offset + insertAction.Length == nOffset)
			{
				insertAction.Text += stText;
				insertAction.Length += nLength;
				return;
			}
		}
		InsertAction insertAction2 = new InsertAction(this, nOffset, nLength, stText, bClearDirty);
		if (bClearDirty)
		{
			if (_clearDirtyAction != null)
			{
				_clearDirtyAction.ClearDirty = false;
			}
			_clearDirtyAction = insertAction2;
		}
		if (_compoundAction != null)
		{
			_compoundAction.UndoList.Add(insertAction2);
		}
		else
		{
			AddAction(insertAction2);
		}
	}

	public void ContentRemoved(int nOffset, int nLength, string stText, bool bClearDirty)
	{
		UndoableAction lastAction = LastAction;
		RemoveAction removeAction;
		if (!bClearDirty && lastAction is RemoveAction)
		{
			removeAction = (RemoveAction)lastAction;
			if (removeAction.Offset == nOffset)
			{
				removeAction.Text += stText;
				removeAction.Length += nLength;
				return;
			}
			if (nOffset + nLength == removeAction.Offset)
			{
				removeAction.Text = stText + removeAction.Text;
				removeAction.Length += nLength;
				removeAction.Offset = nOffset;
				return;
			}
		}
		removeAction = new RemoveAction(this, nOffset, nLength, stText, bClearDirty);
		if (bClearDirty)
		{
			if (_clearDirtyAction != null)
			{
				_clearDirtyAction.ClearDirty = false;
			}
			_clearDirtyAction = removeAction;
		}
		if (_compoundAction != null)
		{
			_compoundAction.UndoList.Add(removeAction);
		}
		else
		{
			AddAction(removeAction);
		}
	}

	public void EndCompoundAction()
	{
		if (_nCompoundActionCount == 0)
		{
			throw new InvalidOperationException("Unbalanced BeginCompundAction()/EndCompoundAction()");
		}
		if (_nCompoundActionCount == 1)
		{
			switch (_compoundAction.UndoList.Count)
			{
			case 1:
				AddAction((UndoableAction)_compoundAction.UndoList[0]);
				break;
			default:
				AddAction(_compoundAction);
				break;
			case 0:
				break;
			}
			_compoundAction = null;
		}
		_nCompoundActionCount--;
	}

	public int Redo()
	{
		if (InsideCompoundAction)
		{
			throw new InvalidOperationException("Unbalanced BeginCompundAction()/EndCompoundAction()");
		}
		if (_nUndoPos == _nUndoCount)
		{
			return -1;
		}
		int index = _nUndoPos++;
		return ((UndoableAction)_undoList[index]).Redo();
	}

	public int Undo()
	{
		if (InsideCompoundAction)
		{
			throw new InvalidOperationException("Unbalanced BeginCompundAction()/EndCompoundAction()");
		}
		if (_nUndoPos == 0)
		{
			return -1;
		}
		int index = --_nUndoPos;
		return ((UndoableAction)_undoList[index]).Undo();
	}
}
