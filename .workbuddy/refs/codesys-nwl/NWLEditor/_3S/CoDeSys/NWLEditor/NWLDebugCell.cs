using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLDebugCell : AbstractNWLBasicCell
{
	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	protected override void OnPaintBelowCellLayer(PaintEventArgs e)
	{
		base.OnPaintBelowCellLayer(e);
		Pen pen = PaintObjects.GetPen(Color.Red);
		e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
	}
}
