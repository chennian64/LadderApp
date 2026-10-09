using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ExpressionTextBoxTreeTableViewEditor : TextBoxTreeTableViewEditor
{
	private static ITreeTableViewEditor s_textBox = new ExpressionTextBoxTreeTableViewEditor();

	public new static ITreeTableViewEditor TextBox => s_textBox;

	public override object AcceptEdit(TreeTableViewNode node, Control control)
	{
		return control.Text;
	}
}
