using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCLabelElementCell : CFCBasicElementCell, ICFCLabelElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	private static readonly StringFormat s_stringFormat;

	static CFCLabelElementCell()
	{
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Center;
		s_stringFormat.LineAlignment = StringAlignment.Center;
	}

	public CFCLabelElementCell(GfxEdAdapter adapter, long nItemId)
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
		Rectangle rectangle = new Rectangle(absoluteBounds.Right - base.Adapter.GridSize, absoluteBounds.Top, base.Adapter.GridSize, absoluteBounds.Height);
		DrawBorder(e.Graphics, absoluteBounds);
		using (Font font = new Font(base.Font, FontStyle.Bold))
		{
			using Brush brush = new SolidBrush(base.DarkBackColor);
			e.Graphics.DrawString(":", font, brush, rectangle, s_stringFormat);
		}
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
		DrawBreakpointIfSet(e.Graphics, bOffset: false);
		DrawCurrentStatementIfSet(e.Graphics, bOffset: false);
		DrawExecutionOrder(e.Graphics, bOffset: false);
		DrawMessageIndications(e.Graphics);
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		if (direction == GfxDirection.Left)
		{
			return GetTextCellOfSimpleElement();
		}
		return null;
	}

	public override GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction)
	{
		if (direction == GfxDirection.Left)
		{
			return null;
		}
		return this;
	}

	public override CFCTextCell GetTextCellForPinCell(CFCPinCell pinCell)
	{
		return GetTextCellOfSimpleElement();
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
