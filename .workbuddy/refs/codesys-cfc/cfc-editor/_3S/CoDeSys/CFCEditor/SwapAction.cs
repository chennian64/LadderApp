#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SwapAction
{
	private int _nOldPosition;

	private int _nNewPosition;

	public SwapAction(int nOldPosition, int nNewPosition)
	{
		_nOldPosition = nOldPosition;
		_nNewPosition = nNewPosition;
	}

	public void Redo(ICFCItemList list)
	{
		Debug.Assert(list != null);
		ICFCItem val = list[_nOldPosition];
		list.RemoveAt(_nOldPosition);
		list.Insert(_nNewPosition, val);
	}

	public void Undo(ICFCItemList list)
	{
		Debug.Assert(list != null);
		ICFCItem val = list[_nNewPosition];
		list.RemoveAt(_nNewPosition);
		list.Insert(_nOldPosition, val);
	}
}
