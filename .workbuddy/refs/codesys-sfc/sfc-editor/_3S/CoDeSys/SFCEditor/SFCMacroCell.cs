using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class SFCMacroCell : SFCCell, ISFCDropCell
{
	private int _nYOffset;

	private int _nLowerPinHeight;

	private int _nTopPinXOffset;

	private bool _bOnlineActive;

	private LList<IOnlineVarRef> _varRefs = new LList<IOnlineVarRef>();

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

	public int LowerPinHeight
	{
		get
		{
			return _nLowerPinHeight;
		}
		set
		{
			_nLowerPinHeight = value;
		}
	}

	public override Rectangle LayoutRectangle => new Rectangle(0, -YOffset, base.Width + ((DebugRect.Width > 0) ? (SFCCell.SHADOW_WIDTH + DebugRect.Width) : 0), base.Height + YOffset + LowerPinHeight);

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			int width = base.Width + SFCCell.SHADOW_WIDTH + DebugRect.Width;
			int height = base.Height + LowerPinHeight + YOffset;
			return Rectangle.Union(new Rectangle(0, -YOffset, width, height), displayRectangleChildren);
		}
	}

	protected override Rectangle DebugRect
	{
		get
		{
			if (base.Adapter.DebugMode)
			{
				Rectangle debugRect = base.DebugRect;
				return new Rectangle(base.AbsoluteBounds.Right + SFCCell.SHADOW_WIDTH, base.AbsoluteBounds.Top, debugRect.Width, debugRect.Height);
			}
			return new Rectangle(base.AbsoluteBounds.Right + SFCCell.SHADOW_WIDTH, base.AbsoluteBounds.Top, 0, 0);
		}
	}

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	private Rectangle AbsoluteMacroRect => base.AbsoluteBounds;

	public override bool OnlineActive => _bOnlineActive;

	public override int LineX => TopPinXOffset;

	public override int LineY => -_nYOffset;

	public override int LineHeight => _nYOffset + base.Height + _nLowerPinHeight;

	public SFCMacroCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public void ClearOnlineVarRefs()
	{
		_varRefs.Clear();
	}

	public void AddOnlineVarRef(IOnlineVarRef onlinevarref)
	{
		_varRefs.Add(onlinevarref);
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
		{
			if (bAlternative)
			{
				ISFCElement val3 = (ISFCElement)(object)FindParent(base.Item);
				if (val3 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val3).Id);
				}
				break;
			}
			bool bSibling = false;
			ISFCElement val4 = FindPredecessor(base.Item, out bSibling);
			if (val4 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val4).Id, bSibling ? 1 : 0);
			}
			break;
		}
		case GfxDirection.Down:
		{
			if (bAlternative)
			{
				ISFCElement val = (ISFCElement)(object)FindParent(base.Item);
				if (val != null)
				{
					ISFCElement val2 = FindSuccessor((ISFCItem)(object)val);
					if (val2 != null)
					{
						return base.Adapter.GetCell(((ISFCItem)val2).Id);
					}
				}
				break;
			}
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			return base.Adapter.GetCell(((ISFCItem)element.Name).Id);
		}
		}
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		PaintDebugInfo(e);
		UpdateOnlineActive();
		Color color = ((!base.Selected) ? (OnlineActive ? base.OnlineActiveColor : base.ForeColor) : (OnlineActive ? base.ActiveSelectionColor : SelectionFaceColor));
		Color color2 = ControlPaint.Dark(color);
		int x = base.AbsoluteBounds.Left + TopPinXOffset;
		Rectangle absoluteMacroRect = AbsoluteMacroRect;
		using (Pen pen = new Pen(Color.Black))
		{
			e.Graphics.DrawLine(pen, new Point(x, absoluteMacroRect.Top - YOffset), new Point(x, absoluteMacroRect.Top));
			e.Graphics.DrawLine(pen, new Point(x, absoluteMacroRect.Bottom), new Point(x, absoluteMacroRect.Bottom + LowerPinHeight));
		}
		using (Brush brush = new SolidBrush(color))
		{
			using Pen pen2 = new Pen(color2);
			absoluteMacroRect.Width -= 5;
			absoluteMacroRect.Height -= 5;
			absoluteMacroRect.Offset(5, 5);
			e.Graphics.FillRectangle(brush, absoluteMacroRect);
			e.Graphics.DrawRectangle(pen2, absoluteMacroRect);
			absoluteMacroRect.Offset(-2, -2);
			e.Graphics.FillRectangle(brush, absoluteMacroRect);
			e.Graphics.DrawRectangle(pen2, absoluteMacroRect);
			absoluteMacroRect.Offset(-2, -2);
			e.Graphics.FillRectangle(brush, absoluteMacroRect);
			e.Graphics.DrawRectangle(pen2, absoluteMacroRect);
		}
		if (base.Selected)
		{
			absoluteMacroRect.Inflate(-2, -2);
			using Pen pen3 = new Pen(color2, 4f);
			e.Graphics.DrawRectangle(pen3, absoluteMacroRect);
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
			using (Pen pen4 = new Pen(color3, 3f))
			{
				Rectangle rect = absoluteMacroRect;
				rect.Inflate(1, 1);
				e.Graphics.DrawRectangle(pen4, rect);
			}
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteMacroRect = AbsoluteMacroRect;
			absoluteMacroRect.Inflate(-7, -7);
			absoluteMacroRect.Width -= 2;
			absoluteMacroRect.Height -= 2;
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteMacroRect);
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

	private bool UpdateOnlineActive()
	{
		_bOnlineActive = false;
		foreach (IOnlineVarRef varRef in _varRefs)
		{
			if (OnlineVarRefActive(varRef))
			{
				_bOnlineActive = true;
				break;
			}
		}
		return _bOnlineActive;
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
			r.Location = new Point(absoluteBounds.Location.X + LineX - base.Adapter.GridSize / 2, absoluteBounds.Location.Y - YOffset);
			r.Height = YOffset;
			r.Width = base.Adapter.GridSize;
			r = ExtentToPredecesssor(r);
			if (r.Height == 0)
			{
				if (YOffset == 0)
				{
					r.Offset(0, -base.Adapter.GridSize / 2);
				}
				r.Height = base.Adapter.GridSize / 2;
			}
			break;
		case Pos.AfterElement:
			r.Location = new Point(absoluteBounds.Location.X + LineX - base.Adapter.GridSize / 2, absoluteBounds.Bottom);
			r.Height = base.Adapter.GridSize - 1;
			r.Width = base.Adapter.GridSize;
			break;
		default:
			return false;
		}
		return r.Contains(p);
	}
}
