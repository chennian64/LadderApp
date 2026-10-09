using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal class SimpleColorItem : IColorItem
{
	protected Color _color;

	public Color Color => _color;

	public virtual string Name => $"({_color.R},{_color.G},{_color.B})";

	public SimpleColorItem(Color c)
	{
		_color = c;
	}
}
