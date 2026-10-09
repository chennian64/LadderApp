using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class NoEmptyNumericUpDown : NumericUpDown
{
	public NoEmptyNumericUpDown()
	{
		base.LostFocus += OnLostFocus;
		base.MouseWheel += OnNumericUpDownMouseWheel;
	}

	protected override void OnKeyPress(KeyPressEventArgs e)
	{
		if (e.KeyChar == '.')
		{
			e.Handled = true;
		}
		else
		{
			base.OnKeyPress(e);
		}
	}

	private void OnNumericUpDownMouseWheel(object send, MouseEventArgs e)
	{
		if (e is HandledMouseEventArgs handledMouseEventArgs)
		{
			Control control = base.Controls[0];
			if (control != null && !control.Enabled)
			{
				handledMouseEventArgs.Handled = true;
			}
		}
	}

	private void OnLostFocus(object send, EventArgs e)
	{
		if (string.IsNullOrEmpty(Text))
		{
			Text = base.Value.ToString();
		}
	}
}
