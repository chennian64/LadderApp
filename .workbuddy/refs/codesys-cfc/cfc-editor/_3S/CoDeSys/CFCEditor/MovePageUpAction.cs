#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class MovePageUpAction : AbstractPageOrderAction
{
	public override string Description => string.Empty;

	public MovePageUpAction(IHost host, long pageId)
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
			int num2 = 0;
			for (int num3 = num - 1; num3 >= 0; num3--)
			{
				if (modifiableImplementationObject.Items[num3] is ICFCPage)
				{
					num2 = num3;
					break;
				}
			}
			for (int i = num; i < modifiableImplementationObject.Items.Count; i++)
			{
				ICFCItem val = modifiableImplementationObject.Items[i];
				if (val is ICFCPage && val.Id != _pageId)
				{
					break;
				}
				modifiableImplementationObject.Items.RemoveAt(i);
				modifiableImplementationObject.Items.Insert(num2, val);
				RecordSwapping(i, num2);
				num2++;
			}
		}
		else
		{
			RedoSwapping(modifiableImplementationObject.Items);
		}
		return new long[1] { _pageId };
	}
}
