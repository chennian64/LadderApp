using System.Drawing;
using System.Windows.Forms;

namespace AM600.ControlContrib;

internal class NonScalableTextBox : TextBox
{
	protected override void ScaleControl(SizeF factor, BoundsSpecified specified)
	{
	}

	protected override void ScaleCore(float dx, float dy)
	{
	}
}
