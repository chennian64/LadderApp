using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCBranchPostCell : SFCCell
{
	private long _lId;

	private SFCBranchCell _sfcBranchCell;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public SFCBranchPostCell(SFCGfxAdapter adapter, long lId, SFCBranchCell sfcBranchCell)
		: base(adapter)
	{
		_lId = lId;
		_sfcBranchCell = sfcBranchCell;
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		Color black = Color.Black;
		_ = SelectionFaceColor;
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(2, 0);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds);
		}
		if (!UserCanSelect || !CanHoover || this != base.Adapter.Control.HoveredCell || base.Adapter.HangingDropStartCell != null)
		{
			return;
		}
		using Pen pen = new Pen(black);
		int num = (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top) / 2;
		if (_sfcBranchCell.Parallel)
		{
			int parallelYOffset = _sfcBranchCell.ParallelYOffset;
			e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num - parallelYOffset), new Point(base.AbsoluteBounds.Right, num - parallelYOffset));
			e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num + parallelYOffset), new Point(base.AbsoluteBounds.Right, num + parallelYOffset));
		}
		else
		{
			e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num), new Point(base.AbsoluteBounds.Right, num));
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		_ = base.AbsoluteBounds;
		PaintDebugInfo(e);
		Color black = Color.Black;
		Color selectionFaceColor = SelectionFaceColor;
		selectionFaceColor = (base.Selected ? SelectionFaceColor : base.ForeColor);
		if (base.Selected)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(1, -1);
			using Brush brush = new SolidBrush(selectionFaceColor);
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		bool flag = UserCanSelect && CanHoover && this == base.Adapter.Control.HoveredCell && base.Adapter.HangingDropStartCell == null;
		using Pen pen = new Pen(black);
		if ((base.Focused && !flag) || base.Selected)
		{
			int num = (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top) / 2;
			if (_sfcBranchCell.Parallel)
			{
				int parallelYOffset = _sfcBranchCell.ParallelYOffset;
				e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num - parallelYOffset), new Point(base.AbsoluteBounds.Right, num - parallelYOffset));
				e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num + parallelYOffset), new Point(base.AbsoluteBounds.Right, num + parallelYOffset));
			}
			else
			{
				e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left, num), new Point(base.AbsoluteBounds.Right, num));
			}
		}
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
		{
			if (bAlternative)
			{
				return base.Adapter.GetCell(base.ItemId);
			}
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCBranch val = (ISFCBranch)(object)((element2 is ISFCBranch) ? element2 : null);
			if (val != null && val.SegmentCount > 0)
			{
				ISFCSegment segment = val.GetSegment(0);
				if (((ISFCContainer)segment).Count > 0)
				{
					ISFCElement element3 = (ISFCElement)(object)segment.GetElement(((ISFCContainer)segment).Count - 1);
					return base.Adapter.GetCell(((ISFCItem)element3).Id, 1);
				}
			}
			break;
		}
		case GfxDirection.Down:
		{
			ISFCItem val2 = base.Item;
			bool bSibling = false;
			if (bAlternative)
			{
				ISFCElement val3 = (ISFCElement)(object)FindParent(base.Item);
				if (val3 != null)
				{
					val2 = (ISFCItem)(object)val3;
				}
				else
				{
					bSibling = false;
					val2 = (ISFCItem)(object)FindSuccessor(val2, out bSibling);
				}
				ISFCElement element4 = base.Adapter.Implementation.GetElement(val2);
				ISFCBranch val4 = (ISFCBranch)(object)((element4 is ISFCBranch) ? element4 : null);
				if (val4 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val4).Id, (!bSibling) ? 1 : 0);
				}
			}
			bSibling = false;
			ISFCElement val5 = FindSuccessor(val2, out bSibling);
			if (val5 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val5).Id, (!bSibling) ? 1 : 0);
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
}
