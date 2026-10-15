#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetOwningPageAction : AbstractAction
{
	private long _itemId;

	private long _oldOwningPageId;

	private long _newOwningPageId;

	public override string Description => string.Empty;

	internal SetOwningPageAction(IHost host, long itemId, long owningPageId)
		: base(host)
	{
		_itemId = itemId;
		_newOwningPageId = owningPageId;
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(itemId);
		ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
		if (val != null)
		{
			_oldOwningPageId = val.OwningPageId;
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_itemId);
		ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
		ICFCItem obj2 = modifiableImplementationObject.Find(_oldOwningPageId);
		ICFCPage val2 = (ICFCPage)(object)((obj2 is ICFCPage) ? obj2 : null);
		if (val != null && val2 != null)
		{
			val.OwningPage = val2;
		}
		return new long[1] { _itemId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_itemId);
		ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
		ICFCItem obj2 = modifiableImplementationObject.Find(_newOwningPageId);
		ICFCPage val2 = (ICFCPage)(object)((obj2 is ICFCPage) ? obj2 : null);
		if (val != null && val2 != null)
		{
			val.OwningPage = val2;
		}
		return new long[1] { _itemId };
	}
}
