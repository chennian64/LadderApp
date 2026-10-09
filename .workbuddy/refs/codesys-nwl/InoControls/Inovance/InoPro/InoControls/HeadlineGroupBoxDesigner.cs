using System.ComponentModel.Design;
using System.Windows.Forms.Design;

namespace Inovance.InoPro.InoControls;

internal class HeadlineGroupBoxDesigner : ParentControlDesigner
{
	public override DesignerActionListCollection ActionLists
	{
		get
		{
			if (Control != null && Control is HeadlineGroupBox)
			{
				HeadlineGroupBox headlineGroupBox = (HeadlineGroupBox)Control;
				if (!string.IsNullOrEmpty(headlineGroupBox.Name) && string.IsNullOrEmpty(headlineGroupBox.Text))
				{
					headlineGroupBox.Text = headlineGroupBox.Name;
				}
			}
			return new DesignerActionListCollection
			{
				new HeadlineGroupBoxActionList(Control)
			};
		}
	}
}
