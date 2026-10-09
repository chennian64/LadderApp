using System;

namespace Inovance.InoPro.InoControls;

public class GfxCellTextChangedEventArgs : EventArgs
{
	private GfxCell _cell;

	private string _newText;

	private string _oldText;

	public GfxCell Cell => _cell;

	public string NewText => _newText;

	public string OldText => _oldText;

	public GfxCellTextChangedEventArgs(GfxCell cell, string oldText, string newText)
	{
		_cell = cell;
		_oldText = oldText;
		_newText = newText;
	}
}
