#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SendPageToBackAction : AbstractPageOrderAction
{
	public override string Description => string.Empty;

	public SendPageToBackAction(IHost host, long pageId)
		: base(host, pageId)
	{
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		if (base.FirstRedo)
		{
			int num = modifiableImplementationObject.Items.IndexOf(_pageId);
			int num2 = modifiableImplementationObject.Items.Count - 1;
			int num3;
			for (num3 = num; num3 < modifiableImplementationObject.Items.Count; num3++)
			{
				ICFCItem val = modifiableImplementationObject.Items[num3];
				if (val is ICFCPage && val.Id != _pageId)
				{
					break;
				}
				modifiableImplementationObject.Items.RemoveAt(num3);
				modifiableImplementationObject.Items.Insert(num2, val);
				RecordSwapping(num3, num2);
				num3--;
			}
		}
		else
		{
			RedoSwapping(modifiableImplementationObject.Items);
		}
		return new long[1] { _pageId };
	}
}
