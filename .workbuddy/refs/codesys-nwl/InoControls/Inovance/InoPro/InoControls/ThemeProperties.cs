using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ThemeProperties
{
	public Color TextForeColor = Color.Empty;

	public Color TextDecorationForeColor = Color.Empty;

	public Color TextBackColor = Color.Empty;

	public Color SelectionColor = Color.Empty;

	public Color HighlightColor = Color.Empty;

	internal bool IsInitialized()
	{
		if (TextForeColor != Color.Empty && TextDecorationForeColor != Color.Empty && TextBackColor != Color.Empty && SelectionColor != Color.Empty)
		{
			return HighlightColor != Color.Empty;
		}
		return false;
	}
}
