#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class MoveUpAction : AbstractOrderAction
{
	public override string Description => string.Empty;

	public MoveUpAction(IHost host, long[] selectedItemIds, long selectedPageId)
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
			for (int i = 0; i < modifiableImplementationObject.Items.Count; i++)
			{
				ICFCItem val = modifiableImplementationObject.Items[i];
				bool num2 = modifiableImplementationObject.GetExecutionOrder(val) >= 0;
				bool flag2 = Array.IndexOf(_itemIds, val.Id) >= 0;
				if (num2)
				{
					if (flag2 && !flag && CheckSwapping(modifiableImplementationObject, i, num))
					{
						modifiableImplementationObject.Items.RemoveAt(i);
						modifiableImplementationObject.Items.Insert(num, val);
						RecordSwapping(i, num);
					}
					else
					{
						flag = flag2;
					}
					num = i;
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
