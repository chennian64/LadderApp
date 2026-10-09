using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLScalingPrintPainter : AbstractNWLPrintPainter
{
	private float _scaleFactor = 1f;

	public NWLScalingPrintPainter(INWLImplementationObject impl, NWLEditor editor)
		: base(impl, editor)
	{
	}

	protected override bool PrintPage(IPrintContext ctx, GfxEdPrintNWL print, out int nConsumedHeight)
	{
		int width = ctx.FullPageRect.Width;
		int num = base.MaxWidth + 1;
		if (base.Page == 0)
		{
			int width2 = ctx.FullPageRect.Width;
			int num2 = ctx.FullPageRect.Height;
			int num3 = ctx.ThisPageRect.Height;
			if (width < num)
			{
				_scaleFactor = (float)width / (float)num;
				num2 = (int)((float)num2 / _scaleFactor);
				width2 = (int)((float)width2 / _scaleFactor);
				num3 = (int)((float)num3 / _scaleFactor);
			}
			int num4 = 0;
			int num5 = num2 - num3;
			for (int i = 0; i < base.Cells.Count; i++)
			{
				GfxCell gfxCell = base.Cells[i];
				_ = gfxCell.Height;
				int height = gfxCell.Height;
				if (num5 + height > num2)
				{
					num4 += num2 - num5;
					int num6 = ((height <= num2) ? height : (height % num2));
					num5 = num6;
				}
				else
				{
					num5 += height;
				}
				gfxCell.Location = new Point(gfxCell.Location.X, gfxCell.Location.Y + num4);
			}
		}
		return print.PrintPage(ctx.Graphics, ctx.ThisPageRect, _scaleFactor, out nConsumedHeight);
	}
}
