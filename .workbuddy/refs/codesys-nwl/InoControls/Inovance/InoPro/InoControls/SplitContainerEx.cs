using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.ControlsContrib.Common;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class SplitContainerEx : SplitContainer
{
	private enum ArrowDirection
	{
		Left,
		Up,
		Right,
		Down
	}

	private enum ArrowState
	{
		Normal,
		Hot,
		Disabled
	}

	private bool _inPanel1;

	private bool _inPanel2;

	private bool _panel2Minimized;

	private double? _restoredSplitterRatio;

	private Control _restoreFocusAfterSplitterMove;

	private Rectangle Panel1ArrowArea
	{
		get
		{
			if (base.Orientation == Orientation.Horizontal)
			{
				return new Rectangle(base.Width / 2 - 16, base.SplitterDistance, 16, base.SplitterWidth);
			}
			return new Rectangle(base.SplitterDistance, base.Height / 2 - 16, base.SplitterDistance, 16);
		}
	}

	private ArrowDirection Panel1ArrowDirection
	{
		get
		{
			if (base.Orientation != 0)
			{
				return ArrowDirection.Left;
			}
			return ArrowDirection.Up;
		}
	}

	private Point Panel1ArrowPosition
	{
		get
		{
			Rectangle panel1ArrowArea = Panel1ArrowArea;
			return new Point(panel1ArrowArea.X + panel1ArrowArea.Width / 2, panel1ArrowArea.Top + panel1ArrowArea.Height / 2);
		}
	}

	private ArrowState Panel1ArrowState
	{
		get
		{
			if (Panel1Minimized)
			{
				return ArrowState.Disabled;
			}
			if (Panel1ArrowArea.Contains(PointToClient(Control.MousePosition)))
			{
				return ArrowState.Hot;
			}
			return ArrowState.Normal;
		}
	}

	public bool Panel1Minimized => base.SplitterDistance <= base.Panel1MinSize;

	private Rectangle Panel2ArrowArea
	{
		get
		{
			if (base.Orientation == Orientation.Horizontal)
			{
				return new Rectangle(base.Width / 2, base.SplitterDistance, 16, base.SplitterWidth);
			}
			return new Rectangle(base.SplitterDistance, base.Height / 2, base.SplitterDistance, 16);
		}
	}

	private ArrowDirection Panel2ArrowDirection
	{
		get
		{
			if (base.Orientation != 0)
			{
				return ArrowDirection.Right;
			}
			return ArrowDirection.Down;
		}
	}

	private Point Panel2ArrowPosition
	{
		get
		{
			Rectangle panel2ArrowArea = Panel2ArrowArea;
			return new Point(panel2ArrowArea.X + panel2ArrowArea.Width / 2, panel2ArrowArea.Top + panel2ArrowArea.Height / 2);
		}
	}

	private ArrowState Panel2ArrowState
	{
		get
		{
			if (Panel2Minimized)
			{
				return ArrowState.Disabled;
			}
			if (Panel2ArrowArea.Contains(PointToClient(Control.MousePosition)))
			{
				return ArrowState.Hot;
			}
			return ArrowState.Normal;
		}
	}

	public bool Panel2Minimized
	{
		get
		{
			if (base.Orientation == Orientation.Horizontal)
			{
				return base.SplitterDistance >= base.Height - base.Panel2MinSize - base.SplitterWidth;
			}
			return base.SplitterDistance >= base.Width - base.Panel2MinSize - base.SplitterWidth;
		}
	}

	public double RestoredSplitterRatio
	{
		get
		{
			if ((Panel1Minimized || Panel2Minimized) && _restoredSplitterRatio.HasValue)
			{
				return _restoredSplitterRatio.Value;
			}
			if (base.Height > 0)
			{
				return (double)base.SplitterDistance / (double)base.Height;
			}
			return 0.3;
		}
		set
		{
			_restoredSplitterRatio = value;
			if (!Panel1Minimized && !Panel2Minimized)
			{
				base.SplitterDistance = (int)(value * (double)base.Height);
			}
		}
	}

	public SplitContainerEx()
	{
		base.Panel1MinSize = 0;
		base.Panel2MinSize = 0;
		base.SplitterMoved += OnSplitterMoved;
		base.Panel1.Enter += OnPanel1Enter;
		base.Panel2.Enter += OnPanel2Enter;
	}

	private static void DrawArrow(Graphics g, ArrowDirection direction, Point position, ArrowState arrowState)
	{
		Point[] array = new Point[4];
		switch (direction)
		{
		case ArrowDirection.Left:
			array[0] = new Point(position.X - 2, position.Y);
			array[1] = new Point(position.X + 2, position.Y - 4);
			array[2] = new Point(position.X + 2, position.Y + 4);
			array[3] = array[0];
			break;
		case ArrowDirection.Up:
			array[0] = new Point(position.X, position.Y - 2);
			array[1] = new Point(position.X + 4, position.Y + 2);
			array[2] = new Point(position.X - 4, position.Y + 2);
			array[3] = array[0];
			break;
		case ArrowDirection.Right:
			array[0] = new Point(position.X + 2, position.Y);
			array[1] = new Point(position.X - 2, position.Y - 4);
			array[2] = new Point(position.X - 2, position.Y + 4);
			array[3] = array[0];
			break;
		case ArrowDirection.Down:
			array[0] = new Point(position.X, position.Y + 2);
			array[1] = new Point(position.X + 4, position.Y - 2);
			array[2] = new Point(position.X - 4, position.Y - 2);
			array[3] = array[0];
			break;
		default:
			array[0] = Point.Empty;
			array[1] = Point.Empty;
			array[2] = Point.Empty;
			array[3] = Point.Empty;
			break;
		}
		Color color;
		Color color2;
		switch (arrowState)
		{
		case ArrowState.Normal:
			color = SystemColors.ControlDarkDark;
			color2 = SystemColors.ControlDark;
			break;
		case ArrowState.Hot:
			color = ControlPaint.Dark(ColorHelper.GetVSNetSelectionColor());
			color2 = ColorHelper.GetVSNetSelectionColor();
			break;
		case ArrowState.Disabled:
			color = SystemColors.ControlDark;
			color2 = SystemColors.Control;
			break;
		default:
			color = SystemColors.Control;
			color2 = SystemColors.Control;
			break;
		}
		using SolidBrush brush = new SolidBrush(color2);
		using Pen pen = new Pen(color);
		g.FillPolygon(brush, array);
		g.DrawPolygon(pen, array);
	}

	public void MinimizePanel1()
	{
		if (base.Height > 0)
		{
			_restoredSplitterRatio = (double)base.SplitterDistance / (double)base.Height;
		}
		base.SplitterDistance = base.Panel1MinSize;
	}

	public void MinimizePanel2()
	{
		if (base.Height > 0)
		{
			_restoredSplitterRatio = (double)base.SplitterDistance / (double)base.Height;
		}
		if (base.Orientation == Orientation.Horizontal)
		{
			base.SplitterDistance = base.Height - base.Panel2MinSize;
		}
		else
		{
			base.SplitterDistance = base.Width - base.Panel2MinSize;
		}
		_panel2Minimized = true;
	}

	protected override void OnEnter(EventArgs e)
	{
		if (_inPanel1)
		{
			base.Panel1.Select();
		}
		else if (_inPanel2)
		{
			base.Panel2.Select();
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		_restoreFocusAfterSplitterMove = UIHelper.GetFirstFocusedUiElement<Control>();
		Point pt = PointToClient(Control.MousePosition);
		if (Panel1ArrowArea.Contains(pt))
		{
			if (Panel2Minimized)
			{
				RestorePanels();
			}
			else if (!Panel1Minimized)
			{
				MinimizePanel1();
			}
		}
		else if (Panel2ArrowArea.Contains(pt))
		{
			if (Panel1Minimized)
			{
				RestorePanels();
			}
			else if (!Panel2Minimized)
			{
				MinimizePanel2();
			}
		}
		else
		{
			base.OnMouseDown(e);
		}
	}

	protected override void OnMouseLeave(EventArgs e)
	{
		base.OnMouseLeave(e);
		Invalidate();
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		base.OnMouseMove(e);
		Invalidate();
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		base.OnMouseUp(e);
		if (_restoreFocusAfterSplitterMove != null)
		{
			_restoreFocusAfterSplitterMove.Focus();
			_restoreFocusAfterSplitterMove = null;
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		e.Graphics.FillRectangle(SystemBrushes.Control, new Rectangle(0, 0, base.Width, base.Height));
		using (Pen pen = new Pen(SystemColors.ControlDark, 0.1f))
		{
			Rectangle rect = new Rectangle(base.SplitterRectangle.X, base.SplitterRectangle.Y, base.SplitterRectangle.Width - 1, base.SplitterRectangle.Height - 1);
			e.Graphics.DrawRectangle(pen, rect);
		}
		DrawArrow(e.Graphics, Panel1ArrowDirection, Panel1ArrowPosition, Panel1ArrowState);
		DrawArrow(e.Graphics, Panel2ArrowDirection, Panel2ArrowPosition, Panel2ArrowState);
	}

	private void OnPanel1Enter(object sender, EventArgs e)
	{
		_inPanel1 = true;
		_inPanel2 = false;
	}

	private void OnPanel2Enter(object sender, EventArgs e)
	{
		_inPanel1 = false;
		_inPanel2 = true;
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		if (_panel2Minimized)
		{
			if (base.Orientation == Orientation.Horizontal)
			{
				base.SplitterDistance = base.Height - base.Panel2MinSize;
			}
			else
			{
				base.SplitterDistance = base.Width - base.Panel2MinSize;
			}
		}
		base.OnSizeChanged(e);
		Invalidate();
	}

	private void OnSplitterMoved(object sender, SplitterEventArgs e)
	{
		_panel2Minimized = Panel2Minimized;
	}

	public void RestorePanels()
	{
		if (Panel1Minimized || Panel2Minimized)
		{
			base.SplitterDistance = (int)(RestoredSplitterRatio * (double)base.Height);
		}
	}

	protected override void WndProc(ref Message msg)
	{
		base.WndProc(ref msg);
		if (msg.Msg == 32)
		{
			Point pt = PointToClient(Control.MousePosition);
			if ((Cursor.Current == Cursors.HSplit || Cursor.Current == Cursors.VSplit) && (Panel1ArrowArea.Contains(pt) || Panel2ArrowArea.Contains(pt)))
			{
				Cursor.Current = Cursors.Arrow;
			}
		}
	}
}
