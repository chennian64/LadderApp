using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCEditor;

public class MyIconTextBoxTreeTableViewEditor : TextBoxTreeTableViewEditor
{
	private static ITreeTableViewEditor s_textBox = new MyIconTextBoxTreeTableViewEditor();

	public new static ITreeTableViewEditor TextBox => s_textBox;

	public override Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node.CellValues[nColumnIndex] is MyIconLabelTreeTableViewCellData tag)
		{
			Control control = base.BeginEdit(node, nColumnIndex, cImmediate, ref bEditComplete);
			control.Tag = tag;
			return control;
		}
		return null;
	}

	public override object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Tag is MyIconLabelTreeTableViewCellData)
		{
			MyIconLabelTreeTableViewCellData myIconLabelTreeTableViewCellData = (MyIconLabelTreeTableViewCellData)control.Tag;
			if (myIconLabelTreeTableViewCellData.Label != null)
			{
				object label = ConvertFromString(control.Text, myIconLabelTreeTableViewCellData.Label.GetType());
				return new MyIconLabelTreeTableViewCellData(myIconLabelTreeTableViewCellData.Image, label, myIconLabelTreeTableViewCellData.IsCategory);
			}
		}
		return null;
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is MyIconLabelTreeTableViewCellData myIconLabelTreeTableViewCellData))
		{
			return string.Empty;
		}
		return myIconLabelTreeTableViewCellData.Label.ToString();
	}
}
