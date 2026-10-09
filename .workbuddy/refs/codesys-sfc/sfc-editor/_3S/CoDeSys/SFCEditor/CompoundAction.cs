using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class CompoundAction : AbstractAction
{
	private LList<AbstractAction> _actions = new LList<AbstractAction>();

	private bool _bSelectOnUndoRedoOnly;

	public bool SelectOnUndoRedoOnly => _bSelectOnUndoRedoOnly;

	public int Count => _actions.Count;

	public override string Description => string.Empty;

	public CompoundAction(SFCEditor editor, bool bSelection, bool bSelectOnUndoRedoOnly)
		: base(editor, bSelection)
	{
		_bSelectOnUndoRedoOnly = bSelectOnUndoRedoOnly;
	}

	public CompoundAction(SFCEditor editor, bool bSelection)
		: this(editor, bSelection, bSelectOnUndoRedoOnly: false)
	{
	}

	public override LList<long> Undo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		try
		{
			_editor.BeginUpdate();
			for (int num = _actions.Count - 1; num >= 0; num--)
			{
				AbstractAction abstractAction = _actions[num];
				if (abstractAction != null)
				{
					LList<long> lList2 = abstractAction.Undo(bUpdate: false);
					if (_bSelection && lList2 != null)
					{
						lList.InsertRange(0, lList2);
					}
				}
			}
			if (bUpdate)
			{
				_editor.LayoutCells();
			}
		}
		finally
		{
			_editor.EndUpdate();
		}
		return lList;
	}

	public override LList<long> Redo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		try
		{
			_editor.BeginUpdate();
			foreach (AbstractAction action in _actions)
			{
				LList<long> lList2 = action.Redo(bUpdate: false);
				if (_bSelection && lList2 != null)
				{
					lList.AddRange(lList2);
				}
			}
			if (bUpdate)
			{
				_editor.LayoutCells();
			}
		}
		finally
		{
			_editor.EndUpdate();
		}
		return lList;
	}

	public void AddAction(AbstractAction aa)
	{
		_actions.Add(aa);
	}
}
