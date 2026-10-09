using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.VisualStyles;

namespace Inovance.InoPro.InoControls;

public class CheckBoxTreeTableViewEditor : ITreeTableViewEditor
{
	private static ITreeTableViewEditor s_checkBox = new CheckBoxTreeTableViewEditor();

	public static ITreeTableViewEditor CheckBox => s_checkBox;

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Tag is bool)
		{
			return !(bool)control.Tag;
		}
		if (control.Tag is CheckBoxState)
		{
			switch ((CheckBoxState)control.Tag)
			{
			case CheckBoxState.UncheckedNormal:
			case CheckBoxState.UncheckedHot:
			case CheckBoxState.UncheckedPressed:
				return CheckBoxState.CheckedNormal;
			case CheckBoxState.CheckedNormal:
			case CheckBoxState.CheckedHot:
			case CheckBoxState.CheckedPressed:
				return CheckBoxState.UncheckedNormal;
			case CheckBoxState.MixedNormal:
			case CheckBoxState.MixedHot:
			case CheckBoxState.MixedPressed:
				return CheckBoxState.CheckedNormal;
			}
		}
		return null;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		TextBox result = new TextBox
		{
			Bounds = Rectangle.Empty,
			Tag = node.CellValues[nModelColumnIndex]
		};
		bEditComplete = true;
		return result;
	}

	public virtual bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return true;
	}
}
