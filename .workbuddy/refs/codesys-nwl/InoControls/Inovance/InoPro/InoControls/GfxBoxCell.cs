using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GfxBoxCell : GfxCell
{
	private bool _bSuppressFrame;

	private static readonly int SHADOW_WIDTH = 4;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width + SHADOW_WIDTH, base.Height + SHADOW_WIDTH);

	public override Size PreferredSize => base.Size;

	public bool SuppressFrame
	{
		get
		{
			return _bSuppressFrame;
		}
		set
		{
			_bSuppressFrame = value;
		}
	}

	public override bool UserCanMove => true;

	public override bool UserCanResize => true;

	public override bool UserCanSelect => true;

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		return base.Size;
	}

	protected override void OnPaintBelowCellLayer(PaintEventArgs e)
	{
		base.OnPaintBelowCellLayer(e);
		if (_bSuppressFrame)
		{
			return;
		}
		Color baseColor = ControlPaint.Dark(base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		for (int i = 0; i < SHADOW_WIDTH; i++)
		{
			using Pen pen = new Pen(Color.FromArgb(255 - 255 * i / SHADOW_WIDTH, baseColor));
			e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + i, base.AbsoluteBounds.Bottom + i, base.AbsoluteBounds.Right + i, base.AbsoluteBounds.Bottom + i);
			e.Graphics.DrawLine(pen, base.AbsoluteBounds.Right + i, base.AbsoluteBounds.Top + i, base.AbsoluteBounds.Right + i, base.AbsoluteBounds.Bottom + i);
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = ControlPaint.Dark(color);
		using (Brush brush = new SolidBrush(color))
		{
			using Pen pen = new Pen(color2);
			e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
			if (!_bSuppressFrame)
			{
				e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
			}
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-2, -2);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, color2, color);
		}
	}
}
