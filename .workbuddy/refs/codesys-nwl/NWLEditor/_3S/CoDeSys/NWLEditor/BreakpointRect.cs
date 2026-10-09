using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

public class BreakpointRect
{
	private Rectangle _rect;

	private bool _bEnable;

	public Rectangle Rect
	{
		get
		{
			return _rect;
		}
		set
		{
			_rect = value;
		}
	}

	public bool Enable
	{
		get
		{
			return _bEnable;
		}
		set
		{
			_bEnable = value;
		}
	}

	public BreakpointRect(Rectangle r, bool bEnable)
	{
		_rect = r;
		_bEnable = bEnable;
	}
}
