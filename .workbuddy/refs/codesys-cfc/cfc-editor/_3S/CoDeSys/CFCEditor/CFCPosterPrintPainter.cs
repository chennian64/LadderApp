using System.Drawing;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPosterPrintPainter : AbstractCFCPrintPainter
{
	public CFCPosterPrintPainter(GfxEdAdapter adapter, float scale)
		: base(adapter, scale)
	{
	}

	protected override bool PrintPage(IPrintContext ctx, CFCGfxEdPrint print, out int nConsumedHeight)
	{
		if (ctx.ThisPageRect.Height < ctx.FullPageRect.Height)
		{
			nConsumedHeight = ctx.ThisPageRect.Height;
			return true;
		}
		if (base.Page == 1)
		{
			Rectangle subsequentPageRect = ApplyScaling(ctx.FullPageRect, base.Scale);
			Rectangle firstPageRect = ApplyScaling(ctx.ThisPageRect, base.Scale);
			RefreshPageCount(firstPageRect, subsequentPageRect);
			LDictionary<long, object> alreadyMoved = new LDictionary<long, object>();
			LDictionary<long, object> alreadyMoved2 = new LDictionary<long, object>();
			for (int i = subsequentPageRect.Width; !AdjustToPageHorizontally(i, alreadyMoved); i += subsequentPageRect.Width)
			{
			}
			for (int j = firstPageRect.Height; !AdjustToPageVertically(j, alreadyMoved2); j += subsequentPageRect.Height)
			{
			}
			_impl.RoutingPaths.ClearControlpoints();
			_impl.RoutingPaths.Clear();
			_adapter.Validate();
			if (base.Scale != 1f)
			{
				_control.ZoomFactor = base.Scale;
			}
		}
		return print.PrintPage(ctx.Graphics, ctx.FullPageRect, base.Scale, out nConsumedHeight);
	}
}
