using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

public class ShadowItemEventArgs : EventArgs
{
	private ICFCItem _item;

	private bool _bLeft;

	public ICFCItem Item => _item;

	public bool Left => _bLeft;

	public ShadowItemEventArgs(ICFCItem item, bool bLeft)
	{
		_item = item;
		_bLeft = bLeft;
	}
}
