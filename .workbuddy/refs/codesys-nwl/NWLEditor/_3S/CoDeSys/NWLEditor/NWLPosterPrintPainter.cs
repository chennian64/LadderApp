using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLPosterPrintPainter : AbstractNWLPrintPainter
{
	public NWLPosterPrintPainter(INWLImplementationObject impl, NWLEditor editor)
		: base(impl, editor)
	{
	}

	protected override bool PrintPage(IPrintContext ctx, GfxEdPrintNWL print, out int nConsumedHeight)
	{
		int num = 0;
		int num2 = ctx.FullPageRect.Height - ctx.ThisPageRect.Height;
		if (base.Page == 0)
		{
			int num3 = ctx.FullPageRect.Height - ctx.ThisPageRect.Height;
			for (int i = 0; i < base.Cells.Count; i++)
			{
				GfxCell gfxCell = base.Cells[i];
				if (num2 + gfxCell.Height > ctx.FullPageRect.Height)
				{
					num += ctx.FullPageRect.Height - num2;
					int num4 = ((gfxCell.Height <= ctx.FullPageRect.Height) ? gfxCell.Height : (gfxCell.Height % ctx.FullPageRect.Height));
					num2 = num4;
				}
				else
				{
					num2 += gfxCell.Height;
				}
				gfxCell.Location = new Point(gfxCell.Location.X, gfxCell.Location.Y + num + num3);
			}
		}
		return print.PrintPage(ctx.Graphics, ctx.FullPageRect, out nConsumedHeight);
	}
}
