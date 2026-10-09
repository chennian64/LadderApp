using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class TableViewExContextMenuEventArgs
{
	protected TableCell _cell;

	protected Point _clientPosition;

	public TableCell Cell => _cell;

	public Point ClientPosition => _clientPosition;

	public TableViewExContextMenuEventArgs(Point position, TableCell cell)
	{
		_cell = cell;
		_clientPosition = position;
	}
}
