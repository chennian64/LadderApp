#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLDropTargetConnectorCell : AbstractNWLConnectorCell
{
	public override bool UserCanSelect => true;

	public override bool CanDelete
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public NWLDropTargetConnectorCell()
	{
	}

	public NWLDropTargetConnectorCell(long lItemId)
		: base(lItemId)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = (base.Selected ? ControlPaint.Dark(color) : Color.DarkGray);
		e.Graphics.FillRectangle(PaintObjects.GetBrush(color), base.AbsoluteBounds);
		e.Graphics.DrawRectangle(PaintObjects.GetPen(color2), base.AbsoluteBounds);
		bool bHover = true;
		if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			bHover = true;
			Rectangle absoluteBounds = base.AbsoluteBounds;
			e.Graphics.FillRectangle(Brushes.LightGray, absoluteBounds);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(-1, -1);
			absoluteBounds2.Height++;
			absoluteBounds2.Width++;
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds2, color2, color);
		}
		if (base.StartPoint)
		{
			DrawStartPoint(e, bHover);
		}
		else if (base.PossibleEndPoint)
		{
			DrawPossibleEndPoint(e, bHover);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	public override void DrawStartPoint(PaintEventArgs e, bool bHover)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (bHover)
		{
			absoluteBounds.Inflate(2, 2);
		}
		e.Graphics.FillRectangle(Brushes.Salmon, absoluteBounds);
	}

	public override void DrawPossibleEndPoint(PaintEventArgs e, bool bHover)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (bHover)
		{
			absoluteBounds.Inflate(2, 2);
		}
		e.Graphics.FillRectangle(Brushes.LightBlue, absoluteBounds);
	}

	public override Pos GetDropPosition(object o, Point p)
	{
		if (o == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(o, Pos.Inside) && Contains(Pos.Inside, p, out var _))
		{
			return Pos.Inside;
		}
		return Pos.None;
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null && o is IToolBoxItem)
		{
			if (!(o is NWLToolBoxItem nWLToolBoxItem))
			{
				return false;
			}
			if (pos == Pos.Inside && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated || nWLToolBoxItem.IsBox || nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilSet || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch || nWLToolBoxItem == NWLToolBoxItem.Jump || nWLToolBoxItem == NWLToolBoxItem.Return))
			{
				return true;
			}
			if (o == NWLToolBoxItem.LDBranchPoint && pos == Pos.Inside && base.Control.Parent is NWLEditor)
			{
				if ((base.Control.Parent as NWLEditor).BranchStartPoint == null)
				{
					return true;
				}
				if (!base.PossibleEndPoint)
				{
					return false;
				}
				if (base.AcceptsBranchEnd)
				{
					return true;
				}
			}
		}
		return false;
	}

	public override void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			Rectangle r;
			bool num = Contains(Pos.Inside, dropPoint, out r);
			if (num)
			{
				r.Inflate(1, 1);
			}
			Brush brush = Brushes.LightGray;
			if (num)
			{
				brush = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
	}

	public override bool Contains(Pos position, Point p, out Rectangle r)
	{
		if (position == Pos.Inside)
		{
			r = base.AbsoluteBounds;
			return r.Contains(p);
		}
		r = default(Rectangle);
		return false;
	}
}
