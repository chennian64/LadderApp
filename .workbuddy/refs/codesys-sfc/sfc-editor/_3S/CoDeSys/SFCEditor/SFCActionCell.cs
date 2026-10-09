using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.SFCEditor;

public class SFCActionCell : SFCMonitoringCell, ISFCDropCell
{
	private int _nXOffset;

	public int XOffset
	{
		get
		{
			return _nXOffset;
		}
		set
		{
			_nXOffset = value;
		}
	}

	public override Rectangle LayoutRectangle => new Rectangle(0, 0, base.Width + DebugRect.Width, base.Height);

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			int width = Math.Max(base.Width + SFCCell.SHADOW_WIDTH, base.Width + DebugRect.Width);
			int height = base.Height + SFCCell.SHADOW_WIDTH;
			return Rectangle.Union(new Rectangle(0, 0, width, height), displayRectangleChildren);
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
			absoluteBounds.Inflate(2, 2);
			return absoluteBounds;
		}
	}

	public SFCActionCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
		ISFCActionAssociation val = (ISFCActionAssociation)(object)((element is ISFCActionAssociation) ? element : null);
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
			ISFCElement val3 = FindPredecessor(base.Item);
			if (val3 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val3).Id);
			}
			break;
		}
		case GfxDirection.Left:
		{
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.Item.IdParent);
			ISFCStep val2 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
			return base.Adapter.GetCell(((ISFCItem)val2).Id);
		}
		case GfxDirection.Down:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCActionAssociation val = (ISFCActionAssociation)(object)((element is ISFCActionAssociation) ? element : null);
			return base.Adapter.GetCell(((ISFCItem)val.Qualifier).Id);
		}
		}
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		PaintDebugInfo(e);
		Color color = (base.Selected ? SelectionFaceColor : base.ForeColor);
		Color color2 = ControlPaint.Dark(color);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Rectangle absoluteBounds2 = base.AbsoluteBounds;
		_ = base.AbsoluteBounds.Left;
		_ = XOffset;
		using (Brush brush = new SolidBrush(color))
		{
			using Pen pen = new Pen(color2);
			absoluteBounds.Width = XOffset;
			e.Graphics.FillRectangle(brush, absoluteBounds);
			e.Graphics.DrawRectangle(pen, absoluteBounds);
		}
		color = ((!base.Selected) ? (OnlineActive ? base.OnlineActiveColor : color) : (OnlineActive ? base.ActiveSelectionColor : color));
		absoluteBounds = base.AbsoluteBounds;
		using (Brush brush2 = new SolidBrush(color))
		{
			using Pen pen2 = new Pen(color2);
			absoluteBounds.X += XOffset;
			absoluteBounds.Width -= XOffset;
			e.Graphics.FillRectangle(brush2, absoluteBounds);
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
			using (Pen pen3 = new Pen(color3, 3f))
			{
				absoluteBounds2.Inflate(-2, -2);
				e.Graphics.DrawRectangle(pen3, absoluteBounds2);
			}
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds);
		}
		if (base.Adapter.DraggedObject != null)
		{
			PaintDropPositions(e, base.Adapter.DraggedObject, base.Adapter.DropPoint);
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop != null)
		{
			if (AcceptDropAt(objectToDrop, Pos.ActionBlockBefore) && Contains(Pos.ActionBlockBefore, p, out var r))
			{
				return Pos.ActionBlockBefore;
			}
			if (AcceptDropAt(objectToDrop, Pos.ActionBlockAfter) && Contains(Pos.ActionBlockAfter, p, out r))
			{
				return Pos.ActionBlockAfter;
			}
			if (AcceptDropAt(objectToDrop, Pos.ActionAssociationBefore) && Contains(Pos.ActionAssociationBefore, p, out r))
			{
				return Pos.ActionAssociationBefore;
			}
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		if (o is IToolBoxItem && o is SFCActionToolBoxItem)
		{
			ISFCItem item = base.Item;
			ISFCActionAssociation val = (ISFCActionAssociation)(object)((item is ISFCActionAssociation) ? item : null);
			ISFCContainer obj = FindParent((ISFCItem)(object)val);
			int num = obj.Find((ISFCElement)(object)val);
			int count = obj.Count;
			if (pos == Pos.ActionBlockBefore && num == 0)
			{
				return true;
			}
			if (pos == Pos.ActionBlockAfter && num == count - 1)
			{
				return true;
			}
			if (pos == Pos.ActionAssociationBefore && num > 0)
			{
				return true;
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.ActionBlockBefore))
		{
			bool num = Contains(Pos.ActionBlockBefore, dropPoint, out r);
			r.Inflate(0, -r.Height / 3);
			Brush brush = Brushes.LightGray;
			if (num)
			{
				brush = Brushes.LightGreen;
				r.Inflate(0, 2);
				base.Adapter.HoveredSpecialCell = this;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.ActionAssociationBefore))
		{
			bool num2 = Contains(Pos.ActionAssociationBefore, dropPoint, out r);
			r.Inflate(0, -r.Height / 3);
			Brush brush = Brushes.LightGray;
			if (num2)
			{
				brush = Brushes.LightGreen;
				r.Inflate(0, 2);
				base.Adapter.HoveredSpecialCell = this;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
		if (AcceptDropAt(dropObj, Pos.ActionBlockAfter))
		{
			bool num3 = Contains(Pos.ActionBlockAfter, dropPoint, out r);
			r.Inflate(0, -r.Height / 3);
			Brush brush = Brushes.LightGray;
			if (num3)
			{
				brush = Brushes.LightGreen;
				r.Inflate(0, 2);
				base.Adapter.HoveredSpecialCell = this;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		r = default(Rectangle);
		switch (position)
		{
		case Pos.ActionBlockBefore:
			r = base.AbsoluteBounds;
			r.Inflate(0, -1);
			r.Offset(0, -r.Height / 2);
			break;
		case Pos.ActionBlockAfter:
			r = base.AbsoluteBounds;
			r.Inflate(0, -1);
			r.Offset(0, r.Height / 2 + 1);
			break;
		case Pos.ActionAssociationBefore:
			r = base.AbsoluteBounds;
			r.Inflate(0, -1);
			r.Offset(0, -r.Height / 2);
			break;
		default:
			return false;
		}
		return r.Contains(p);
	}
}
