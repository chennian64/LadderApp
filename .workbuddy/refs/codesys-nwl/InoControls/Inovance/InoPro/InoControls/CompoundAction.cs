using System.Collections;

namespace Inovance.InoPro.InoControls;

internal class CompoundAction : UndoableAction
{
	private ArrayList _undoList = new ArrayList();

	public ArrayList UndoList => _undoList;

	public override int Redo()
	{
		int result = -1;
		for (int i = 0; i < _undoList.Count; i++)
		{
			result = ((UndoableAction)_undoList[i]).Redo();
		}
		return result;
	}

	public override int Undo()
	{
		int result = -1;
		for (int num = _undoList.Count - 1; num >= 0; num--)
		{
			result = ((UndoableAction)_undoList[num]).Undo();
		}
		return result;
	}
}
