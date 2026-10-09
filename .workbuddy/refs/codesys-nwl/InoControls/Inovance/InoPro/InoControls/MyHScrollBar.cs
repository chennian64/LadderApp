using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class MyHScrollBar : HScrollBar
{
	internal void ForceRecreateHandle()
	{
		RecreateHandle();
	}
}
