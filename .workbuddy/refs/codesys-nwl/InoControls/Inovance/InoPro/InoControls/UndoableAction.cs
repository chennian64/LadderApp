namespace Inovance.InoPro.InoControls;

internal abstract class UndoableAction
{
	private bool _bClearDirty;

	public bool ClearDirty
	{
		get
		{
			return _bClearDirty;
		}
		set
		{
			_bClearDirty = value;
		}
	}

	public abstract int Redo();

	public abstract int Undo();
}
