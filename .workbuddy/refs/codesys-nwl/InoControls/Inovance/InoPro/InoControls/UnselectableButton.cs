using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class UnselectableButton : Button
{
	public UnselectableButton()
	{
		SetStyle(ControlStyles.Selectable, value: false);
	}
}
