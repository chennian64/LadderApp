using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class MyVScrollBar : VScrollBar
{
	internal void ForceRecreateHandle()
	{
		RecreateHandle();
	}
}
