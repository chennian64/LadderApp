using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLAuxMonitoringTextCell : NWLTextCell, IHasOnlineValue
{
	private NWLMonitoringTextCell _primaryMonitoringCell;

	private object _objPrepared;

	private INWLOnlineValue _online;

	public override Size PreferredSize => base.Size;

	public Size SizeOriginal { get; set; }

	public override bool UserCanSelect => false;

	public override bool UserCanSelectByKeyboard => false;

	public object Prepared
	{
		get
		{
			return _objPrepared;
		}
		set
		{
			_objPrepared = value;
		}
	}

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}

	public NWLAuxMonitoringTextCell(NWLMonitoringTextCell primaryMonitoringCell)
	{
		_primaryMonitoringCell = primaryMonitoringCell;
		Editable = false;
		_online = _primaryMonitoringCell.Online;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		Color foreColor = base.ForeColor;
		Color color = ControlPaint.Dark(base.BackColor);
		ControlPaint.Dark(base.BackColor);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
		}
		if (_objPrepared != null)
		{
			Brush brush = PaintObjects.GetBrush(foreColor);
			e.Graphics.FillRectangle(PaintObjects.GetBrush(base.BackColor), absoluteBounds);
			Pen pen = PaintObjects.GetPen(color);
			e.Graphics.DrawRectangle(pen, absoluteBounds);
			Rectangle rectangle = absoluteBounds;
			rectangle.Width += 5;
			e.Graphics.DrawString(base.Text, base.Font, brush, rectangle, _format);
		}
		if (_primaryMonitoringCell.Forced)
		{
			Rectangle rectangle2 = new Rectangle(new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top), new Size(absoluteBounds.Height, absoluteBounds.Height));
			e.Graphics.FillRectangle(Brushes.DarkRed, rectangle2);
			e.Graphics.DrawString("F", base.Font, Brushes.White, rectangle2, _format);
		}
		else if (_primaryMonitoringCell.Constant)
		{
			Rectangle rectangle3 = new Rectangle(new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top), new Size(absoluteBounds.Height, absoluteBounds.Height));
			e.Graphics.FillRectangle(Brushes.DarkGreen, rectangle3);
			e.Graphics.DrawString("C", base.Font, Brushes.White, rectangle3, _format);
		}
		DrawMessageIndication(e.Graphics);
	}

	protected override void OnDoubleClick(EventArgs e)
	{
		base.OnDoubleClick(e);
		if (base.Control.Parent is NWLEditor nWLEditor)
		{
			nWLEditor.PrepareValue(this);
		}
	}
}
