using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.Controls;

public class ComboBoxWithToolTips : ComboBox
{
	private ToolTip _toolTip = new ToolTip();

	public ComboBoxWithToolTips()
	{
		base.DrawMode = DrawMode.OwnerDrawFixed;
	}

	protected override void OnDrawItem(DrawItemEventArgs e)
	{
		if (e.Index < 0)
		{
			return;
		}
		if (base.Enabled)
		{
			e.DrawBackground();
		}
		e.DrawFocusRectangle();
		string itemText = GetItemText(base.Items[e.Index]);
		Rectangle bounds = e.Bounds;
		using (SolidBrush brush = new SolidBrush(e.ForeColor))
		{
			e.Graphics.DrawString(itemText, e.Font, brush, bounds);
		}
		if ((e.State & DrawItemState.Selected) == DrawItemState.Selected && base.DroppedDown)
		{
			if (e.Graphics.MeasureString(itemText, e.Font).Width > (float)bounds.Width)
			{
				_toolTip.Show(itemText, this, bounds.Right, bounds.Bottom);
			}
			else
			{
				_toolTip.Hide(this);
			}
		}
		base.OnDrawItem(e);
	}

	protected override void OnDropDownClosed(EventArgs e)
	{
		_toolTip.Hide(this);
		base.OnDropDownClosed(e);
	}
}
