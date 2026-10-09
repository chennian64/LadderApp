using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLComplexMonitoringTextCell : NWLMonitoringTextCell, IHasOnlineValue
{
	private string _stLeftPart = string.Empty;

	private string _stRightPart = string.Empty;

	public string LeftPart
	{
		get
		{
			return _stLeftPart;
		}
		set
		{
			_stLeftPart = value;
		}
	}

	public string RightPart
	{
		get
		{
			return _stRightPart;
		}
		set
		{
			_stRightPart = value;
		}
	}

	public NWLComplexMonitoringTextCell(INWLOnlineValue onlineValue)
		: base(onlineValue)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		Color foreColor = base.ForeColor;
		Color color = ControlPaint.Dark(base.BackColor);
		ControlPaint.Dark(base.BackColor);
		Rectangle rectangle = base.AbsoluteBounds;
		if (foreColor == Color.Red || foreColor == Color.Cyan)
		{
			color = foreColor;
		}
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = StringAlignment.Near;
			_format.LineAlignment = StringAlignment.Center;
		}
		int num = (int)e.Graphics.MeasureString(_stLeftPart, Attrs.FontNetwork).Width;
		int num2 = (int)e.Graphics.MeasureString(_stRightPart, Attrs.FontNetwork).Width;
		SizeF sizeF = e.Graphics.MeasureString(base.Text, Attrs.FontMonitoring);
		int num3 = base.AbsoluteBounds.Width - num - num2;
		using (Brush brush = new SolidBrush(foreColor))
		{
			_format.Alignment = StringAlignment.Near;
			rectangle = new Rectangle(new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top), new Size(num + 2, rectangle.Height + 1));
			e.Graphics.DrawString(_stLeftPart, Attrs.FontNetwork, brush, rectangle, _format);
			rectangle = new Rectangle(new Point(base.AbsoluteBounds.Left + num3 + num, base.AbsoluteBounds.Top), new Size(num2 + 2, rectangle.Height));
			e.Graphics.DrawString(_stRightPart, Attrs.FontNetwork, brush, rectangle, _format);
		}
		_format.Alignment = StringAlignment.Center;
		rectangle = new Rectangle(new Point(base.AbsoluteBounds.Left + num, base.AbsoluteBounds.Top + (base.AbsoluteBounds.Height - (int)sizeF.Height) / 2), new Size(num3, (int)sizeF.Height));
		Brush brush2 = PaintObjects.GetBrush(foreColor);
		Pen pen = PaintObjects.GetPen(color);
		e.Graphics.FillRectangle(PaintObjects.GetBrush(base.BackColor), rectangle);
		e.Graphics.DrawRectangle(pen, rectangle);
		string text = (base.ReachedOnly ? string.Empty : base.Text);
		if (base.Shortened || sizeF.Width >= (float)num3)
		{
			_format.Alignment = StringAlignment.Near;
			e.Graphics.DrawString(text.Substring(0, (text.Length < 7) ? text.Length : 7), Attrs.FontMonitoring, brush2, rectangle, _format);
			Point[] array = new Point[3];
			int num4 = rectangle.Top + rectangle.Height / 2 + 1;
			int y = num4 - 4;
			int y2 = num4 + 4;
			int num5 = rectangle.Right - 6;
			int x = num5 + 4;
			array[0].X = num5;
			array[0].Y = y;
			array[1].X = x;
			array[1].Y = num4;
			array[2].X = num5;
			array[2].Y = y2;
			e.Graphics.FillPolygon(PaintObjects.GetBrush(color), array);
		}
		else
		{
			e.Graphics.DrawString(text, Attrs.FontMonitoring, brush2, rectangle, _format);
		}
	}

	protected override void OnDoubleClick(EventArgs e)
	{
	}
}
