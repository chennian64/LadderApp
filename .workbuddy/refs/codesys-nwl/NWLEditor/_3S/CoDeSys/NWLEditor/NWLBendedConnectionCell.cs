using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLBendedConnectionCell : AbstractNWLCell, IHasOnlineValue
{
	private int _yLevel;

	private int _xWidth;

	private int _yHeight;

	private int _xHead;

	private int _xTail;

	private INWLOnlineValue _online;

	private bool _bArrow;

	public override Rectangle DisplayRectangle => Rectangle.Empty;

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	public bool Arrow
	{
		get
		{
			return _bArrow;
		}
		set
		{
			_bArrow = value;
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

	public NWLBendedConnectionCell()
	{
	}

	public NWLBendedConnectionCell(long lItemId)
		: base(lItemId)
	{
	}

	public void SetSize(int xWidth, int xHead, int xTail, int yHeight, int yLevel)
	{
		_xWidth = xWidth;
		_xHead = xHead;
		_xTail = xTail;
		_yHeight = yHeight;
		_yLevel = yLevel;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.Blue : base.ForeColor);
		_ = base.BackColor;
		bool flag = false;
		if (_online != null && _online.Valid && _online.Type == NWLOnlineValueType.typeBool)
		{
			uint? value = _online.Value;
			if (value.HasValue)
			{
				flag = true;
				if (_online.FlowState == FlowControlState.FlowNotReached)
				{
					color = Color.Gray;
				}
				else if (_online.FlowState == FlowControlState.Monitored || _online.FlowState == FlowControlState.FlowReached)
				{
					color = ((value != 0) ? Color.Blue : Color.Black);
				}
			}
			else
			{
				flag = false;
				color = Color.Gray;
			}
		}
		if (_online != null && _online.WiredOr != null && _online.WiredOr.Valid && _online.WiredOr.Type == NWLOnlineValueType.typeBool)
		{
			uint? value2 = _online.WiredOr.Value;
			if (value2.HasValue && value2 != 0)
			{
				flag = true;
				color = Color.Blue;
			}
		}
		Pen pen = PaintObjects.GetPen(color);
		if (flag)
		{
			pen = PaintObjects.GetThickPen(color);
			pen.LineJoin = LineJoin.Miter;
		}
		Brush brush = PaintObjects.GetBrush(color);
		Point[] points = new Point[10]
		{
			new Point(base.AbsoluteBounds.Left + _xWidth - _xHead, base.AbsoluteBounds.Top),
			new Point(base.AbsoluteBounds.Left + _xWidth, base.AbsoluteBounds.Top),
			new Point(base.AbsoluteBounds.Left + _xWidth, base.AbsoluteBounds.Top),
			new Point(base.AbsoluteBounds.Left + _xWidth, base.AbsoluteBounds.Top + _yLevel),
			new Point(base.AbsoluteBounds.Left + _xWidth, base.AbsoluteBounds.Top + _yLevel),
			new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + _yLevel),
			new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + _yLevel),
			new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + _yHeight),
			new Point(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + _yHeight),
			new Point(base.AbsoluteBounds.Left + _xTail, base.AbsoluteBounds.Top + _yHeight)
		};
		e.Graphics.DrawLines(pen, points);
		if (_bArrow)
		{
			Point[] array = new Point[3];
			pen = PaintObjects.GetPen(color);
			array[0].X = base.AbsoluteBounds.Left + _xWidth / 2 - 2;
			array[0].Y = base.AbsoluteBounds.Top + _yLevel;
			array[1].X = array[0].X + 4;
			array[1].Y = array[0].Y - 4;
			array[2].X = array[1].X;
			array[2].Y = array[0].Y + 4;
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(pen, array);
		}
	}
}
