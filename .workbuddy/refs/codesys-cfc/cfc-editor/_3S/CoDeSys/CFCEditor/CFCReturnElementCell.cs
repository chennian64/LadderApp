using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCReturnElementCell : CFCBasicElementCell, ICFCReturnElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	public CFCReturnElementCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId, bHasExecutionOrder: true)
	{
	}

	internal override CFCTextCell GetNameTextCell()
	{
		return GetTextCellOfSimpleElement();
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Rectangle rectangle = new Rectangle(absoluteBounds.Left, absoluteBounds.Top, base.Adapter.GridSize, absoluteBounds.Height);
		Rectangle rectangle2 = new Rectangle(absoluteBounds.Right - base.Adapter.GridSize, absoluteBounds.Top, base.Adapter.GridSize, absoluteBounds.Height);
		DrawBorder(rect: new Rectangle(absoluteBounds.Left + base.Adapter.GridSize, absoluteBounds.Top, absoluteBounds.Width - 2 * base.Adapter.GridSize, absoluteBounds.Height), g: e.Graphics);
		Point[] points = new Point[3]
		{
			new Point(rectangle.Right, rectangle.Top),
			new Point(rectangle.Left, (rectangle.Top + rectangle.Bottom) / 2),
			new Point(rectangle.Right, rectangle.Bottom)
		};
		Point[] points2 = new Point[3]
		{
			new Point(rectangle2.Left, rectangle2.Top),
			new Point(rectangle2.Right, (rectangle2.Top + rectangle2.Bottom) / 2),
			new Point(rectangle2.Left, rectangle2.Bottom)
		};
		using (Brush brush = new SolidBrush(base.BackColor))
		{
			using Pen pen = new Pen(base.DarkBackColor);
			e.Graphics.FillPolygon(brush, points);
			e.Graphics.FillPolygon(brush, points2);
			e.Graphics.DrawPolygon(pen, points);
			e.Graphics.DrawPolygon(pen, points2);
		}
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
		DrawBreakpointIfSet(e.Graphics, bOffset: false);
		DrawCurrentStatementIfSet(e.Graphics, bOffset: false);
		DrawExecutionOrder(e.Graphics, bOffset: false);
		DrawMessageIndications(e.Graphics);
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return null;
	}

	public override GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction)
	{
		if (direction == GfxDirection.Left)
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			return base.Adapter.GetCellForItem(val.Inputs[0].Id);
		}
		return this;
	}

	public override CFCTextCell GetTextCellForPinCell(CFCPinCell pinCell)
	{
		return null;
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
