#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class MovePageDownAction : AbstractPageOrderAction
{
	public override string Description => string.Empty;

	public MovePageDownAction(IHost host, long pageId)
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
			long num2 = -1L;
			for (int i = num + 1; i < modifiableImplementationObject.Items.Count; i++)
			{
				if (modifiableImplementationObject.Items[i] is ICFCPage)
				{
					num2 = modifiableImplementationObject.Items[i].Id;
					break;
				}
			}
			if (num2 != -1)
			{
				int num3 = modifiableImplementationObject.Items.IndexOf(num2);
				int num4 = 0;
				for (int num5 = num3 - 1; num5 >= 0; num5--)
				{
					if (modifiableImplementationObject.Items[num5] is ICFCPage)
					{
						num4 = num5;
						break;
					}
				}
				for (int j = num3; j < modifiableImplementationObject.Items.Count; j++)
				{
					ICFCItem val = modifiableImplementationObject.Items[j];
					if (val is ICFCPage && val.Id != num2)
					{
						break;
					}
					modifiableImplementationObject.Items.RemoveAt(j);
					modifiableImplementationObject.Items.Insert(num4, val);
					RecordSwapping(j, num4);
					num4++;
				}
			}
		}
		else
		{
			RedoSwapping(modifiableImplementationObject.Items);
		}
		return new long[1] { _pageId };
	}
}
