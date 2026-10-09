using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCEditor;

public class MyCheckBoxTreeTableViewEditor : ITreeTableViewEditor
{
	private static ITreeTableViewEditor s_checkBox = new MyCheckBoxTreeTableViewEditor();

	public static ITreeTableViewEditor CheckBox => s_checkBox;

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (nColumnIndex == 2 && !(node.CellValues[1] as MyCheckBoxTreeTableViewCellData).Checked)
		{
			return null;
		}
		if (node.CellValues[nColumnIndex] is MyCheckBoxTreeTableViewCellData tag)
		{
			TextBox result = new TextBox
			{
				Bounds = Rectangle.Empty,
				Tag = tag
			};
			bEditComplete = true;
			return result;
		}
		return null;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Tag is MyCheckBoxTreeTableViewCellData && control.Tag is MyCheckBoxTreeTableViewCellData myCheckBoxTreeTableViewCellData)
		{
			return new MyCheckBoxTreeTableViewCellData(!myCheckBoxTreeTableViewCellData.Checked, myCheckBoxTreeTableViewCellData.Hidden, myCheckBoxTreeTableViewCellData.IsCategory);
		}
		return null;
	}

	public virtual bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return true;
	}
}
