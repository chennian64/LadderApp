#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class MoveDownAction : AbstractOrderAction
{
	public override string Description => string.Empty;

	public MoveDownAction(IHost host, long[] selectedItemIds, long selectedPageId)
		: base(host, selectedItemIds, selectedPageId)
	{
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		if (base.FirstRedo)
		{
			int num = 0;
			bool flag = true;
			for (int num2 = modifiableImplementationObject.Items.Count - 1; num2 >= 0; num2--)
			{
				ICFCItem val = modifiableImplementationObject.Items[num2];
				bool num3 = modifiableImplementationObject.GetExecutionOrder(val) >= 0;
				bool flag2 = Array.IndexOf(_itemIds, val.Id) >= 0;
				if (num3)
				{
					if (flag2 && !flag && CheckSwapping(modifiableImplementationObject, num2, num))
					{
						modifiableImplementationObject.Items.RemoveAt(num2);
						modifiableImplementationObject.Items.Insert(num, val);
						RecordSwapping(num2, num);
					}
					else
					{
						flag = flag2;
					}
					num = num2;
				}
			}
		}
		else
		{
			RedoSwapping(modifiableImplementationObject.Items);
		}
		return _itemIds;
	}
}
