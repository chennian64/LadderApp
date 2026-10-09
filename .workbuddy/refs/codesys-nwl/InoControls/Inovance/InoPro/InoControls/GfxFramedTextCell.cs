using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GfxFramedTextCell : GfxTextCell
{
	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = ControlPaint.Dark(base.BackColor);
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
		}
		using Brush brush2 = new SolidBrush(base.Selected ? Color.Blue : base.ForeColor);
		using (Brush brush = new SolidBrush(base.BackColor))
		{
			e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
		}
		using (Pen pen = new Pen(color))
		{
			e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
		}
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Width += 5;
		e.Graphics.DrawString(base.Text, base.Font, brush2, absoluteBounds, _format);
	}
}
