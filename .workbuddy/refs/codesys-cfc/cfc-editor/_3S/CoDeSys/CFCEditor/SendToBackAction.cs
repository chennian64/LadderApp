#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SendToBackAction : AbstractOrderAction
{
	public override string Description => null;

	public SendToBackAction(IHost host, long[] selectedItemIds, long selectedPageId)
		: base(host, selectedItemIds, selectedPageId)
	{
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		if (base.FirstRedo)
		{
			GetPositionRange(modifiableImplementationObject, out var _, out var lastPosition);
			for (int num = modifiableImplementationObject.Items.Count - 1; num >= 0; num--)
			{
				ICFCItem val = modifiableImplementationObject.Items[num];
				bool num2 = modifiableImplementationObject.GetExecutionOrder(val) >= 0;
				bool flag = Array.IndexOf(_itemIds, val.Id) >= 0;
				if (num2 && flag)
				{
					modifiableImplementationObject.Items.RemoveAt(num);
					modifiableImplementationObject.Items.Insert(lastPosition, val);
					RecordSwapping(num, lastPosition);
					lastPosition--;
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
