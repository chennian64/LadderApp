using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal class KnownColorItem : SimpleColorItem
{
	public override string Name
	{
		get
		{
			if (_color.IsNamedColor)
			{
				return _color.Name;
			}
			return base.Name;
		}
	}

	public KnownColorItem(Color c)
		: base(c)
	{
	}
}
