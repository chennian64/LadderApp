#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLConnectorCell : AbstractNWLBasicCell, IHasOnlineValue, INWLDropCell
{
	private bool _bNonMovable;

	private Accepts _drop;

	private bool? _bBoolean;

	protected bool _bCanDelete;

	protected INWLOnlineValue _online;

	protected uint? _cellValue;

	protected bool _bInput = true;

	protected int _nIndex;

	private Rectangle _rectModifier = Rectangle.Empty;

	private bool _bStartPoint;

	private bool _bPossibleEndPoint;

	public virtual bool CanDelete
	{
		get
		{
			return _bCanDelete;
		}
		set
		{
			_bCanDelete = value;
		}
	}

	public Accepts Accepts
	{
		get
		{
			return _drop;
		}
		set
		{
			_drop = value;
		}
	}

	public bool AcceptsOperand
	{
		get
		{
			return (_drop & Accepts.Operand) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Operand;
			}
			else
			{
				_drop &= ~Accepts.Operand;
			}
		}
	}

	public bool AcceptsContact
	{
		get
		{
			return (_drop & Accepts.Contact) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Contact;
			}
			else
			{
				_drop &= ~Accepts.Contact;
			}
		}
	}

	public bool AcceptsBox
	{
		get
		{
			return (_drop & Accepts.Box) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Box;
			}
			else
			{
				_drop &= ~Accepts.Box;
			}
		}
	}

	public bool AcceptsBranch
	{
		get
		{
			return (_drop & Accepts.Branch) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Branch;
			}
			else
			{
				_drop &= ~Accepts.Branch;
			}
		}
	}

	public bool AcceptsJump
	{
		get
		{
			return (_drop & Accepts.Jump) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Jump;
			}
			else
			{
				_drop &= ~Accepts.Jump;
			}
		}
	}

	public bool AcceptsReturn
	{
		get
		{
			return (_drop & Accepts.Return) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Return;
			}
			else
			{
				_drop &= ~Accepts.Return;
			}
		}
	}

	public bool AcceptsAssignment
	{
		get
		{
			return (_drop & Accepts.Assign) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Assign;
			}
			else
			{
				_drop &= ~Accepts.Assign;
			}
		}
	}

	public bool AcceptsCoil
	{
		get
		{
			return (_drop & Accepts.Coil) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.Coil;
			}
			else
			{
				_drop &= ~Accepts.Coil;
			}
		}
	}

	public bool AcceptsBranchStart
	{
		get
		{
			return (_drop & Accepts.BranchStart) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.BranchStart;
			}
			else
			{
				_drop &= ~Accepts.BranchStart;
			}
		}
	}

	public bool AcceptsBranchEnd
	{
		get
		{
			return (_drop & Accepts.BranchEnd) > Accepts.None;
		}
		set
		{
			if (value)
			{
				_drop |= Accepts.BranchEnd;
			}
			else
			{
				_drop &= ~Accepts.BranchEnd;
			}
		}
	}

	public int Index => _nIndex;

	public bool Input => _bInput;

	public bool Negation { get; set; }

	public bool Set { get; set; }

	public bool Rtrig { get; set; }

	public bool Ftrig { get; set; }

	public bool StartPoint
	{
		get
		{
			return _bStartPoint;
		}
		set
		{
			_bStartPoint = value;
		}
	}

	public bool PossibleEndPoint
	{
		get
		{
			return _bPossibleEndPoint;
		}
		set
		{
			_bPossibleEndPoint = value;
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect
	{
		get
		{
			if (_bDeleted || _bAdded || _bChanged)
			{
				return false;
			}
			return true;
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

	public bool? Boolean
	{
		get
		{
			return _bBoolean;
		}
		set
		{
			_bBoolean = value;
		}
	}

	public Rectangle ModifierRectangle
	{
		get
		{
			return _rectModifier;
		}
		set
		{
			_rectModifier = value;
		}
	}

	public AbstractNWLConnectorCell()
	{
	}

	public AbstractNWLConnectorCell(long nItemId)
		: base(nItemId)
	{
	}

	public AbstractNWLConnectorCell(long nItemId, bool bInput, int nIndex)
		: base(nItemId)
	{
		_bInput = bInput;
		_nIndex = nIndex;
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
		int num = base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2;
		_ = base.AbsoluteBounds.Height / 2;
		int iWidth = 1;
		if (_online != null && _online.Valid)
		{
			_cellValue = _online.Value;
			if (_cellValue.HasValue)
			{
				iWidth = 1;
				if (_online.Type == NWLOnlineValueType.typeBool)
				{
					iWidth = 3;
				}
				if (_online.FlowState == FlowControlState.FlowNotReached)
				{
					color2 = Color.Gray;
				}
				else if (_online.FlowState == FlowControlState.Monitored || _online.FlowState == FlowControlState.FlowReached)
				{
					color2 = ((_cellValue != 0) ? Color.Blue : Color.Black);
				}
			}
			else
			{
				color2 = Color.Gray;
			}
		}
		else
		{
			_cellValue = null;
		}
		Pen anyPen = PaintObjects.GetAnyPen(color2, iWidth);
		PaintObjects.GetAnyPen(color2, 1);
		bool bHover = false;
		if (base.Selected)
		{
			Brush brush = PaintObjects.GetBrush(color);
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-1, -1);
			e.Graphics.FillRectangle(brush, absoluteBounds);
			if (!base.Focused)
			{
				e.Graphics.DrawRectangle(anyPen, absoluteBounds);
			}
		}
		else if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			bHover = true;
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			if (!_bPossibleEndPoint && !_bStartPoint)
			{
				e.Graphics.FillRectangle(Brushes.LightGray, absoluteBounds2);
			}
		}
		if (StartPoint)
		{
			DrawStartPoint(e, bHover);
		}
		else if (PossibleEndPoint)
		{
			DrawPossibleEndPoint(e, bHover);
		}
		e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left, num, base.AbsoluteBounds.Right, num);
		if (base.BackColor != Color.Transparent && !Negation && !Ftrig && !Rtrig && !Set)
		{
			Pen pen = PaintObjects.GetPen(base.BackColor);
			e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2 - 1, base.AbsoluteBounds.Right, base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2 - 1);
			e.Graphics.DrawLine(pen, base.AbsoluteBounds.Left, base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2 + 1, base.AbsoluteBounds.Right, base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2 + 1);
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = (base.Selected ? ControlPaint.Dark(color) : base.ForeColor);
		Color color3 = ((base.BackColor == Color.Transparent) ? Color.White : base.ForeColor);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Pen anyPen = PaintObjects.GetAnyPen(color2, 1);
		int num = absoluteBounds.Top + absoluteBounds.Height / 2;
		int num2 = absoluteBounds.Height / 2;
		Rectangle rectangle = absoluteBounds;
		rectangle.Offset(_rectModifier.Location);
		if (!_rectModifier.Size.IsEmpty)
		{
			rectangle.Size = _rectModifier.Size;
		}
		if (Negation)
		{
			Brush brush = PaintObjects.GetBrush(color3);
			Rectangle rect = new Rectangle(rectangle.Left, num - num2 / 2 - 1, num2 + 1, num2 + 1);
			e.Graphics.FillEllipse(brush, rect);
			e.Graphics.DrawEllipse(Pens.Black, rect);
		}
		if (Set)
		{
			Brush brush2 = PaintObjects.GetBrush(color3);
			e.Graphics.FillRectangle(brush2, rectangle);
			e.Graphics.DrawRectangle(Pens.Black, rectangle);
			Rectangle rectangle2 = rectangle;
			rectangle2.X++;
			rectangle2.Width--;
			StringFormat stringFormat = new StringFormat(StringFormat.GenericDefault);
			stringFormat.Alignment = StringAlignment.Center;
			e.Graphics.DrawString(Negation ? "R" : "S", base.Font, Brushes.Black, rectangle2, stringFormat);
		}
		else if (Rtrig)
		{
			Point[] array = new Point[3];
			int num3 = 1;
			array[0].X = rectangle.Left + num3;
			array[0].Y = num + num2;
			array[1].X = rectangle.Left + num3;
			array[1].Y = num - num2;
			array[2].X = rectangle.Left + num3 + num2;
			array[2].Y = num;
			Brush brush3 = PaintObjects.GetBrush(color3);
			e.Graphics.DrawLine(anyPen, rectangle.Left, num, rectangle.Right, num);
			e.Graphics.FillPolygon(brush3, array);
			e.Graphics.DrawPolygon(anyPen, array);
		}
		else if (Ftrig)
		{
			Point[] array2 = new Point[3];
			int num4 = 1;
			array2[0].X = rectangle.Right - num4;
			array2[0].Y = num + num2;
			array2[1].X = rectangle.Right - num4;
			array2[1].Y = num - num2;
			array2[2].X = rectangle.Right - num4 - num2;
			array2[2].Y = num;
			Brush brush4 = PaintObjects.GetBrush(color3);
			e.Graphics.DrawLine(anyPen, rectangle.Left, num, rectangle.Right, num);
			e.Graphics.FillPolygon(brush4, array2);
			e.Graphics.DrawPolygon(anyPen, array2);
		}
		if (_bDeleted || _bDeletedBefore || _bDeletedAfter)
		{
			Rectangle r = rectangle;
			r.Inflate(-1, -1);
			DrawDeleteMark(e.Graphics, r);
		}
		else if (_bChanged)
		{
			Rectangle rect2 = rectangle;
			rect2.Inflate(-1, -1);
			Pen mediumPen = PaintObjects.GetMediumPen(Color.Red);
			e.Graphics.DrawRectangle(mediumPen, rect2);
		}
		else if (_bAdded)
		{
			Rectangle rect3 = rectangle;
			rect3.Inflate(-1, -1);
			Pen mediumPen2 = PaintObjects.GetMediumPen(Color.Green);
			e.Graphics.DrawRectangle(mediumPen2, rect3);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds2, color2, color);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	private void DrawDeleteMark(Graphics g, Rectangle r)
	{
		Color color = Color.Blue;
		Pen pen = PaintObjects.GetMediumPen(color);
		if (base.Adapter != null)
		{
			color = base.Adapter.ColorDeleted;
			if (Ad.IsSafetyEditor)
			{
				r.Inflate(2, 2);
				pen = PaintObjects.GetThickPen(color);
			}
		}
		g.DrawRectangle(pen, r);
		pen = PaintObjects.GetPen(color);
		g.DrawLine(pen, r.Left, r.Top, r.Right, r.Bottom);
		g.DrawLine(pen, r.Right, r.Top, r.Left, r.Bottom);
	}

	public virtual Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(objectToDrop, Pos.Left) && Contains(Pos.Left, p, out var r))
		{
			return Pos.Left;
		}
		if (AcceptDropAt(objectToDrop, Pos.Right) && Contains(Pos.Right, p, out r))
		{
			return Pos.Right;
		}
		if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out r))
		{
			return Pos.Up;
		}
		if (AcceptDropAt(objectToDrop, Pos.Down) && Contains(Pos.Down, p, out r))
		{
			return Pos.Down;
		}
		if (AcceptDropAt(objectToDrop, Pos.Inside) && Contains(Pos.Inside, p, out r))
		{
			return Pos.Inside;
		}
		return Pos.None;
	}

	public abstract bool AcceptDropAt(object o, Pos pos);

	public virtual void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		int num = base.AbsoluteBounds.Height / 4 + 2;
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.Left))
		{
			bool num2 = Contains(Pos.Left, dropPoint, out r);
			if (num2)
			{
				num++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num2)
			{
				array[0].X--;
			}
			array[0].Y = r.Top + r.Height / 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y - num;
			array[2].X = array[1].X;
			array[2].Y = array[0].Y + num;
			Color color = Color.LightGray;
			if (num2)
			{
				color = Color.LightGreen;
				num--;
			}
			Brush brush = PaintObjects.GetBrush(color);
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Right))
		{
			bool num3 = Contains(Pos.Right, dropPoint, out r);
			if (num3)
			{
				num++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Right - 1;
			if (num3)
			{
				array[0].X++;
			}
			array[0].Y = r.Top + r.Height / 2;
			array[1].X = array[0].X - num;
			array[1].Y = array[0].Y - num;
			array[2].X = array[1].X;
			array[2].Y = array[0].Y + num;
			Color color2 = Color.LightGray;
			if (num3)
			{
				color2 = Color.LightGreen;
				num--;
			}
			Brush brush2 = PaintObjects.GetBrush(color2);
			e.Graphics.FillPolygon(brush2, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			num = base.AbsoluteBounds.Height / 6 + 1;
			bool num4 = Contains(Pos.Up, dropPoint, out r);
			if (num4)
			{
				num++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left + 2;
			if (num4)
			{
				array[0].X--;
			}
			array[0].Y = r.Bottom - 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y - 2 * num;
			array[2].X = array[1].X + num;
			array[2].Y = array[0].Y;
			Brush brush3 = Brushes.LightGray;
			if (num4)
			{
				brush3 = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush3, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Down))
		{
			num = base.AbsoluteBounds.Height / 6 + 1;
			bool num5 = Contains(Pos.Down, dropPoint, out r);
			if (num5)
			{
				num++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left + 2;
			if (num5)
			{
				array[0].X--;
			}
			array[0].Y = r.Top + 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y + 2 * num;
			array[2].X = array[1].X + num;
			array[2].Y = array[0].Y;
			Brush brush4 = Brushes.LightGray;
			if (num5)
			{
				brush4 = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush4, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			num = base.AbsoluteBounds.Height / 4 + 1;
			bool num6 = Contains(Pos.Inside, dropPoint, out r);
			if (num6)
			{
				num++;
			}
			Point[] array = new Point[4];
			array[0].X = r.Left;
			if (num6)
			{
				array[0].X--;
			}
			array[0].Y = r.Top + r.Height / 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y - num;
			array[2].X = array[1].X + num;
			array[2].Y = array[0].Y;
			array[3].X = array[1].X;
			array[3].Y = array[0].Y + num;
			Color color3 = Color.LightGray;
			if (num6)
			{
				color3 = Color.LightGreen;
			}
			Brush brush5 = PaintObjects.GetBrush(color3);
			e.Graphics.FillPolygon(brush5, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
	}

	public virtual bool Contains(Pos position, Point p, out Rectangle r)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Offset(_rectModifier.Location);
		if (!_rectModifier.Size.IsEmpty)
		{
			absoluteBounds.Size = _rectModifier.Size;
		}
		switch (position)
		{
		case Pos.Left:
			r = new Rectangle(absoluteBounds.X, absoluteBounds.Y, absoluteBounds.Width / 2, absoluteBounds.Height);
			break;
		case Pos.Right:
			r = new Rectangle(absoluteBounds.X + absoluteBounds.Width / 2, absoluteBounds.Y, absoluteBounds.Width / 2, absoluteBounds.Height);
			break;
		case Pos.Inside:
			r = new Rectangle(absoluteBounds.X, absoluteBounds.Y, absoluteBounds.Width, absoluteBounds.Height);
			break;
		case Pos.Up:
			r = new Rectangle(absoluteBounds.X, absoluteBounds.Y, absoluteBounds.Width, absoluteBounds.Height / 2);
			break;
		case Pos.Down:
			r = new Rectangle(absoluteBounds.X, absoluteBounds.Y + absoluteBounds.Height / 2, absoluteBounds.Width, absoluteBounds.Height / 2);
			break;
		default:
			r = default(Rectangle);
			return false;
		}
		return r.Contains(p);
	}

	public virtual void DrawStartPoint(PaintEventArgs e, bool bHover)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (bHover)
		{
			absoluteBounds.Inflate(2, 2);
		}
		else if (!base.Focused)
		{
			absoluteBounds.Inflate(-1, -1);
		}
		int x = (absoluteBounds.Width - absoluteBounds.Height) / 2;
		absoluteBounds.Size = new Size(absoluteBounds.Height, absoluteBounds.Height);
		absoluteBounds.Offset(x, 0);
		e.Graphics.FillRectangle(Brushes.Salmon, absoluteBounds);
	}

	public virtual void DrawPossibleEndPoint(PaintEventArgs e, bool bHover)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (bHover)
		{
			absoluteBounds.Inflate(2, 2);
		}
		else if (!base.Focused)
		{
			absoluteBounds.Inflate(-1, -1);
		}
		int x = (absoluteBounds.Width - absoluteBounds.Height) / 2;
		absoluteBounds.Size = new Size(absoluteBounds.Height, absoluteBounds.Height);
		absoluteBounds.Offset(x, 0);
		e.Graphics.FillRectangle(Brushes.LightBlue, absoluteBounds);
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		base.OnMouseUp(e);
		if (e.Button == MouseButtons.Left && _bPossibleEndPoint && base.Control.Parent is NWLEditor nWLEditor)
		{
			nWLEditor.FinishBranchInsertion();
		}
	}
}
