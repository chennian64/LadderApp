using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class DoubleBufferedPanel : Panel
{
	public DoubleBufferedPanel()
	{
		SetStyle(ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, value: true);
		DoubleBuffered = true;
	}
}
