using System.ComponentModel.Design;
using System.Windows.Forms.Design;

namespace Inovance.InoPro.InoControls;

internal class ExpandableGroupBoxDesigner : ParentControlDesigner
{
	public override DesignerActionListCollection ActionLists
	{
		get
		{
			if (Control != null && Control is ExpandableGroupBox)
			{
				ExpandableGroupBox expandableGroupBox = (ExpandableGroupBox)Control;
				if (!string.IsNullOrEmpty(expandableGroupBox.Name) && string.IsNullOrEmpty(expandableGroupBox.Text))
				{
					expandableGroupBox.Text = expandableGroupBox.Name;
				}
			}
			return new DesignerActionListCollection
			{
				new ExpandableGroupBoxActionList(Control)
			};
		}
	}
}
