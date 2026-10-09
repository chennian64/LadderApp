using System;

namespace Inovance.InoPro.InoControls;

internal class TextChangedEventArgs : EventArgs
{
	private int _fieldId;

	private string _text;

	public int FieldId
	{
		get
		{
			return _fieldId;
		}
		set
		{
			_fieldId = value;
		}
	}

	public string Text
	{
		get
		{
			return _text;
		}
		set
		{
			_text = value;
		}
	}
}
