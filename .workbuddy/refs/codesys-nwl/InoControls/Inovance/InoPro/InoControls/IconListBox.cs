using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class IconListBox : ListBox
{
	private int _iItemHeight = 16;

	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public int FixedItemHeight
	{
		get
		{
			return _iItemHeight;
		}
		set
		{
			_iItemHeight = value;
		}
	}

	public IconListBox()
	{
		base.DrawMode = DrawMode.OwnerDrawVariable;
		base.DrawItem += OnDrawItem;
		base.MeasureItem += OnMeasureItem;
	}

	private void OnDrawItem(object sender, DrawItemEventArgs e)
	{
		if (0 >= base.Items.Count || 0 > e.Index)
		{
			return;
		}
		e.Graphics.FillRectangle(new SolidBrush(e.BackColor), e.Bounds);
		e.DrawFocusRectangle();
		object obj = base.Items[e.Index];
		string text = null;
		IconListboxItem iconListboxItem = obj as IconListboxItem;
		Icon icon = null;
		if (iconListboxItem == null)
		{
			text = obj.ToString();
		}
		else
		{
			text = iconListboxItem.TextToDisplay;
			icon = iconListboxItem.Icon;
		}
		Rectangle bounds = e.Bounds;
		if (icon != null)
		{
			Rectangle bounds2 = e.Bounds;
			bounds2.Width = icon.Width;
			bounds2.Height = icon.Height;
			if (base.Enabled)
			{
				e.Graphics.DrawIcon(icon, bounds2);
			}
			else
			{
				Bitmap bitmap = icon.ToBitmap();
				ControlPaint.DrawImageDisabled(e.Graphics, bitmap, bounds2.X, bounds2.Y, e.BackColor);
				bitmap.Dispose();
			}
			bounds.X += icon.Width + 2;
			bounds.Width -= icon.Width + 2;
		}
		Brush brush = null;
		brush = ((!base.Enabled) ? SystemBrushes.GrayText : new SolidBrush(e.ForeColor));
		e.Graphics.DrawString(text, base.Font, brush, bounds);
	}

	private void OnMeasureItem(object sender, MeasureItemEventArgs e)
	{
		e.ItemHeight = _iItemHeight;
	}
}
