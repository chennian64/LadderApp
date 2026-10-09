#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLExecutionControlCell : AbstractNWLBasicCell, IHasOnlineValue, INWLDragCell, INWLDropCell
{
	private INWLOnlineValue _online;

	private NWLTextCell _textCell;

	private bool _bReturn;

	private Size _triangleSize;

	private bool _bNegation;

	private int _ySpace;

	public bool Return => _bReturn;

	public bool Negation
	{
		get
		{
			return _bNegation;
		}
		set
		{
			_bNegation = value;
		}
	}

	public int VerticalSpace
	{
		get
		{
			return _ySpace;
		}
		set
		{
			_ySpace = value;
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(2, _ySpace - 2, base.Width - 2, base.Height - _ySpace);

	public Size TriangleSize
	{
		get
		{
			return _triangleSize;
		}
		set
		{
			_triangleSize = value;
		}
	}

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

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

	public Pos HiddenInsertion
	{
		get
		{
			return Pos.None;
		}
		set
		{
		}
	}

	public NWLExecutionControlCell(long nItemId, bool bReturn)
		: base(nItemId)
	{
		_bReturn = bReturn;
		if (!bReturn)
		{
			_textCell = new NWLTextCell();
			base.Cells.Add(_textCell);
		}
	}

	internal NWLTextCell GetTextCell()
	{
		return _textCell;
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		Size result;
		if (_bReturn)
		{
			result = measurementGraphics.MeasureString(base.Text, base.Font).ToSize();
			result.Width += 2 * (_triangleSize.Width + 4);
			result.Height += _ySpace + 4;
		}
		else
		{
			result = _textCell.GetPreferredSize(measurementGraphics);
			result.Width = Math.Max(result.Width, TriangleSize.Width * 2);
			result.Height = Math.Max(result.Height, TriangleSize.Height);
			result.Width += _triangleSize.Width + 4;
			result.Height += _ySpace + 2;
		}
		if (_bNegation)
		{
			result.Width += _triangleSize.Width;
		}
		return result;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = (base.Selected ? ControlPaint.Dark(color) : base.ForeColor);
		if (!(base.BackColor == Color.Transparent))
		{
			_ = base.ForeColor;
		}
		else
		{
			_ = Color.White;
		}
		_ = base.AbsoluteBounds.Top;
		_ = base.AbsoluteBounds.Height / 2;
		_ = base.AbsoluteBounds.Height / 2;
		int iWidth = 1;
		if (_online != null && _online.Valid)
		{
			uint? value = _online.Value;
			if (value.HasValue)
			{
				iWidth = 3;
				if (value == 0)
				{
					color2 = Color.Black;
					if (_bNegation)
					{
						color2 = Color.Blue;
					}
				}
				else
				{
					color2 = Color.Blue;
					if (_bNegation)
					{
						color2 = Color.Black;
					}
				}
			}
			else
			{
				color2 = Color.Gray;
			}
		}
		Pen anyPen = PaintObjects.GetAnyPen(color2, iWidth);
		PaintObjects.GetAnyPen(color2, 1);
		Pen anyPen2 = PaintObjects.GetAnyPen(Color.Black, 1);
		Brush brush;
		if (base.Selected)
		{
			brush = PaintObjects.GetBrush(color);
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-2 - _triangleSize.Width, -1);
			absoluteBounds.Offset(-_triangleSize.Width, 1);
			e.Graphics.FillRectangle(brush, absoluteBounds);
			if (!base.Focused)
			{
				e.Graphics.DrawRectangle(anyPen, absoluteBounds);
			}
		}
		else if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(-2 - _triangleSize.Width, -2);
			absoluteBounds2.Offset(-_triangleSize.Width, 1);
			e.Graphics.FillRectangle(Brushes.LightGray, absoluteBounds2);
		}
		brush = PaintObjects.GetBrush(color2);
		Brush brush2 = PaintObjects.GetBrush(Color.Black);
		Rectangle absoluteBounds3 = base.AbsoluteBounds;
		absoluteBounds3.Inflate(-2, -4);
		e.Graphics.DrawLine(PaintObjects.GetAnyPen(color2, iWidth), absoluteBounds3.Left - 2, absoluteBounds3.Bottom - _triangleSize.Height / 2, absoluteBounds3.Left + 1, absoluteBounds3.Bottom - _triangleSize.Height / 2);
		if (_bNegation)
		{
			Brush brush3 = PaintObjects.GetBrush(Color.White);
			int num = _triangleSize.Width + 1;
			e.Graphics.FillEllipse(brush3, absoluteBounds3.Left, absoluteBounds3.Bottom - _triangleSize.Height / 2 - num / 2, num, num);
			e.Graphics.DrawEllipse(Pens.Black, absoluteBounds3.Left, absoluteBounds3.Bottom - _triangleSize.Height / 2 - num / 2, num, num);
			absoluteBounds3.X += _triangleSize.Width + 2;
			absoluteBounds3.Width -= _triangleSize.Width + 2;
		}
		if (_bReturn)
		{
			Point[] array = new Point[3];
			array[0].X = absoluteBounds3.Left;
			array[0].Y = absoluteBounds3.Bottom - _triangleSize.Height / 2;
			array[1].X = absoluteBounds3.Left + _triangleSize.Width;
			array[1].Y = absoluteBounds3.Bottom;
			array[2].X = absoluteBounds3.Left + _triangleSize.Width;
			array[2].Y = absoluteBounds3.Bottom - _triangleSize.Height;
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(anyPen2, array);
			array[0].X = absoluteBounds3.Right - 2 * _triangleSize.Width - 1;
			array[0].Y = absoluteBounds3.Bottom - _triangleSize.Height / 2;
			array[1].X = absoluteBounds3.Right - 3 * _triangleSize.Width - 1;
			array[1].Y = absoluteBounds3.Bottom;
			array[2].X = absoluteBounds3.Right - 3 * _triangleSize.Width - 1;
			array[2].Y = absoluteBounds3.Bottom - _triangleSize.Height;
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(anyPen2, array);
			e.Graphics.DrawString(base.Text, base.Font, brush2, absoluteBounds3.Left + _triangleSize.Width + 1, base.AbsoluteBounds.Top + _ySpace);
		}
		else
		{
			Point[] array2 = new Point[3];
			array2[0].X = absoluteBounds3.Left + _triangleSize.Width;
			array2[0].Y = absoluteBounds3.Bottom - _triangleSize.Height / 2;
			array2[1].X = absoluteBounds3.Left;
			array2[1].Y = absoluteBounds3.Bottom;
			array2[2].X = absoluteBounds3.Left;
			array2[2].Y = absoluteBounds3.Bottom - _triangleSize.Height;
			e.Graphics.FillPolygon(brush, array2);
			e.Graphics.DrawPolygon(anyPen2, array2);
		}
		Color color3 = Color.Transparent;
		if (_bAdded)
		{
			color3 = base.Adapter.ColorAdded;
		}
		else if (_bInserted)
		{
			color3 = base.Adapter.ColorInserted;
		}
		else if (_bDeleted)
		{
			color3 = base.Adapter.ColorDeleted;
		}
		else if (_bChanged)
		{
			color3 = base.Adapter.ColorChanged;
		}
		else if (_bAccepted)
		{
			color3 = Color.Gold;
		}
		if (color3 != Color.Transparent)
		{
			Rectangle absoluteBounds4 = base.AbsoluteBounds;
			absoluteBounds4.Inflate(-_triangleSize.Width, -1);
			absoluteBounds4.Offset(-_triangleSize.Width, 1);
			e.Graphics.DrawRectangle(PaintObjects.GetThickPen(color3), absoluteBounds4);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds5 = base.AbsoluteBounds;
			absoluteBounds5.Inflate(-1 - _triangleSize.Width, -1);
			absoluteBounds5.Offset(-_triangleSize.Width, 1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds5, color2, color);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out var _))
		{
			return Pos.Up;
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null)
		{
			if (o is IToolBoxItem)
			{
				IToolBoxItem val = (IToolBoxItem)((o is IToolBoxItem) ? o : null);
				if (val == NWLToolBoxItem.Assignment || val == NWLToolBoxItem.Coil || val == NWLToolBoxItem.CoilSet || val == NWLToolBoxItem.CoilReset || val == NWLToolBoxItem.Return || val == NWLToolBoxItem.Jump)
				{
					return true;
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTree val2 = (IBoxTree)((o is IBoxTree) ? o : null);
				if (val2 is IBoxTreeOperand)
				{
					IBoxTreeOperand val3 = (IBoxTreeOperand)(object)((val2 is IBoxTreeOperand) ? val2 : null);
					if (pos == Pos.Up && val3 != null && string.Compare(val3.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
					{
						return true;
					}
				}
			}
			else if (o is IOperand && pos == Pos.Up)
			{
				return true;
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			Rectangle r;
			bool num = Contains(Pos.Up, dropPoint, out r);
			int num2 = r.Width / 2 - 1;
			if (num)
			{
				num2++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num)
			{
				array[0].X--;
			}
			array[0].Y = r.Bottom;
			array[1].X = array[0].X + num2;
			array[1].Y = array[0].Y - 2 * num2;
			array[2].X = array[1].X + num2;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num)
			{
				brush = Brushes.LightGreen;
				num2--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		if (position == Pos.Up)
		{
			int num = TriangleSize.Height / 4 + 1;
			_ = TriangleSize.Width / 4;
			r = new Rectangle(base.AbsoluteBounds.Right - 2 * num, base.AbsoluteBounds.Top, 2 * num, 2 * num);
			return r.Contains(p);
		}
		r = default(Rectangle);
		return false;
	}

	public bool CanBeginDrag(Point p)
	{
		return base.AbsoluteBounds.Contains(p);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.DeletedBefore)
		{
			DrawDeleteMark(e.Graphics, new Point(base.AbsoluteBounds.Left - 3, base.AbsoluteBounds.Top - TriangleSize.Height / 2));
		}
		if (base.DeletedAfter)
		{
			DrawDeleteMark(e.Graphics, new Point(base.AbsoluteBounds.Left - 3, base.AbsoluteBounds.Bottom + TriangleSize.Height / 2));
		}
	}

	private void DrawDeleteMark(Graphics g, Point p)
	{
		Pen thickPen = PaintObjects.GetThickPen(NWLOptions.Deleted);
		Rectangle rect = new Rectangle(p, new Size(TriangleSize.Width, TriangleSize.Width));
		rect.Inflate(2, 2);
		g.DrawRectangle(thickPen, rect);
		thickPen = PaintObjects.GetPen(NWLOptions.Deleted);
		g.DrawLine(thickPen, rect.Left, rect.Top, rect.Right, rect.Bottom);
		g.DrawLine(thickPen, rect.Right, rect.Top, rect.Left, rect.Bottom);
	}
}
