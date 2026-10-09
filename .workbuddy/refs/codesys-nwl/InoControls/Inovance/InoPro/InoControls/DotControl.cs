using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class DotControl : Control
{
	private bool _backColorChanged;

	private bool _readOnly;

	public override Size MinimumSize => System.Windows.Forms.TextRenderer.MeasureText(Text, Font);

	public bool ReadOnly
	{
		get
		{
			return _readOnly;
		}
		set
		{
			_readOnly = value;
			Invalidate();
		}
	}

	public DotControl()
	{
		SetStyle(ControlStyles.ResizeRedraw, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		BackColor = SystemColors.Window;
		base.Size = MinimumSize;
		base.TabStop = false;
		Text = ".";
	}

	protected override void OnFontChanged(EventArgs e)
	{
		base.OnFontChanged(e);
		base.Size = MinimumSize;
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		Color color = BackColor;
		if (!_backColorChanged && (!base.Enabled || ReadOnly))
		{
			color = SystemColors.Control;
		}
		Color color2 = ForeColor;
		if (!base.Enabled)
		{
			color2 = SystemColors.GrayText;
		}
		else if (ReadOnly && !_backColorChanged)
		{
			color2 = SystemColors.WindowText;
		}
		e.Graphics.FillRectangle(new SolidBrush(color), base.ClientRectangle);
		StringFormat format = new StringFormat
		{
			Alignment = StringAlignment.Center
		};
		e.Graphics.DrawString(Text, Font, new SolidBrush(color2), base.ClientRectangle, format);
	}

	protected override void OnParentBackColorChanged(EventArgs e)
	{
		base.OnParentBackColorChanged(e);
		BackColor = base.Parent.BackColor;
		_backColorChanged = true;
	}

	protected override void OnParentForeColorChanged(EventArgs e)
	{
		base.OnParentForeColorChanged(e);
		ForeColor = base.Parent.ForeColor;
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		base.Size = MinimumSize;
	}

	public override string ToString()
	{
		return Text;
	}
}
