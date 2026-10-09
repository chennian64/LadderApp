using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLConnectionCell : AbstractNWLCell, IHasOnlineValue
{
	private int _iVerticalPos;

	private bool _bInterconnectionPointStart;

	private bool _bInterconnectionPointEnd;

	private bool _bNonMovable;

	private Point _pPeg = Point.Empty;

	private LList<PageBreakLabel> _pageBreakLabels = new LList<PageBreakLabel>();

	private INWLOnlineValue _online;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	public int VerticalLinePos
	{
		get
		{
			return _iVerticalPos;
		}
		set
		{
			_iVerticalPos = value;
		}
	}

	public bool InterconnectionPointStart
	{
		get
		{
			return _bInterconnectionPointStart;
		}
		set
		{
			_bInterconnectionPointStart = value;
		}
	}

	public bool InterconnectionPointEnd
	{
		get
		{
			return _bInterconnectionPointEnd;
		}
		set
		{
			_bInterconnectionPointEnd = value;
		}
	}

	public bool NonMovable
	{
		get
		{
			return _bNonMovable;
		}
		set
		{
			_bNonMovable = value;
		}
	}

	public Point Peg
	{
		get
		{
			return _pPeg;
		}
		set
		{
			_pPeg = value;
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

	public NWLConnectionCell(long nItemId)
		: base(nItemId)
	{
	}

	public NWLConnectionCell()
	{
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
		if (base.BackColor != Color.Transparent && !flag)
		{
			Pen pen = PaintObjects.GetPen(base.BackColor);
			if (base.Width != 0)
			{
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + 1, base.AbsoluteBounds.Top - 1, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Top - 1);
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Bottom - 1, base.AbsoluteBounds.Right - 1, base.AbsoluteBounds.Bottom - 1);
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + 1, base.AbsoluteBounds.Top + 1, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Top + 1);
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Bottom + 1, base.AbsoluteBounds.Right - 1, base.AbsoluteBounds.Bottom + 1);
			}
			if (base.BackColor != Color.White && base.Height != 0)
			{
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + _iVerticalPos - 1, base.AbsoluteBounds.Top + 1, base.AbsoluteBounds.Left + _iVerticalPos - 1, base.AbsoluteBounds.Bottom - 1);
				e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Top + 1, base.AbsoluteBounds.Left + _iVerticalPos + 1, base.AbsoluteBounds.Bottom - 1);
			}
		}
		Pen pen2 = PaintObjects.GetPen(color);
		if (base.Tag is string)
		{
			string text = ((string)base.Tag).Substring(0, 1);
			int num = (flag ? 3 : ((!(text == "P")) ? 1 : 2));
			int num2 = base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2;
			for (int i = 0; i < num; i++)
			{
				e.Graphics.DrawLine(pen2, num2 - num / 2 + i, base.AbsoluteBounds.Top, num2 - num / 2 + i, base.AbsoluteBounds.Bottom);
			}
		}
		else if (!base.Size.IsEmpty)
		{
			int num3 = ((!flag) ? 1 : 3);
			int num4 = 0;
			if (num3 > 2)
			{
				num4 = -1;
			}
			for (int j = num4; j < num4 + num3; j++)
			{
				e.Graphics.DrawLine(pen2, base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + j, base.AbsoluteBounds.Left + _iVerticalPos + j, base.AbsoluteBounds.Top + j);
				e.Graphics.DrawLine(pen2, base.AbsoluteBounds.Left + _iVerticalPos + j, base.AbsoluteBounds.Top, base.AbsoluteBounds.Left + _iVerticalPos + j, base.AbsoluteBounds.Bottom);
				e.Graphics.DrawLine(pen2, base.AbsoluteBounds.Left + _iVerticalPos + j, base.AbsoluteBounds.Bottom + j, base.AbsoluteBounds.Right, base.AbsoluteBounds.Bottom + j);
			}
		}
		if (!_pPeg.IsEmpty && !flag)
		{
			e.Graphics.FillRectangle(Brushes.Black, new Rectangle(new Point(base.AbsoluteBounds.X + _pPeg.X, base.AbsoluteBounds.Y + _pPeg.Y), new Size(3, 3)));
		}
		Brush white = Brushes.White;
		Brush darkGray = Brushes.DarkGray;
		using (Font font = new Font("Arial", 6f))
		{
			for (int k = 0; k < _pageBreakLabels.Count; k++)
			{
				string stLabel = _pageBreakLabels[k]._stLabel;
				int iPosition = _pageBreakLabels[k]._iPosition;
				int num5 = ((VerticalLinePos == 0 || base.AbsoluteBounds.Left + VerticalLinePos >= iPosition) ? base.AbsoluteBounds.Top : base.AbsoluteBounds.Bottom);
				SizeF sizeF = e.Graphics.MeasureString(stLabel, font);
				int num6 = (int)sizeF.Height;
				int num7 = (int)sizeF.Width;
				e.Graphics.FillRectangle(darkGray, iPosition - num7 - num6, (int)((double)num5 - (double)num6 * 1.5), num7, num6);
				Point[] array = new Point[3];
				array[0].X = iPosition - num6;
				array[0].Y = (int)((double)num5 - (double)num6 * 1.5);
				array[1].X = (int)((double)iPosition - (double)num6 * 0.5);
				array[1].Y = (int)((float)num5 - sizeF.Height);
				array[2].X = iPosition - num6;
				array[2].Y = (int)((double)num5 - (double)num6 * 0.5);
				e.Graphics.FillPolygon(darkGray, array);
				Point point = new Point(iPosition - num7 - num6, (int)((double)num5 - (double)num6 * 1.5));
				e.Graphics.DrawString(stLabel, font, white, point);
				e.Graphics.FillRectangle(darkGray, iPosition + num6, (float)num5 - (float)num6 * 1.5f, num7, num6);
				array[0].X = iPosition + num6;
				array[0].Y = (int)((double)num5 - (double)num6 * 1.5);
				array[1].X = (int)((double)iPosition + (double)num6 * 0.5);
				array[1].Y = (int)((float)num5 - sizeF.Height);
				array[2].X = iPosition + num6;
				array[2].Y = (int)((double)num5 - (double)num6 * 0.5);
				e.Graphics.FillPolygon(darkGray, array);
				point.X = iPosition + num6;
				point.Y = num5 - (int)(sizeF.Height * 1.5f);
				e.Graphics.DrawString(stLabel, font, white, point);
			}
		}
		if (_bInterconnectionPointStart || _bInterconnectionPointEnd)
		{
			Brush brush = PaintObjects.GetBrush(color);
			if (_bInterconnectionPointEnd)
			{
				e.Graphics.FillRectangle(brush, base.AbsoluteBounds.Right - 1, base.AbsoluteBounds.Bottom - 1, 3, 3);
			}
			if (_bInterconnectionPointStart)
			{
				e.Graphics.FillRectangle(brush, base.AbsoluteBounds.Left - 1, base.AbsoluteBounds.Top - 1, 3, 3);
			}
		}
	}

	public void AddPageBreakLabel(PageBreakLabel pBL)
	{
		_pageBreakLabels.Add(pBL);
	}
}
