using System.Drawing;

namespace Inovance.InoPro.InoControls;

public interface IInlineTextBox
{
	int CalculateWidth(Graphics gfx);

	void Paint(Graphics gfx, int x, int y, int nHeight, Color backgroundColor);
}
