using System;
using Inovance.InoPro.InoControls;

namespace AM600.ControlContrib;

internal class CedeFocusEventArgs : EventArgs
{
	private Action _action;

	private Direction _direction;

	private int _fieldIndex;

	private Selection _selection;

	public Action Action
	{
		get
		{
			return _action;
		}
		set
		{
			_action = value;
		}
	}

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

	public int FieldIndex
	{
		get
		{
			return _fieldIndex;
		}
		set
		{
			_fieldIndex = value;
		}
	}

	public Selection Selection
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
