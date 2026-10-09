using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class IconComboBox : ComboBox
{
	public IconComboBox()
	{
		base.DrawMode = DrawMode.OwnerDrawFixed;
	}

	protected override void OnDrawItem(DrawItemEventArgs ea)
	{
		if (base.Enabled)
		{
			ea.DrawBackground();
		}
		ea.DrawFocusRectangle();
		Rectangle bounds = ea.Bounds;
		SolidBrush brush = new SolidBrush(ea.ForeColor);
		if (-1 == ea.Index)
		{
			ea.Graphics.DrawString(Text, ea.Font, brush, bounds.Left, bounds.Top);
		}
		else if (!(base.Items[ea.Index] is IconComboBoxItem iconComboBoxItem))
		{
			ea.Graphics.DrawString(base.Items[ea.Index].ToString(), ea.Font, brush, bounds.Left, bounds.Top);
		}
		else if (iconComboBoxItem.Icon == null)
		{
			ea.Graphics.DrawString(iconComboBoxItem.Text, ea.Font, brush, bounds.Left, bounds.Top);
		}
		else
		{
			_ = iconComboBoxItem.Icon.Size;
			ea.Graphics.DrawIcon(iconComboBoxItem.Icon, bounds.Left, bounds.Top);
			ea.Graphics.DrawString(iconComboBoxItem.Text, ea.Font, brush, bounds.Left + iconComboBoxItem.Icon.Size.Width, bounds.Top);
		}
		base.OnDrawItem(ea);
	}
}
