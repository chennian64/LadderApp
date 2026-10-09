using System;
using System.Drawing;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace AM600.ControlContrib;

internal class SeparatorControl : Control
{
	private int _separatorIndex;

	private TextFormatFlags _textFormatFlags = TextFormatFlags.HorizontalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.NoPadding;

	private bool _readOnly;

	private bool _backColorChanged;

	public Point MidPoint
	{
		get
		{
			Point location = base.Location;
			location.Offset(base.Width / 2, base.Height / 2);
			return location;
		}
	}

	public new Size MinimumSize => CalculateMinimumSize();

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

	public string RegExString
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			string text = Text;
			foreach (char c in text)
			{
				stringBuilder.Append("[");
				stringBuilder.Append(Regex.Escape(c.ToString()));
				stringBuilder.Append("]");
			}
			return stringBuilder.ToString();
		}
	}

	public int SeparatorIndex
	{
		get
		{
			return _separatorIndex;
		}
		set
		{
			_separatorIndex = value;
		}
	}

	public override string Text
	{
		get
		{
			return base.Text;
		}
		set
		{
			base.Text = value;
			base.Size = MinimumSize;
		}
	}

	public event EventHandler<SeparatorMouseEventArgs> SeparatorMouseEvent;

	public event EventHandler<EventArgs> SeparatorSizeChangedEvent;

	public override string ToString()
	{
		return Text;
	}

	public SeparatorControl()
	{
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.ResizeRedraw, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		BackColor = SystemColors.Window;
		base.Size = MinimumSize;
		base.TabStop = false;
	}

	protected override void OnFontChanged(EventArgs e)
	{
		base.OnFontChanged(e);
		base.Size = MinimumSize;
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		if (this.SeparatorMouseEvent != null)
		{
			SeparatorMouseEventArgs separatorMouseEventArgs = new SeparatorMouseEventArgs();
			separatorMouseEventArgs.Location = PointToScreen(e.Location);
			separatorMouseEventArgs.SeparatorIndex = SeparatorIndex;
			this.SeparatorMouseEvent(this, separatorMouseEventArgs);
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		Color color = BackColor;
		if (!_backColorChanged && (!base.Enabled || ReadOnly))
		{
			color = SystemColors.Control;
		}
		Color foreColor = ForeColor;
		if (!base.Enabled)
		{
			foreColor = SystemColors.GrayText;
		}
		else if (ReadOnly && !_backColorChanged)
		{
			foreColor = SystemColors.WindowText;
		}
		using (SolidBrush brush = new SolidBrush(color))
		{
			e.Graphics.FillRectangle(brush, base.ClientRectangle);
		}
		TextRenderer.DrawText(e.Graphics, Text, Font, base.ClientRectangle, foreColor, _textFormatFlags);
	}

	protected override void OnParentBackColorChanged(EventArgs e)
	{
		base.OnParentBackColorChanged(e);
		BackColor = base.Parent.BackColor;
		_backColorChanged = true;
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		if (this.SeparatorSizeChangedEvent != null)
		{
			this.SeparatorSizeChangedEvent(this, EventArgs.Empty);
		}
	}

	private Size CalculateMinimumSize()
	{
		Graphics graphics = Graphics.FromHwnd(base.Handle);
		Size result = TextRenderer.MeasureText(graphics, Text, Font, base.Size, _textFormatFlags);
		graphics.Dispose();
		return result;
	}
}
