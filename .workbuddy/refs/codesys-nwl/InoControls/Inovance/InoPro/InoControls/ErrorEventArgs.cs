using System;

namespace Inovance.InoPro.InoControls;

public class ErrorEventArgs : EventArgs
{
	private string _errorText;

	public string ErrorText
	{
		get
		{
			return _errorText;
		}
		set
		{
			_errorText = value;
		}
	}

	public ErrorEventArgs()
	{
	}

	public ErrorEventArgs(string errorText)
		: this()
	{
		ErrorText = errorText;
	}
}
