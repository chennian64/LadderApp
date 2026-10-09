using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class IconTextBoxTreeTableViewEditor : TextBoxTreeTableViewEditor
{
	private static readonly ITreeTableViewEditor s_textBox = new IconTextBoxTreeTableViewEditor();

	public new static ITreeTableViewEditor TextBox => s_textBox;

	public override object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Tag is IconLabelTreeTableViewCellData)
		{
			IconLabelTreeTableViewCellData iconLabelTreeTableViewCellData = (IconLabelTreeTableViewCellData)control.Tag;
			if (iconLabelTreeTableViewCellData.Label != null)
			{
				return new IconLabelTreeTableViewCellData(iconLabelTreeTableViewCellData.Image, ConvertFromString(control.Text, iconLabelTreeTableViewCellData.Label.GetType()));
			}
		}
		return null;
	}

	public override Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node.CellValues[nModelColumnIndex] is IconLabelTreeTableViewCellData tag)
		{
			Control control = base.BeginEdit(node, nModelColumnIndex, cImmediate, ref bEditComplete);
			control.Tag = tag;
			return control;
		}
		return null;
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is IconLabelTreeTableViewCellData iconLabelTreeTableViewCellData))
		{
			return string.Empty;
		}
		return iconLabelTreeTableViewCellData.Label.ToString();
	}
}
