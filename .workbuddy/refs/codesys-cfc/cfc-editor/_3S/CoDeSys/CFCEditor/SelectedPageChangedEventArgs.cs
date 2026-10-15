using System;

namespace _3S.CoDeSys.CFCEditor;

public class SelectedPageChangedEventArgs : EventArgs
{
	private int[] _selectedPageIndices;

	public int[] SelectedPageIndices => _selectedPageIndices;

	public SelectedPageChangedEventArgs(int[] selectedPageIndices)
	{
		_selectedPageIndices = selectedPageIndices;
	}
}
