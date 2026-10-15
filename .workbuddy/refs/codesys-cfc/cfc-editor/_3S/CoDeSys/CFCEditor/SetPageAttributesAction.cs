#define DEBUG
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetPageAttributesAction : AbstractAction
{
	private long _pageId;

	private Size _oldSize;

	private int _oldMarginWidth;

	private Size _newSize;

	private int _newMarginWidth;

	public override string Description => string.Empty;

	internal SetPageAttributesAction(IHost host, long pageId, Size size, int marginWidth)
		: base(host)
	{
		_pageId = pageId;
		_newSize = size;
		_newMarginWidth = marginWidth;
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_pageId);
		ICFCPage val = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
		Debug.Assert(val != null);
		_oldSize = ((ICFCItem)val).Bounds.Size;
		_oldMarginWidth = val.MarginWidth;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_pageId);
		ICFCItem obj2 = ((obj is ICFCPage) ? obj : null);
		Debug.Assert(obj2 != null);
		obj2.Bounds = new Rectangle(obj2.Bounds.Location, _oldSize);
		((ICFCPage)obj2).MarginWidth = _oldMarginWidth;
		return new long[1] { _pageId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_pageId);
		ICFCItem obj2 = ((obj is ICFCPage) ? obj : null);
		Debug.Assert(obj2 != null);
		obj2.Bounds = new Rectangle(obj2.Bounds.Location, _newSize);
		((ICFCPage)obj2).MarginWidth = _newMarginWidth;
		return new long[1] { _pageId };
	}
}
