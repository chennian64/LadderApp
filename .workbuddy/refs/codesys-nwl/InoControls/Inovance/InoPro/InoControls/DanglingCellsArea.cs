using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class DanglingCellsArea
{
	public bool MustFullyContain { get; private set; }

	public Rectangle Rectangle { get; private set; }

	public DanglingCellsArea(Rectangle rectangle, bool mustFullyContain)
	{
		Rectangle = rectangle;
		MustFullyContain = mustFullyContain;
	}
}
