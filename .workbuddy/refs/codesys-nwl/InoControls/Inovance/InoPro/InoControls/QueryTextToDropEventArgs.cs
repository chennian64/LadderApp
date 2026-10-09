using System;

namespace Inovance.InoPro.InoControls;

public class QueryTextToDropEventArgs : EventArgs
{
	private int _offset;

	private string _textToDrop;

	public int Offset => _offset;

	public string TextToDrop
	{
		get
		{
			return _textToDrop;
		}
		set
		{
			_textToDrop = value;
		}
	}

	public QueryTextToDropEventArgs(string textToDrop, int offset)
	{
		_textToDrop = textToDrop;
		_offset = offset;
	}
}
