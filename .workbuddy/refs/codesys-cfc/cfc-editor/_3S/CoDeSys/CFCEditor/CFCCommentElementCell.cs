using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCCommentElementCell : CFCBasicElementCell, ICFCCommentElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	public CFCCommentElementCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId, bHasExecutionOrder: false)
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
		DrawBorder(e.Graphics, base.AbsoluteBounds);
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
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
