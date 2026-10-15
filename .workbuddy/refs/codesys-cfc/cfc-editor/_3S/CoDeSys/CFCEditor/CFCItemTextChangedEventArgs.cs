using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

public class CFCItemTextChangedEventArgs : EventArgs
{
	private ICFCItem _item;

	private string _text;

	private string _oldText;

	public ICFCItem Item => _item;

	public string Text => _text;

	public string OldText => _oldText;

	public CFCItemTextChangedEventArgs(ICFCItem item, string text, string oldText)
	{
		_item = item;
		_text = text;
		_oldText = oldText;
	}
}
