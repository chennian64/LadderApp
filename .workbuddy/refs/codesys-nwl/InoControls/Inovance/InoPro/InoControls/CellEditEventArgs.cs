namespace Inovance.InoPro.InoControls;

public class CellEditEventArgs
{
	protected bool _cancel;

	protected TableCell _cell;

	protected object _value;

	public bool CancelEdit
	{
		get
		{
			return _cancel;
		}
		set
		{
			_cancel = value;
		}
	}

	public TableCell Cell => _cell;

	public object Value => _value;

	public CellEditEventArgs(TableCell cell, object newValue)
	{
		_cell = cell;
		_value = newValue;
	}
}
