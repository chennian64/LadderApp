#define DEBUG
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;

internal sealed class MessageTreeTableViewEditor : MultiLineTextBoxTreeTableViewEditor
{
	private ITextListRowAdapter _textListRowAdapter;

	public override Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		Control control = base.BeginEdit(node, nColumnIndex, cImmediate, ref bEditComplete);
		_textListRowAdapter = node.CellValues[nColumnIndex] as ITextListRowAdapter;
		if (control is TextBox && _textListRowAdapter != null)
		{
			TextBox textBox = (TextBox)control;
			textBox.Text = _textListRowAdapter.Default;
			if (_textListRowAdapter.Default == null)
			{
				textBox.Text = string.Empty;
			}
		}
		return control;
	}

	public override object AcceptEdit(TreeTableViewNode node, Control control)
	{
		object result = null;
		string stText = string.Empty;
		if (control is TextBox)
		{
			stText = ((TextBox)control).Text;
		}
		if (_textListRowAdapter != null)
		{
			switch (_textListRowAdapter.State)
			{
			case TextListRowState.Existing:
				result = new ModifiedTextListRowAdapter(_textListRowAdapter.ID, stText);
				break;
			case TextListRowState.NotExisting:
				result = new NewCreatedTextListRowAdapter(_textListRowAdapter.ID, stText);
				break;
			default:
				Debug.Assert(condition: false, "Unexpected state of modfied ITextListRowAdapter instance");
				break;
			}
		}
		return result;
	}
}
