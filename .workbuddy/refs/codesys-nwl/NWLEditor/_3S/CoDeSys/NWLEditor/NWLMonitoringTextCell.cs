using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLMonitoringTextCell : NWLTextCell, IHasOnlineValue
{
	private object _objPrepared;

	private bool _bILAccu;

	private INWLOnlineValue _online;

	private NWLContactCell _relatedContact;

	private bool _bShortened;

	private char _cModifier;

	public bool Shortened
	{
		get
		{
			return _bShortened;
		}
		set
		{
			_bShortened = value;
		}
	}

	public char ContactModifier
	{
		get
		{
			return _cModifier;
		}
		set
		{
			_cModifier = value;
		}
	}

	public Size SizeOriginal { get; set; }

	public bool Forced { get; set; }

	public bool Constant { get; set; }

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

	public NWLContactCell RelatedContact
	{
		get
		{
			return _relatedContact;
		}
		set
		{
			_relatedContact = value;
		}
	}

	internal bool ILAccu
	{
		get
		{
			return _bILAccu;
		}
		set
		{
			_bILAccu = value;
		}
	}

	public override bool Editable
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public NWLAuxMonitoringTextCell AuxMonitoringCell { get; set; }

	public bool ReachedOnly { get; set; }

	public NWLMonitoringTextCell(INWLOnlineValue onlineValue)
	{
		_online = onlineValue;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		Color foreColor = base.ForeColor;
		Color color = ControlPaint.Dark(base.BackColor);
		Color color2 = ControlPaint.Dark(base.BackColor);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (foreColor == Color.Red || foreColor == Color.Cyan)
		{
			color = foreColor;
		}
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
		}
		Brush brush = PaintObjects.GetBrush(foreColor);
		e.Graphics.FillRectangle(PaintObjects.GetBrush(base.BackColor), absoluteBounds);
		Pen pen = PaintObjects.GetPen(color);
		e.Graphics.DrawRectangle(pen, absoluteBounds);
		if (AuxMonitoringCell == null)
		{
			if (Forced)
			{
				Rectangle rectangle = new Rectangle(new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top), new Size(absoluteBounds.Height, absoluteBounds.Height));
				e.Graphics.FillRectangle(Brushes.DarkRed, rectangle);
				e.Graphics.DrawString("F", base.Font, Brushes.White, rectangle, _format);
			}
			else if (Constant)
			{
				Rectangle rectangle2 = new Rectangle(new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top), new Size(absoluteBounds.Height, absoluteBounds.Height));
				e.Graphics.FillRectangle(Brushes.DarkGreen, rectangle2);
				e.Graphics.DrawString("C", base.Font, Brushes.White, rectangle2, _format);
			}
		}
		Rectangle rectangle3 = absoluteBounds;
		string s = (ReachedOnly ? string.Empty : base.Text);
		e.Graphics.DrawString(s, base.Font, brush, rectangle3, _format);
		if (_cModifier != 0)
		{
			Size size = e.Graphics.MeasureString("R", base.Font).ToSize();
			Rectangle rectangle4 = absoluteBounds;
			rectangle4.X = (absoluteBounds.Left + absoluteBounds.Right - absoluteBounds.Height) / 2;
			rectangle4.Width = absoluteBounds.Height;
			rectangle4.Inflate(-1, -1);
			rectangle4.Width -= size.Width;
			rectangle4.Height -= size.Height;
			Point point = new Point((rectangle4.Left + rectangle4.Right + 1) / 2, (rectangle4.Top + rectangle4.Bottom + 1) / 2);
			if (base.BackColor == Color.Blue || base.BackColor == Color.Black)
			{
				color2 = Color.White;
			}
			else if (base.BackColor == Color.White)
			{
				color2 = Color.Black;
			}
			if (_cModifier == '/')
			{
				Pen pen2 = PaintObjects.GetPen(color2);
				e.Graphics.DrawLine(pen2, absoluteBounds.Left, absoluteBounds.Bottom, absoluteBounds.Right, absoluteBounds.Top);
			}
			else
			{
				using Brush brush2 = new SolidBrush(color2);
				e.Graphics.DrawString(_cModifier.ToString(), base.Font, brush2, point);
			}
		}
		if (_bShortened)
		{
			Point[] array = new Point[3];
			int num = absoluteBounds.Top + absoluteBounds.Height / 2 + 1;
			int y = num - 4;
			int y2 = num + 4;
			int num2 = absoluteBounds.Right - 6;
			int x = num2 + 4;
			array[0].X = num2;
			array[0].Y = y;
			array[1].X = x;
			array[1].Y = num;
			array[2].X = num2;
			array[2].Y = y2;
			e.Graphics.FillPolygon(PaintObjects.GetBrush(color), array);
		}
		DrawMessageIndication(e.Graphics);
	}

	internal void Register(MonitoringHelper monitor)
	{
		if (_online != null)
		{
			if (_online is NWLVarRefOnlineValue)
			{
				monitor.AddMonitorVariable((_online as NWLVarRefOnlineValue).OnlineVarRef, this);
			}
			else if (_online is NWLNegatedOnlineValue && (_online as NWLNegatedOnlineValue).OriginalValue is NWLVarRefOnlineValue)
			{
				monitor.AddMonitorVariable(((_online as NWLNegatedOnlineValue).OriginalValue as NWLVarRefOnlineValue).OnlineVarRef, this);
			}
		}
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
