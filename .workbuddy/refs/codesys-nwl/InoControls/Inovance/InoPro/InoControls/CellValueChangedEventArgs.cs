namespace Inovance.InoPro.InoControls;

public class CellValueChangedEventArgs
{
	protected TableCell _cell;

	public TableCell Cell => _cell;

	public CellValueChangedEventArgs(TableCell cell)
	{
		_cell = cell;
	}
}
