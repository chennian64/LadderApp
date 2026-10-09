using System.Collections;
using System.Windows.Forms.Design;
using System.Windows.Forms.Design.Behavior;

namespace Inovance.InoPro.InoControls;

internal class IPAddressControlDesigner : ControlDesigner
{
	public override SelectionRules SelectionRules
	{
		get
		{
			if (Control.AutoSize)
			{
				return SelectionRules.Moveable | SelectionRules.Visible;
			}
			return SelectionRules.AllSizeable | SelectionRules.Moveable | SelectionRules.Visible;
		}
	}

	public override IList SnapLines
	{
		get
		{
			IPAddressControl iPAddressControl = (IPAddressControl)Control;
			IList snapLines = base.SnapLines;
			snapLines.Add(new SnapLine(SnapLineType.Baseline, iPAddressControl.Baseline));
			return snapLines;
		}
	}
}
