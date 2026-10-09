using System;

namespace Inovance.InoPro.InoControls;

public class ContextMenuEventArgs : EventArgs
{
	private bool _invokedByKeyboard;

	public bool InvokedByKeyboard => _invokedByKeyboard;

	public ContextMenuEventArgs(bool invokedByKeyboard)
	{
		_invokedByKeyboard = invokedByKeyboard;
	}
}
