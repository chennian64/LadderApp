using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class FakeNWLNetworkCell : NWLNetworkCell
{
	public override bool UserCanSelect => false;

	public FakeNWLNetworkCell(long lItemId)
		: base(lItemId)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		if (base.DeletedNWsAfter > 0)
		{
			string s = "<" + base.DeletedNWsAfter + " deleted>";
			Point absoluteLocation = base.AbsoluteLocation;
			absoluteLocation.Y = 2;
			Font font = new Font(Options.Singleton.MarginFont, Options.Singleton.MarginFontSize, Options.Singleton.MarginFontStyle);
			e.Graphics.DrawString(s, font, PaintObjects.GetBrush(NWLOptions.Deleted), absoluteLocation);
		}
	}
}
