using System;

namespace Inovance.InoPro.InoControls;

public class RegisterRecentIntellisenseComponentEventArgs : EventArgs
{
	private string _textToRegister = string.Empty;

	public string TextToRegister
	{
		get
		{
			return _textToRegister;
		}
		set
		{
			_textToRegister = value;
		}
	}

	public RegisterRecentIntellisenseComponentEventArgs(string textToRegister)
	{
		_textToRegister = textToRegister;
	}
}
