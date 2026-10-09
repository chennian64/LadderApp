using System.Drawing;

namespace Inovance.InoPro.InoControls;

public interface IVerticalTabPageAppearance
{
	Color BackgroundColor { get; set; }

	Color MarkerColor { get; set; }

	string ToolTipText { get; }
}
