using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class SplitContainerDpiAware : SplitContainer
{
	protected override void ScaleControl(SizeF factor, BoundsSpecified specified)
	{
		base.ScaleControl(factor, specified);
		if (base.SplitterDistance != base.SplitterDistance)
		{
			return;
		}
		if (base.Orientation == Orientation.Vertical)
		{
			if (base.FixedPanel == FixedPanel.Panel1)
			{
				base.SplitterDistance = (int)Math.Round((float)base.Panel1.Width * factor.Width);
			}
			else if (base.FixedPanel == FixedPanel.Panel2)
			{
				base.SplitterDistance = base.Width - (int)Math.Round((float)base.Panel2.Width * factor.Width);
			}
		}
		else if (base.FixedPanel == FixedPanel.Panel1)
		{
			base.SplitterDistance = (int)Math.Round((float)base.Panel1.Height * factor.Height);
		}
		else if (base.FixedPanel == FixedPanel.Panel2)
		{
			base.SplitterDistance = base.Height - (int)Math.Round((float)base.Panel2.Height * factor.Height);
		}
	}
}
