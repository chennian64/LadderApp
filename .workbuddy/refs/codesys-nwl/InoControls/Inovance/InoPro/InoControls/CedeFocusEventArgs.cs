using System;

namespace Inovance.InoPro.InoControls;

internal class CedeFocusEventArgs : EventArgs
{
	private Direction _direction;

	private int _fieldId;

	private SelectionMode _selection;

	public Direction Direction
	{
		get
		{
			return _direction;
		}
		set
		{
			_direction = value;
		}
	}

	public int FieldId
	{
		get
		{
			return _fieldId;
		}
		set
		{
			_fieldId = value;
		}
	}

	public SelectionMode Selection
	{
		get
		{
			return _selection;
		}
		set
		{
			_selection = value;
		}
	}
}
