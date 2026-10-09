using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLNetworkCell : AbstractNWLBasicCell, INWLDragCell, INWLDropCell
{
	private object _draggedObject;

	private Point _dragPoint;

	private SizeF _sizeDropLabel;

	private bool _bEmpty;

	private int _iNumber;

	private bool _bHasBookmark;

	private bool _bHasCurrentExecutionPosition;

	private Rectangle _rCurrentExecution;

	private BreakPointList _bpList = new BreakPointList();

	private int _iMarginWidth;

	private Pos _HiddenInsertion;

	private bool _outcommented;

	private bool _bFlowReached;

	private bool _bReadOnly;

	private GfxCell _firstCell;

	private GfxCell _lastCell;

	private int _iDeletedNWsBefore;

	private int _iDeletedNWsAfter;

	public static int DECORATION_SIZE = 16;

	public bool OutCommented
	{
		get
		{
			return _outcommented;
		}
		set
		{
			_outcommented = value;
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public bool EmptyNetwork
	{
		get
		{
			return _bEmpty;
		}
		set
		{
			_bEmpty = value;
		}
	}

	public object DropObject => _draggedObject;

	public Point DropPoint => _dragPoint;

	public int Number
	{
		get
		{
			return _iNumber;
		}
		set
		{
			_iNumber = value;
		}
	}

	public bool HasBookmark
	{
		get
		{
			return _bHasBookmark;
		}
		set
		{
			if (_bHasBookmark != value)
			{
				_bHasBookmark = value;
				Invalidate();
			}
		}
	}

	public bool HasCurrentExecutionPosition
	{
		get
		{
			return _bHasCurrentExecutionPosition;
		}
		set
		{
			if (_bHasCurrentExecutionPosition != value)
			{
				_bHasCurrentExecutionPosition = value;
				Invalidate();
			}
		}
	}

	public Rectangle CurrentExecutionRectangle
	{
		set
		{
			if (_rCurrentExecution != value)
			{
				_rCurrentExecution = value;
				Invalidate();
			}
		}
	}

	public bool FlowReached
	{
		get
		{
			return _bFlowReached;
		}
		set
		{
			_bFlowReached = value;
		}
	}

	public BreakPointList BreakPointList => _bpList;

	public bool ReadOnly
	{
		get
		{
			return _bReadOnly;
		}
		set
		{
			_bReadOnly = value;
		}
	}

	public GfxCell NavigationFirstCell
	{
		get
		{
			return _firstCell;
		}
		set
		{
			_firstCell = value;
		}
	}

	public GfxCell NavigationLastCell
	{
		get
		{
			return _lastCell;
		}
		set
		{
			_lastCell = value;
		}
	}

	public Pos HiddenInsertion
	{
		get
		{
			return _HiddenInsertion;
		}
		set
		{
			_HiddenInsertion = value;
		}
	}

	public int DeletedNWsBefore
	{
		get
		{
			return _iDeletedNWsBefore;
		}
		set
		{
			_iDeletedNWsBefore = value;
		}
	}

	public int DeletedNWsAfter
	{
		get
		{
			return _iDeletedNWsAfter;
		}
		set
		{
			_iDeletedNWsAfter = value;
		}
	}

	public NWLNetworkCell(long lItemId)
		: base(lItemId)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color foreColor = base.ForeColor;
		Color backColor = base.BackColor;
		Color color = (_bFlowReached ? ((Color)Attrs.FlowControlBox[StandardCellAttributes.BACK_COLOR]) : ((Color)Attrs.Gray[StandardCellAttributes.BACK_COLOR]));
		if (_bAdded)
		{
			color = base.Adapter.ColorAdded;
		}
		else if (_bInserted)
		{
			color = base.Adapter.ColorInserted;
		}
		else if (_bDeleted)
		{
			color = base.Adapter.ColorDeleted;
		}
		else if (_bChanged)
		{
			color = base.Adapter.ColorChanged;
		}
		else if (_bAccepted)
		{
			color = Color.Gold;
		}
		_iMarginWidth = 11 + (int)e.Graphics.MeasureString("12345", base.Font).Width;
		_ = _iMarginWidth / 4;
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Width = _iMarginWidth;
		absoluteBounds.Inflate(-2, -2);
		if (base.Selected)
		{
			Brush brush = PaintObjects.GetBrush(Color.FromArgb(247, 226, 234));
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		if (base.Focused)
		{
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, foreColor, backColor);
		}
		Pen mediumPen = PaintObjects.GetMediumPen(foreColor);
		e.Graphics.DrawLine(mediumPen, base.AbsoluteBounds.Left + _iMarginWidth, base.AbsoluteBounds.Top, base.AbsoluteBounds.Left + _iMarginWidth, base.AbsoluteBounds.Bottom);
		string text = ((_iNumber != -1) ? _iNumber.ToString() : "RET");
		Point absoluteLocation = base.AbsoluteLocation;
		SizeF sizeF = e.Graphics.MeasureString(text, base.Font);
		absoluteLocation.X = _iMarginWidth - (int)e.Graphics.MeasureString(text, base.Font).Width - 1;
		e.Graphics.DrawString(text, base.Font, PaintObjects.GetBrush(foreColor), absoluteLocation);
		if (_iDeletedNWsBefore > 0)
		{
			text = "<" + _iDeletedNWsBefore + " deleted>";
			absoluteLocation = base.AbsoluteLocation;
			absoluteLocation.Y = absoluteLocation.Y - (int)sizeF.Height - 2;
			e.Graphics.DrawString(text, base.Font, PaintObjects.GetBrush(NWLOptions.Deleted), absoluteLocation);
		}
		if (_iDeletedNWsAfter > 0)
		{
			text = "<" + _iDeletedNWsAfter + " deleted>";
			absoluteLocation = base.AbsoluteLocation;
			absoluteLocation.Y = absoluteLocation.Y + base.AbsoluteBounds.Height + 2;
			e.Graphics.DrawString(text, base.Font, PaintObjects.GetBrush(NWLOptions.Deleted), absoluteLocation);
		}
		Rectangle rect = new Rectangle(base.AbsoluteLocation.X + _iMarginWidth + 1, base.AbsoluteLocation.Y, DECORATION_SIZE, base.AbsoluteBounds.Height);
		Brush brush2 = PaintObjects.GetBrush(color);
		e.Graphics.FillRectangle(brush2, rect);
		if (HasBookmark)
		{
			Rectangle rect2 = new Rectangle(base.AbsoluteLocation.X + _iMarginWidth + 2, base.AbsoluteLocation.Y + 3, DECORATION_SIZE - 3, DECORATION_SIZE - 5);
			e.Graphics.FillRectangle(Brushes.Cyan, rect2);
			e.Graphics.DrawRectangle(Pens.DarkCyan, rect2);
		}
		bool flag = false;
		bool flag2 = false;
		foreach (BreakpointRect item in _bpList.List())
		{
			flag = true;
			if (item.Enable)
			{
				flag2 = true;
				break;
			}
		}
		if (flag)
		{
			Point point = new Point(base.AbsoluteLocation.X + _iMarginWidth + DECORATION_SIZE / 2, base.AbsoluteLocation.Y + DECORATION_SIZE / 2);
			int num = DECORATION_SIZE / 2 - 3;
			Rectangle rect3 = new Rectangle(point.X - num, point.Y - num, 2 * num, 2 * num);
			if (flag2)
			{
				e.Graphics.FillEllipse(Brushes.DarkRed, rect3);
				e.Graphics.DrawEllipse(Pens.DarkRed, rect3);
			}
			else
			{
				e.Graphics.FillEllipse(Brushes.LightGray, rect3);
				e.Graphics.DrawEllipse(Pens.DarkRed, rect3);
			}
		}
		if (HasCurrentExecutionPosition)
		{
			new Rectangle(base.AbsoluteLocation.X + _iMarginWidth + 2, base.AbsoluteLocation.Y + 3, DECORATION_SIZE - 3, DECORATION_SIZE - 5);
			int num2 = base.AbsoluteLocation.X + _iMarginWidth + 4;
			int num3 = base.AbsoluteLocation.Y + 4;
			Point[] points = new Point[8]
			{
				new Point(num2, num3 + 2),
				new Point(num2 + 4, num3 + 2),
				new Point(num2 + 4, num3),
				new Point(num2 + 8, num3 + 4),
				new Point(num2 + 4, num3 + 8),
				new Point(num2 + 4, num3 + 6),
				new Point(num2, num3 + 6),
				new Point(num2, num3 + 2)
			};
			e.Graphics.FillPolygon(Brushes.Yellow, points);
			e.Graphics.DrawPolygon(Pens.Black, points);
		}
		GfxCell focusedCell = base.Control.FocusedCell;
		if (focusedCell != null && focusedCell.TopLevelParent == this)
		{
			Brush brush3 = PaintObjects.GetBrush(backColor);
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.X = _iMarginWidth + DECORATION_SIZE + 3;
			e.Graphics.FillRectangle(brush3, absoluteBounds2);
		}
		if (_bDeletedAfter)
		{
			Rectangle rect4 = new Rectangle(new Point(_iMarginWidth + DECORATION_SIZE + 20, base.AbsoluteBounds.Bottom - DECORATION_SIZE - 9), new Size(DECORATION_SIZE - 2, DECORATION_SIZE - 2));
			Pen mediumPen2 = PaintObjects.GetMediumPen(Color.Blue);
			e.Graphics.DrawRectangle(mediumPen2, rect4);
			mediumPen2 = PaintObjects.GetPen(Color.Blue);
			e.Graphics.DrawLine(mediumPen2, rect4.X, rect4.Y, rect4.X + rect4.Width, rect4.Y + rect4.Height);
			e.Graphics.DrawLine(mediumPen2, rect4.X, rect4.Y + rect4.Height, rect4.X + rect4.Width, rect4.Y);
		}
		foreach (BreakpointRect item2 in _bpList.List())
		{
			Rectangle rect5 = item2.Rect;
			if (!rect5.IsEmpty)
			{
				rect5.Offset(base.AbsoluteBounds.Location);
				if (item2.Enable)
				{
					e.Graphics.FillRectangle(Brushes.LightCoral, rect5);
				}
				else
				{
					e.Graphics.DrawRectangle(Pens.LightCoral, rect5);
				}
			}
		}
		if (HasCurrentExecutionPosition && !_rCurrentExecution.IsEmpty)
		{
			Rectangle rCurrentExecution = _rCurrentExecution;
			rCurrentExecution.Offset(base.AbsoluteBounds.Location);
			e.Graphics.FillRectangle(Brushes.Yellow, rCurrentExecution);
		}
		if (DropObject != null)
		{
			PaintDropPositions(e, DropObject, DropPoint);
		}
		if (Options.Singleton.ShowNetworkSeparators)
		{
			e.Graphics.DrawLine(PaintObjects.GetPen(Color.LightGray), new Point(base.AbsoluteBounds.Left + _iMarginWidth, base.AbsoluteBounds.Bottom - 1), new Point(base.AbsoluteBounds.Right, base.AbsoluteBounds.Bottom - 1));
		}
	}

	public void SetDropContext(DragEventArgs e)
	{
		object obj = null;
		if (e == null && _draggedObject != null)
		{
			_draggedObject = null;
			Invalidate();
		}
		else
		{
			if (e == null)
			{
				return;
			}
			bool flag = false;
			bool flag2 = false;
			string text = string.Empty;
			string[] formats = e.Data.GetFormats();
			if (formats.Length != 0)
			{
				text = formats[0];
			}
			switch (text)
			{
			case "DragNWLTree":
				obj = e.Data.GetData("DragNWLTree");
				break;
			case "DragNWLBox":
				obj = e.Data.GetData("DragNWLBox");
				break;
			case "DragNWLNetworks":
				obj = e.Data.GetData("DragNWLNetworks") as INetwork[];
				break;
			case "DragNWLOutput":
			{
				object data = e.Data.GetData("DragNWLOutput");
				obj = ((data is IOperand) ? data : null);
				break;
			}
			default:
			{
				string[] array = formats;
				for (int i = 0; i < array.Length; i++)
				{
					if (array[i] == "System.String")
					{
						flag2 = true;
						obj = e.Data.GetData("System.String");
						break;
					}
				}
				if (!flag2)
				{
					obj = Tools.ToolBoxItemFromDataObject(e.Data);
				}
				break;
			}
			}
			if (_draggedObject != obj)
			{
				_draggedObject = obj;
				flag = true;
			}
			Point point = base.Control.PointToCanvas(base.Control.PointToClient(new Point(e.X, e.Y)));
			if (base.AbsoluteBounds.Contains(point) || base.AbsoluteBounds.Contains(_dragPoint))
			{
				flag = true;
			}
			_dragPoint = point;
			if (base.AbsoluteBounds.Contains(point))
			{
				SetDropContextForEmbeddedCells(base.Cells, e, obj, point);
				SetDropContextForCell(this, e, obj, point);
			}
			if (flag)
			{
				Invalidate();
			}
		}
	}

	private void SetDropContextForCell(INWLDropCell dropCell, DragEventArgs e, object draggedObject, Point p)
	{
		if (dropCell.GetDropPosition(_draggedObject, p) != 0)
		{
			if (draggedObject is IToolBoxItem)
			{
				e.Effect = DragDropEffects.Copy;
			}
			else if (draggedObject is string)
			{
				e.Effect = DragDropEffects.Copy;
			}
			else if ((e.KeyState & 8) == 8 && (e.AllowedEffect & DragDropEffects.Copy) == DragDropEffects.Copy)
			{
				e.Effect = DragDropEffects.Copy;
			}
			else if ((e.AllowedEffect & DragDropEffects.Move) == DragDropEffects.Move)
			{
				e.Effect = DragDropEffects.Move;
			}
		}
	}

	private void SetDropContextForEmbeddedCells(GfxCellCollection cells, DragEventArgs e, object draggedObject, Point p)
	{
		foreach (GfxCell cell in cells)
		{
			if (cell is INWLDropCell dropCell)
			{
				SetDropContextForCell(dropCell, e, draggedObject, p);
			}
			if (cell.Cells.Count > 0)
			{
				SetDropContextForEmbeddedCells(cell.Cells, e, draggedObject, p);
			}
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop != null)
		{
			if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out var r))
			{
				return Pos.Up;
			}
			if (AcceptDropAt(objectToDrop, Pos.Down) && Contains(Pos.Down, p, out r))
			{
				return Pos.Down;
			}
			if (AcceptDropAt(objectToDrop, Pos.Begin) && Contains(Pos.Begin, p, out r))
			{
				return Pos.Begin;
			}
			if (AcceptDropAt(objectToDrop, Pos.End) && Contains(Pos.End, p, out r))
			{
				return Pos.End;
			}
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			IType type;
			if (o is IToolBoxItem)
			{
				if (pos == Pos.Up && Number == 1 && o == NWLToolBoxItem.Network)
				{
					return true;
				}
				if (pos == Pos.Down && o == NWLToolBoxItem.Network)
				{
					return true;
				}
				if (pos == Pos.Begin && EmptyNetwork && (_HiddenInsertion & Pos.End) == 0 && o != NWLToolBoxItem.Input && o != NWLToolBoxItem.ConversionBox && o != NWLToolBoxItem.LDBranchPoint)
				{
					return true;
				}
				if (pos == Pos.End && (_HiddenInsertion & Pos.End) == 0 && (o == NWLToolBoxItem.Coil || o == NWLToolBoxItem.CoilSet || o == NWLToolBoxItem.CoilReset || o == NWLToolBoxItem.Jump || o == NWLToolBoxItem.Return))
				{
					return true;
				}
				if (pos == Pos.Up || pos == Pos.Down)
				{
					return true;
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTreeOperand val = (IBoxTreeOperand)((o is IBoxTreeOperand) ? o : null);
				if (pos == Pos.Begin && EmptyNetwork && val != null && string.Compare(val.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
				{
					return true;
				}
				if (pos == Pos.End && val != null && string.Compare(val.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
				{
					return true;
				}
				IBoxTreeBox val2 = (IBoxTreeBox)((o is IBoxTreeBox) ? o : null);
				if (pos == Pos.Begin && EmptyNetwork && val2 != null)
				{
					return true;
				}
				if (pos == Pos.Up || pos == Pos.Down)
				{
					return true;
				}
				IBoxTreeAssign val3 = (IBoxTreeAssign)((o is IBoxTreeAssign) ? o : null);
				if (pos == Pos.Begin && EmptyNetwork && val3 != null)
				{
					return true;
				}
			}
			else if (o is INetwork[])
			{
				if (pos == Pos.Up && Number == 1)
				{
					return true;
				}
				if (pos == Pos.Down)
				{
					return true;
				}
			}
			else if (o is IOperand)
			{
				switch (pos)
				{
				case Pos.End:
					return true;
				case Pos.Begin:
					if (EmptyNetwork && !((IOperand)((o is IOperand) ? o : null)).Flags.Jump && !((IOperand)((o is IOperand) ? o : null)).Flags.Return)
					{
						return true;
					}
					break;
				}
				if (pos == Pos.Up || pos == Pos.Down)
				{
					return true;
				}
			}
			else if (o is string && pos == Pos.Begin && EmptyNetwork && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)))
			{
				return true;
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		int num = _iMarginWidth / 4 / 2 + 1;
		int num2 = num;
		if (base.AbsoluteBounds.Height < 3 * num)
		{
			num2 = 0;
		}
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			bool num3 = Contains(Pos.Up, dropPoint, out r);
			if (num3)
			{
				num++;
			}
			Point[] array = new Point[7];
			array[0].X = base.AbsoluteBounds.Left + num;
			if (num3)
			{
				array[0].X -= 2;
			}
			array[0].Y = base.AbsoluteBounds.Top + num;
			array[1].X = array[0].X + 2 * num;
			array[1].Y = array[0].Y - num;
			array[2].X = array[1].X + 2 * num;
			array[2].Y = array[0].Y;
			array[3].X = array[2].X - num;
			array[3].Y = array[0].Y;
			array[4].X = array[3].X;
			array[4].Y = array[3].Y + num2;
			array[5].X = array[4].X - 2 * num;
			array[5].Y = array[4].Y;
			array[6].X = array[5].X;
			array[6].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num3)
			{
				brush = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Down))
		{
			bool num4 = Contains(Pos.Down, dropPoint, out r);
			if (num4)
			{
				num++;
			}
			Point[] array = new Point[7];
			array[0].X = base.AbsoluteBounds.Left + num;
			if (num4)
			{
				array[0].X -= 2;
			}
			array[0].Y = base.AbsoluteBounds.Bottom - 3 - num;
			array[1].X = array[0].X + 2 * num;
			array[1].Y = array[0].Y + num;
			array[2].X = array[1].X + 2 * num;
			array[2].Y = array[0].Y;
			array[3].X = array[2].X - num;
			array[3].Y = array[0].Y;
			array[4].X = array[3].X;
			array[4].Y = array[3].Y - num2;
			array[5].X = array[4].X - 2 * num;
			array[5].Y = array[4].Y;
			array[6].X = array[5].X;
			array[6].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num4)
			{
				brush = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Begin))
		{
			string text = Strings.StartHere;
			IOperand val = (IOperand)((dropObj is IOperand) ? dropObj : null);
			if (val != null && string.Compare(val.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0 && !val.Flags.Jump && !val.Flags.Return)
			{
				text = Strings.ConvertToContact;
			}
			_sizeDropLabel = e.Graphics.MeasureString(text, base.Font);
			bool num5 = Contains(Pos.Begin, dropPoint, out r);
			Brush brush2 = Brushes.LightGray;
			int num6 = 1;
			r.Inflate(1, 1);
			if (num5)
			{
				r.Inflate(1, 1);
				num6++;
				brush2 = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush2, r);
			e.Graphics.DrawString(text, base.Font, Brushes.Black, r.Left + num6, r.Top + num6);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.End) && (_HiddenInsertion & Pos.End) == 0)
		{
			string text2 = Strings.AddOutput;
			IBoxTreeOperand val2 = (IBoxTreeOperand)((dropObj is IBoxTreeOperand) ? dropObj : null);
			if (val2 != null && string.Compare(val2.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
			{
				text2 = Strings.ConvertToCoil;
			}
			_sizeDropLabel = e.Graphics.MeasureString(text2, base.Font);
			int num7 = 1;
			bool num8 = Contains(Pos.End, dropPoint, out r);
			Brush brush3 = Brushes.LightGray;
			r.Inflate(1, 1);
			if (num8)
			{
				r.Inflate(1, 1);
				num7++;
				brush3 = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush3, r);
			e.Graphics.DrawString(text2, base.Font, Brushes.Black, r.Left + num7, r.Top + num7);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		int num = _iMarginWidth / 4 / 2 + 1;
		int num2 = num;
		if (base.AbsoluteBounds.Height < 3 * num && Number == 1)
		{
			num2 = 0;
		}
		switch (position)
		{
		case Pos.Up:
			r = new Rectangle(base.AbsoluteBounds.X + num, base.AbsoluteBounds.Top, 4 * num, num + num2);
			break;
		case Pos.Down:
			r = new Rectangle(base.AbsoluteBounds.X + num, base.AbsoluteBounds.Bottom - 3 - num - num2, 4 * num, num + num2);
			break;
		case Pos.Begin:
			r = new Rectangle(base.AbsoluteBounds.Left + 2 * _iMarginWidth, base.AbsoluteBounds.Bottom - (int)_sizeDropLabel.Height - 6, (int)_sizeDropLabel.Width, (int)_sizeDropLabel.Height);
			break;
		case Pos.End:
		{
			int num3 = base.Control.Right - SystemInformation.VerticalScrollBarWidth;
			r = new Rectangle(num3 - (int)_sizeDropLabel.Width - (int)_sizeDropLabel.Height, base.AbsoluteBounds.Bottom - (int)_sizeDropLabel.Height - 6, (int)_sizeDropLabel.Width, (int)_sizeDropLabel.Height);
			break;
		}
		default:
			r = default(Rectangle);
			return false;
		}
		return r.Contains(p);
	}

	public bool CanBeginDrag(Point p)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Width = _iMarginWidth;
		return absoluteBounds.Contains(p);
	}
}
