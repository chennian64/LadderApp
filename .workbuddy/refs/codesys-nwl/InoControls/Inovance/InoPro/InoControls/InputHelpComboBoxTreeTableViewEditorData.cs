using System;

namespace Inovance.InoPro.InoControls;

public class InputHelpComboBoxTreeTableViewEditorData
{
	private string _stText;

	private object _tag;

	public object Tag => _tag;

	public string Text => _stText;

	public InputHelpComboBoxTreeTableViewEditorData(string stText, object tag)
	{
		if (stText == null)
		{
			throw new ArgumentNullException("stText");
		}
		_stText = stText;
		_tag = tag;
	}
}
