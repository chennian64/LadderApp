using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal sealed class UnknownColorItem : IColorItem
{
	public Color Color => Color.Empty;

	public string Name => string.Empty;

	internal UnknownColorItem()
	{
	}
}
