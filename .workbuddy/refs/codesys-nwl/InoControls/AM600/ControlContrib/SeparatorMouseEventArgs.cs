using System;
using System.Drawing;

namespace AM600.ControlContrib;

internal class SeparatorMouseEventArgs : EventArgs
{
	private Point _location;

	private int _separatorIndex;

	public Point Location
	{
		get
		{
			return _location;
		}
		set
		{
			_location = value;
		}
	}

	public int SeparatorIndex
	{
		get
		{
			return _separatorIndex;
		}
		set
		{
			_separatorIndex = value;
		}
	}
}
