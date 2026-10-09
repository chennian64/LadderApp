using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.Common;

public static class ComboBoxHelper
{
	public static void AdjustComboBoxDropDownWidth(object sender, EventArgs e)
	{
		ComboBox comboBox = (ComboBox)sender;
		if (comboBox.Items.Count == 0)
		{
			comboBox.DropDownWidth = comboBox.Width;
			return;
		}
		Graphics g = comboBox.CreateGraphics();
		try
		{
			Font font = comboBox.Font;
			int num = (int)Math.Ceiling((from object item in comboBox.Items
				select g.MeasureString(comboBox.GetItemText(item), font).Width).Max());
			if (comboBox.Items.Count > comboBox.MaxDropDownItems)
			{
				num += SystemInformation.VerticalScrollBarWidth;
			}
			comboBox.DropDownWidth = Math.Max(num, comboBox.Width);
		}
		finally
		{
			if (g != null)
			{
				((IDisposable)g).Dispose();
			}
		}
	}

	public static void SetDropdownWithAutoAdjustment(this ComboBox box, bool autoAdjust = true)
	{
		if (autoAdjust)
		{
			box.DropDown += AdjustComboBoxDropDownWidth;
		}
		else
		{
			box.DropDown -= AdjustComboBoxDropDownWidth;
		}
	}
}
