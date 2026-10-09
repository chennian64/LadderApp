namespace Inovance.InoPro.InoControls;

internal class InsertAction : UndoableAction
{
	private int _nLength;

	private int _nOffset;

	private string _stText;

	private UndoManager _undoMgr;

	public int Length
	{
		get
		{
			return _nLength;
		}
		set
		{
			_nLength = value;
		}
	}

	public int Offset
	{
		get
		{
			return _nOffset;
		}
		set
		{
			_nOffset = value;
		}
	}

	public string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			_stText = value;
		}
	}

	public InsertAction(UndoManager undoMgr, int nOffset, int nLength, string stText, bool bClearDirty)
	{
		_undoMgr = undoMgr;
		_nOffset = nOffset;
		_nLength = nLength;
		_stText = stText;
		base.ClearDirty = bClearDirty;
	}

	public override int Redo()
	{
		_undoMgr.Buffer.Insert(_nOffset, _stText);
		return _nOffset + _nLength;
	}

	public override int Undo()
	{
		_undoMgr.Buffer.Remove(_nOffset, _nLength);
		if (base.ClearDirty)
		{
			_undoMgr.Buffer.Dirty = false;
		}
		return _nOffset;
	}
}
