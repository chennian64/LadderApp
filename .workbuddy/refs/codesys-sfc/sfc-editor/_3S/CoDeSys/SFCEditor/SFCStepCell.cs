#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.SFCEditor;

public class SFCStepCell : SFCMonitoringCell, ISFCDropCell
{
	private bool _bInitStep;

	private bool _bMainAction;

	private int _nActionPinLength;

	private int _nActionPinOffset;

	private int _nTopPinXOffset;

	private int _nYOffset;

	private int _nLowerPinHeight;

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

	public int ActionPinLength
	{
		get
		{
			return _nActionPinLength;
		}
		set
		{
			_nActionPinLength = value;
		}
	}

	public int ActionPinOffset
	{
		get
		{
			return _nActionPinOffset;
		}
		set
		{
			_nActionPinOffset = value;
		}
	}

	public bool InitStep
	{
		get
		{
			return _bInitStep;
		}
		set
		{
			_bInitStep = value;
		}
	}

	public bool MainAction
	{
		get
		{
			return _bMainAction;
		}
		set
		{
			_bMainAction = value;
		}
	}

	public override Rectangle LayoutRectangle => new Rectangle(0, -YOffset, Math.Max(base.Width + _nActionPinLength, base.Width + ((DebugRect.Width > 0) ? (SFCCell.SHADOW_WIDTH + DebugRect.Width) : 0)), base.Height + YOffset + LowerPinHeight);

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			int width = Math.Max(base.Width + _nActionPinLength, base.Width + SFCCell.SHADOW_WIDTH + DebugRect.Width);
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

	private Rectangle AbsoluteStepRect => base.AbsoluteBounds;

	public override int LineX => TopPinXOffset;

	public override int LineY => -_nYOffset;

	public override int LineHeight => _nYOffset + base.Height + _nLowerPinHeight;

	public SFCStepCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
		InitStep = false;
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
		case GfxDirection.Right:
		{
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val5 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
			if (val5.ActionCount > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val5.GetActionAssociation(0)).Id);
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
		Color color = ((!base.Selected) ? (OnlineActive ? base.OnlineActiveColor : base.ForeColor) : (OnlineActive ? base.ActiveSelectionColor : SelectionFaceColor));
		Color color2 = ControlPaint.Dark(color);
		int x = base.AbsoluteBounds.Left + TopPinXOffset;
		Rectangle absoluteStepRect = AbsoluteStepRect;
		using (Pen pen = new Pen(Color.Black))
		{
			e.Graphics.DrawLine(pen, new Point(x, absoluteStepRect.Top - YOffset), new Point(x, absoluteStepRect.Top));
			e.Graphics.DrawLine(pen, new Point(x, absoluteStepRect.Bottom), new Point(x, absoluteStepRect.Bottom + LowerPinHeight));
			if (ActionPinLength > 0)
			{
				e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Right, base.AbsoluteBounds.Top + ActionPinOffset), new Point(base.AbsoluteBounds.Right + ActionPinLength, base.AbsoluteBounds.Top + ActionPinOffset));
			}
		}
		int num = -2 * base.Adapter.PixelSize;
		float width = (base.Selected ? 4f : 1f);
		using (Brush brush = new SolidBrush(color))
		{
			using (Pen pen2 = new Pen(color2, width))
			{
				e.Graphics.FillRectangle(brush, absoluteStepRect);
				e.Graphics.DrawRectangle(pen2, absoluteStepRect);
				if (InitStep)
				{
					Rectangle rect = absoluteStepRect;
					rect.Inflate(num, num);
					e.Graphics.DrawRectangle(pen2, rect);
				}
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
				Rectangle rect2 = absoluteStepRect;
				rect2.Inflate(1, 1);
				e.Graphics.DrawRectangle(pen3, rect2);
			}
		}
		if (!MainAction)
		{
			return;
		}
		int num2 = base.Adapter.GridSize / 2;
		using Pen pen4 = new Pen(color2);
		Point[] array = new Point[3];
		array[0].X = base.AbsoluteBounds.Right;
		array[0].Y = base.AbsoluteBounds.Top;
		array[1].X = array[0].X;
		array[1].Y = array[0].Y + num2;
		array[2].X = array[0].X - num2;
		array[2].Y = array[0].Y;
		using (Brush brush2 = new SolidBrush(color2))
		{
			e.Graphics.FillPolygon(brush2, array);
		}
		e.Graphics.DrawPolygon(pen4, array);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteStepRect = AbsoluteStepRect;
			if (base.Selected)
			{
				if (_bInitStep)
				{
					absoluteStepRect.Inflate(-6, -6);
				}
				else
				{
					absoluteStepRect.Inflate(-4, -4);
				}
			}
			else
			{
				absoluteStepRect.Inflate(-3, -3);
				absoluteStepRect.Width++;
				absoluteStepRect.Height++;
			}
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteStepRect);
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
			if (AcceptDropAt(objectToDrop, Pos.StepEntry) && Contains(Pos.StepEntry, p, out var r))
			{
				return Pos.StepEntry;
			}
			if (AcceptDropAt(objectToDrop, Pos.StepExit) && Contains(Pos.StepExit, p, out r))
			{
				return Pos.StepExit;
			}
			if (AcceptDropAt(objectToDrop, Pos.StepActive) && Contains(Pos.StepActive, p, out r))
			{
				return Pos.StepActive;
			}
			if (AcceptDropAt(objectToDrop, Pos.StepEmptyActionBlock) && Contains(Pos.StepEmptyActionBlock, p, out r))
			{
				return Pos.StepEmptyActionBlock;
			}
			if (AcceptDropAt(objectToDrop, Pos.BeforeElement) && Contains(Pos.BeforeElement, p, out r))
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
			ISFCItem item = base.Item;
			ISFCStep val = (ISFCStep)(object)((item is ISFCStep) ? item : null);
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
			case KindOfToolBoxItem.Action:
				if (pos == Pos.StepEntry && string.IsNullOrEmpty(val.EntryAction.Value.Value))
				{
					return true;
				}
				if (pos == Pos.StepExit && string.IsNullOrEmpty(val.ExitAction.Value.Value))
				{
					return true;
				}
				if (pos == Pos.StepActive && !MainAction)
				{
					return true;
				}
				if (pos == Pos.StepEmptyActionBlock && val.ActionCount <= 0)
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
		if (AcceptDropAt(dropObj, Pos.StepEntry))
		{
			bool flag = Contains(Pos.StepEntry, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			if (flag)
			{
				brush = Brushes.LightGreen;
				r.Inflate(1, 1);
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.StepExit))
		{
			bool flag = Contains(Pos.StepExit, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			if (flag)
			{
				brush = Brushes.LightGreen;
				r.Inflate(1, 1);
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.StepActive))
		{
			bool flag = Contains(Pos.StepActive, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			if (flag)
			{
				brush = Brushes.LightGreen;
				r.Inflate(1, 1);
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.StepEmptyActionBlock))
		{
			bool flag = Contains(Pos.StepEmptyActionBlock, dropPoint, out r);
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
		ISFCItem item = base.Item;
		ISFCStep val = (ISFCStep)(object)((item is ISFCStep) ? item : null);
		r = default(Rectangle);
		SFCInternalActionCell sFCInternalActionCell = base.Adapter.GetCell(((ISFCItem)val.EntryAction).Id) as SFCInternalActionCell;
		Debug.Assert(sFCInternalActionCell != null);
		SFCInternalActionCell sFCInternalActionCell2 = base.Adapter.GetCell(((ISFCItem)val.ExitAction).Id) as SFCInternalActionCell;
		Debug.Assert(sFCInternalActionCell2 != null);
		switch (position)
		{
		case Pos.StepEntry:
			r = sFCInternalActionCell.AbsoluteBounds;
			break;
		case Pos.StepExit:
			r = sFCInternalActionCell2.AbsoluteBounds;
			break;
		case Pos.StepActive:
			r = sFCInternalActionCell2.AbsoluteBounds;
			r.Offset(0, -base.Height + r.Height);
			break;
		case Pos.StepEmptyActionBlock:
			r = sFCInternalActionCell2.AbsoluteBounds;
			r.Offset(r.Width + 4, base.Top + base.Height / 2 - (r.Top + r.Height / 2));
			break;
		case Pos.BeforeElement:
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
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
		}
		case Pos.AfterElement:
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			r.Location = new Point(absoluteBounds.Location.X + LineX - base.Adapter.GridSize / 2, absoluteBounds.Bottom);
			r.Height = base.Adapter.GridSize - 1;
			r.Width = base.Adapter.GridSize;
			break;
		}
		default:
			return false;
		}
		return r.Contains(p);
	}
}
