using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GfxContainerCell : GfxBoxCell
{
	public override bool UserCanSelect => false;

	protected override void OnPaintBelowCellLayer(PaintEventArgs e)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
	}
}
