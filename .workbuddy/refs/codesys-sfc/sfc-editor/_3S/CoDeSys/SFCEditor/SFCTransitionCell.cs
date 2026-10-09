using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.SFCEditor;

public class SFCTransitionCell : SFCValidatedMonitoringCell, ISFCDropCell
{
	protected static readonly int TRANS_Y_OFFSET = 2;

	private int _nYOffset;

	private int _nTopPinXOffset;

	private bool _bObject;

	public bool Object
	{
		get
		{
			return _bObject;
		}
		set
		{
			_bObject = value;
		}
	}

	public int YOffset
	{
		get
		{
			return _nYOffset;
		}
		set
		{
			_nYOffset = value;
		}
	}

	public int TopPinXOffset
	{
		get
		{
			return _nTopPinXOffset;
		}
		set
		{
			_nTopPinXOffset = value;
		}
	}

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			return Rectangle.Union(new Rectangle(0, 0, base.Width + DebugRect.Width, base.Height), displayRectangleChildren);
		}
	}

	public override Rectangle LayoutRectangle
	{
		get
		{
			int num = base.Width;
			if (base.HasChildren && !(base.Cells[0] is SFCPropertyTextCell))
			{
				GfxCell gfxCell = base.Cells[0];
				num = gfxCell.Location.X + gfxCell.Size.Width;
			}
			return new Rectangle(0, 0, num + DebugRect.Width, base.Height);
		}
	}

	public override Size PreferredSize => base.Size;

	protected override Rectangle DebugRect
	{
		get
		{
			Rectangle debugRect = base.DebugRect;
			int num = 0;
			if (base.HasChildren && !(base.Cells[0] is SFCPropertyTextCell))
			{
				num = base.Cells[0].Size.Width;
			}
			if (base.Adapter.DebugMode)
			{
				return new Rectangle(base.AbsoluteBounds.Right + num, base.AbsoluteBounds.Top, debugRect.Width, debugRect.Height);
			}
			return new Rectangle(base.AbsoluteBounds.Right + num, base.AbsoluteBounds.Top, 0, 0);
		}
	}

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public override int LineX => TopPinXOffset;

	public override int LineY => 0;

	public override int LineHeight => base.Height;

	public SFCTransitionCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
		ISFCTransition val = (ISFCTransition)(object)((element is ISFCTransition) ? element : null);
		if (val == null)
		{
			return null;
		}
		return base.Adapter.GetCell(((ISFCItem)((ISFCElement)val).Name).Id) as SFCTextCell;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
		{
			if (bAlternative)
			{
				ISFCElement val = (ISFCElement)(object)FindParent(base.Item);
				if (val != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val).Id);
				}
				break;
			}
			bool bSibling = false;
			ISFCElement val2 = FindPredecessor(base.Item, out bSibling);
			if (val2 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val2).Id, bSibling ? 1 : 0);
			}
			break;
		}
		case GfxDirection.Down:
		{
			_ = base.Item;
			if (bAlternative)
			{
				ISFCElement val3 = (ISFCElement)(object)FindParent(base.Item);
			}
			bool bSibling2 = false;
			ISFCElement val4 = FindSuccessor(base.Item, out bSibling2);
			if (val4 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val4).Id, (!bSibling2) ? 1 : 0);
			}
			break;
		}
		case GfxDirection.Right:
			if (!bAlternative)
			{
				ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
				return base.Adapter.GetCell(((ISFCItem)element.Name).Id);
			}
			break;
		}
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		_ = base.AbsoluteBounds;
		PaintDebugInfo(e);
		Color color = ((base.OnlineVarRef == null) ? (base.Selected ? SelectionFaceColor : base.ForeColor) : (base.OnlineValueIsInvalid ? (base.Selected ? base.InvalidSelectionColor : base.OnlineInvalidColor) : ((!IsValid) ? (base.Selected ? base.InvalidSelectionColor : base.OnlineInvalidColor) : ((!OnlineActive) ? (base.Selected ? SelectionFaceColor : base.ForeColor) : (base.Selected ? base.ActiveSelectionColor : base.OnlineActiveColor)))));
		Color color2 = ControlPaint.Dark(color);
		int x = base.AbsoluteBounds.Left + TopPinXOffset;
		int num = base.AbsoluteLocation.Y + _nYOffset;
		using (Pen pen = new Pen(Color.Black))
		{
			e.Graphics.DrawLine(pen, new Point(x, base.AbsoluteBounds.Top), new Point(x, num - TRANS_Y_OFFSET));
			e.Graphics.DrawLine(pen, new Point(x, num + TRANS_Y_OFFSET), new Point(x, base.AbsoluteBounds.Bottom + _nPinExtension));
		}
		Rectangle absoluteBounds;
		using (Pen pen2 = new Pen(color2))
		{
			absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Y = num - TRANS_Y_OFFSET;
			absoluteBounds.Height = 2 * TRANS_Y_OFFSET;
			using (Brush brush = new SolidBrush(color))
			{
				e.Graphics.FillRectangle(brush, absoluteBounds);
				e.Graphics.DrawRectangle(pen2, absoluteBounds);
			}
			Color color3 = Color.Transparent;
			if (_bAdded)
			{
				color3 = Color.Green;
			}
			else if (_bDeleted)
			{
				color3 = Color.Blue;
			}
			else if (_bChanged)
			{
				color3 = Color.Red;
			}
			else if (_bAccepted)
			{
				color3 = Color.Gold;
			}
			if (color3 != Color.Transparent)
			{
				using Pen pen3 = new Pen(color3, 3f);
				Rectangle rect = absoluteBounds;
				rect.Inflate(1, 1);
				e.Graphics.DrawRectangle(pen3, rect);
			}
		}
		if (!_bObject)
		{
			return;
		}
		int num2 = base.Adapter.GridSize / 4;
		using (new Pen(color2))
		{
			Point[] array = new Point[3];
			array[0].X = base.AbsoluteBounds.Right;
			array[0].Y = absoluteBounds.Y;
			array[1].X = array[0].X;
			array[1].Y = array[0].Y + num2;
			array[2].X = array[0].X - num2;
			array[2].Y = array[0].Y;
			using Brush brush2 = new SolidBrush(color2);
			e.Graphics.FillPolygon(brush2, array);
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Width++;
			absoluteBounds.Height++;
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds);
		}
		if (base.Adapter.DraggedObject != null)
		{
			PaintDropPositions(e, base.Adapter.DraggedObject, base.Adapter.DropPoint);
		}
		else if (base.Adapter.HangingDropStartCell != null)
		{
			Point pointControl = base.Adapter.Control.PointToClient(System.Windows.Forms.Control.MousePosition);
			Point dropPoint = base.Adapter.Control.PointToCanvas(pointControl);
			PaintDropPositions(e, base.Adapter.HangingDropItem, dropPoint);
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop != null)
		{
			if (AcceptDropAt(objectToDrop, Pos.BeforeElement) && Contains(Pos.BeforeElement, p, out var r))
			{
				return Pos.BeforeElement;
			}
			if (AcceptDropAt(objectToDrop, Pos.AfterElement) && Contains(Pos.AfterElement, p, out r))
			{
				return Pos.AfterElement;
			}
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		if (o is IToolBoxItem && o is AbstractSFCToolBoxItem abstractSFCToolBoxItem)
		{
			switch (abstractSFCToolBoxItem.KindOf)
			{
			case KindOfToolBoxItem.Step:
			case KindOfToolBoxItem.Transition:
			case KindOfToolBoxItem.Macro:
			case KindOfToolBoxItem.Jump:
			case KindOfToolBoxItem.Branch:
				switch (pos)
				{
				case Pos.BeforeElement:
					return true;
				case Pos.AfterElement:
				{
					if (FindSuccessor(base.Item, out var bSibling) == null || !bSibling)
					{
						return true;
					}
					break;
				}
				}
				break;
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.BeforeElement))
		{
			bool flag = Contains(Pos.BeforeElement, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			if (flag)
			{
				brush = Brushes.LightGreen;
				r.Inflate(1, 1);
				base.Adapter.HoveredSpecialCell = this;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.AfterElement))
		{
			bool flag = Contains(Pos.AfterElement, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			if (flag)
			{
				brush = Brushes.LightGreen;
				r.Inflate(1, 1);
				base.Adapter.HoveredSpecialCell = this;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (base.Adapter.HangingDropStartCell == this)
		{
			r = Rectangle.Empty;
			bool flag = false;
			if (base.Adapter.HangingDropStartPos == Pos.BeforeElement)
			{
				flag = Contains(Pos.BeforeElement, dropPoint, out r);
			}
			else if (base.Adapter.HangingDropStartPos == Pos.AfterElement)
			{
				flag = Contains(Pos.AfterElement, dropPoint, out r);
			}
			Brush brush = Brushes.Salmon;
			if (flag)
			{
				r.Inflate(1, 1);
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		_ = base.Item;
		r = default(Rectangle);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		switch (position)
		{
		case Pos.BeforeElement:
			r.Location = absoluteBounds.Location;
			r.Height = absoluteBounds.Height / 4;
			r.Width = base.Adapter.GridSize;
			r = ExtentToPredecesssor(r);
			break;
		case Pos.AfterElement:
			r.Location = new Point(absoluteBounds.Location.X, absoluteBounds.Bottom - absoluteBounds.Height / 4);
			r.Height = base.Adapter.GridSize / 2 + 4;
			r.Width = base.Adapter.GridSize;
			break;
		default:
			return false;
		}
		return r.Contains(p);
	}
}
