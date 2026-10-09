using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColorFont
{
	private Color _color;

	private Font _font;

	public Color Color
	{
		get
		{
			return _color;
		}
		set
		{
			_color = value;
		}
	}

	public Font Font
	{
		get
		{
			return _font;
		}
		set
		{
			_font = value;
		}
	}

	public ColorFont(Color color, Font font)
	{
		_color = color;
		_font = font;
	}
}
