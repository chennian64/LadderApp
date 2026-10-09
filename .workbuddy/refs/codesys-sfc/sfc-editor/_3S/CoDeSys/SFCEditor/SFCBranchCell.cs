using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class SFCBranchCell : SFCCell, ISFCDropCell
{
	private int _nYOffsetTop;

	private int _nPinLen;

	private int _nPinLenLast;

	private int _nXOffset;

	private int _nXEndUpper;

	private int _nXEndLower;

	private int _nHeight;

	private int _nWidth;

	private int _nMargin = 5;

	private bool _bParallel;

	private LList<int> _listSegmentPos = new LList<int>();

	private LList<int> _listSegmentHeight = new LList<int>();

	public bool Parallel
	{
		get
		{
			return _bParallel;
		}
		set
		{
			_bParallel = value;
		}
	}

	public int ParallelYOffset => base.Adapter.PixelSize;

	public int YOffsetTop
	{
		get
		{
			return _nYOffsetTop;
		}
		set
		{
			_nYOffsetTop = value;
		}
	}

	public int PinLen
	{
		get
		{
			return _nPinLen;
		}
		set
		{
			_nPinLen = value;
		}
	}

	public int PinLenLast
	{
		get
		{
			return _nPinLenLast;
		}
		set
		{
			_nPinLenLast = value;
		}
	}

	public int XOffset
	{
		set
		{
			_nXOffset = value;
		}
	}

	public int XEndUpper
	{
		set
		{
			_nXEndUpper = value;
		}
	}

	public int XEndLower
	{
		set
		{
			_nXEndLower = value;
		}
	}

	public int LayoutHeight
	{
		get
		{
			return _nHeight;
		}
		set
		{
			_nHeight = value;
		}
	}

	public int LayoutWidth
	{
		set
		{
			_nWidth = value;
		}
	}

	public override Rectangle LayoutRectangle => new Rectangle(-_nXOffset, -_nYOffsetTop, _nWidth + DebugRect.Width, _nHeight);

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			int width = _nWidth + 1 + DebugRect.Width;
			int nHeight = _nHeight;
			return Rectangle.Union(new Rectangle(-_nXOffset, -_nYOffsetTop, width, nHeight), displayRectangleChildren);
		}
	}

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public override Rectangle BoundingBoxWithSubelements
	{
		get
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			return new Rectangle(new Point(absoluteBounds.X - _nXOffset - _nMargin, absoluteBounds.Bottom - 2), new Size(_nWidth + 2 * _nMargin, _nHeight - base.Height - _nPinLen - 4));
		}
	}

	public override Rectangle BoundingBoxElement
	{
		get
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			return new Rectangle(new Point(absoluteBounds.X - _nXOffset - _nMargin, absoluteBounds.Top + _nPinLen), new Size(_nWidth + 2 * _nMargin, 2 * _nPinLen));
		}
	}

	public override int LineX => _nXOffset + _nMargin;

	public override int LineY => -_nPinLen;

	public override int LineHeight => _nHeight;

	public SFCBranchCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public void AddSegmentPosition(int nPos)
	{
		_listSegmentPos.Add(nPos);
	}

	public void AddSegmentHeight(int nPos)
	{
		_listSegmentHeight.Add(nPos);
	}

	public void ClearSegmentInfo()
	{
		_listSegmentPos.Clear();
		_listSegmentHeight.Clear();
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
			if (bAlternative)
			{
				ISFCElement val2 = (ISFCElement)(object)FindParent(base.Item);
				if (val2 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val2).Id);
				}
				bool bSibling = false;
				ISFCElement val3 = FindPredecessor(base.Item, out bSibling);
				if (val3 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val3).Id, bSibling ? 1 : 0);
				}
			}
			else
			{
				bool bSibling2 = false;
				ISFCElement val4 = FindPredecessor(base.Item, out bSibling2);
				if (val4 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val4).Id, bSibling2 ? 1 : 0);
				}
			}
			break;
		case GfxDirection.Down:
		{
			if (bAlternative)
			{
				return base.Adapter.GetCell(base.ItemId, 1);
			}
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCBranch val = (ISFCBranch)(object)((element2 is ISFCBranch) ? element2 : null);
			if (val != null && val.SegmentCount > 0)
			{
				ISFCSegment segment = val.GetSegment(0);
				if (((ISFCContainer)segment).Count > 0)
				{
					ISFCElement element3 = (ISFCElement)(object)segment.GetElement(0);
					return base.Adapter.GetCell(((ISFCItem)element3).Id);
				}
			}
			break;
		}
		case GfxDirection.Left:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			return base.Adapter.GetCell(((ISFCItem)element.Name).Id);
		}
		}
		return null;
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(2, 0);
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

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		PaintDebugInfo(e);
		Color black = Color.Black;
		Color selectionFaceColor = SelectionFaceColor;
		int num = base.AbsoluteBounds.Top + _nHeight - YOffsetTop;
		int num2 = base.AbsoluteBounds.Left - _nXOffset;
		int num3 = num2 + _nXOffset;
		int x = num2 + _nXEndUpper;
		int num4 = num2 + _nXEndLower;
		int num5 = base.AbsoluteBounds.Top + _nPinLen;
		int num6 = num - _nPinLen;
		int num7 = num5;
		int y = num5 + _nPinLen;
		int num8 = num6;
		if (base.Selected)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(1, -1);
			using Brush brush = new SolidBrush(selectionFaceColor);
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		int parallelYOffset = ParallelYOffset;
		Color color = black;
		if (_bAdded)
		{
			color = Color.Green;
		}
		else if (_bDeleted)
		{
			color = Color.Blue;
		}
		else if (_bChanged)
		{
			color = Color.Red;
		}
		else if (_bAccepted)
		{
			color = Color.Gold;
		}
		using Pen pen = new Pen(black);
		e.Graphics.DrawLine(pen, new Point(num3, base.AbsoluteBounds.Top - _nYOffsetTop), new Point(num3, base.AbsoluteBounds.Bottom));
		if (Parallel)
		{
			if (num4 > num3 || _listSegmentHeight.Count <= 0 || _listSegmentHeight[0] > 0)
			{
				e.Graphics.DrawLine(pen, new Point(num3, num - _nPinLen - parallelYOffset), new Point(num3, num));
				e.Graphics.DrawLine(pen, new Point(x, num5 - parallelYOffset), new Point(x, num5 + parallelYOffset));
				e.Graphics.DrawLine(pen, new Point(num4, num6 - parallelYOffset), new Point(num4, num6 + parallelYOffset));
				using Pen pen2 = new Pen(color);
				e.Graphics.DrawLine(pen2, new Point(num3, num6 - parallelYOffset), new Point(num4, num6 - parallelYOffset));
				e.Graphics.DrawLine(pen2, new Point(num3, num6 + parallelYOffset), new Point(num4, num6 + parallelYOffset));
			}
			using (Pen pen3 = new Pen(color))
			{
				e.Graphics.DrawLine(pen3, new Point(num3, num5 - parallelYOffset), new Point(x, num5 - parallelYOffset));
				e.Graphics.DrawLine(pen3, new Point(num3, num5 + parallelYOffset), new Point(x, num5 + parallelYOffset));
			}
			num7 += parallelYOffset;
			num8 -= parallelYOffset;
		}
		else
		{
			using Pen pen4 = new Pen(color);
			if (num4 > num3 || _listSegmentHeight.Count <= 0 || _listSegmentHeight[0] > 0)
			{
				e.Graphics.DrawLine(pen4, new Point(num3, num - _nPinLen), new Point(num3, num));
				e.Graphics.DrawLine(pen4, new Point(num3, num6), new Point(num4, num6));
			}
			e.Graphics.DrawLine(pen4, new Point(num3, num5), new Point(x, num5));
		}
		for (int i = 0; i < _listSegmentPos.Count; i++)
		{
			int num9 = num2 + _listSegmentPos[i];
			int num10 = _listSegmentHeight[i];
			num10 = ((num10 <= 0) ? num8 : (num10 + base.AbsoluteBounds.Top));
			if (i == _listSegmentPos.Count - 1)
			{
				y = num5 + _nPinLenLast;
			}
			e.Graphics.DrawLine(pen, new Point(num9, num7), new Point(num9, y));
			if (num9 <= num4)
			{
				e.Graphics.DrawLine(pen, new Point(num9, num10), new Point(num9, num8));
			}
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
			case KindOfToolBoxItem.Branch:
				if (pos == Pos.BeforeElement)
				{
					return true;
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
			r.Location = new Point(absoluteBounds.Location.X - base.Adapter.GridSize / 2, absoluteBounds.Location.Y);
			r.Height = PinLen - ParallelYOffset;
			r.Width = base.Adapter.GridSize;
			r = ExtentToPredecesssor(r);
			break;
		case Pos.AfterElement:
			r.Location = new Point(absoluteBounds.Location.X - base.Adapter.GridSize / 2, absoluteBounds.Top + _nHeight - _nPinLenLast + 1);
			r.Height = base.Adapter.GridSize - 2;
			r.Width = base.Adapter.GridSize;
			break;
		default:
			return false;
		}
		return r.Contains(p);
	}
}
