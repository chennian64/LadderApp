using System;

namespace Inovance.InoPro.InoControls;

public class GfxCellEventArgs : EventArgs
{
	private GfxCell _cell;

	public GfxCell Cell => _cell;

	public GfxCellEventArgs(GfxCell cell)
	{
		_cell = cell;
	}
}
