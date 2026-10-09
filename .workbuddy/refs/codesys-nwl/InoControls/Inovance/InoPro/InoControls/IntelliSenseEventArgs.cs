using System;

namespace Inovance.InoPro.InoControls;

public class IntelliSenseEventArgs : EventArgs
{
	private IntelliSenseItem _selectedItem;

	public IntelliSenseItem SelectedItem => _selectedItem;

	public IntelliSenseEventArgs(IntelliSenseItem selectedItem)
	{
		_selectedItem = selectedItem;
	}
}
