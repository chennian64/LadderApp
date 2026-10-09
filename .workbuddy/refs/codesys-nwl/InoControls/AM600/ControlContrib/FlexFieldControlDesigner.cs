using System.Collections;
using System.Windows.Forms.Design;
using System.Windows.Forms.Design.Behavior;

namespace AM600.ControlContrib;

internal class FlexFieldControlDesigner : ControlDesigner
{
	public override SelectionRules SelectionRules
	{
		get
		{
			if (((FlexFieldControl)Control).AutoHeight)
			{
				return SelectionRules.Moveable | SelectionRules.Visible | SelectionRules.LeftSizeable | SelectionRules.RightSizeable;
			}
			return SelectionRules.AllSizeable | SelectionRules.Moveable | SelectionRules.Visible;
		}
	}

	public override IList SnapLines
	{
		get
		{
			FlexFieldControl flexFieldControl = (FlexFieldControl)Control;
			IList snapLines = base.SnapLines;
			snapLines.Add(new SnapLine(SnapLineType.Baseline, flexFieldControl.Baseline));
			return snapLines;
		}
	}
}
