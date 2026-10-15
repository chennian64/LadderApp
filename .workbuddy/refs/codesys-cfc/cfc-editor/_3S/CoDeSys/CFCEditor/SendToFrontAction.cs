#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SendToFrontAction : AbstractOrderAction
{
	public override string Description => string.Empty;

	public SendToFrontAction(IHost host, long[] selectedItemIds, long selectedPageId)
		: base(host, selectedItemIds, selectedPageId)
	{
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		if (base.FirstRedo)
		{
			GetPositionRange(modifiableImplementationObject, out var firstPosition, out var _);
			for (int i = 0; i < modifiableImplementationObject.Items.Count; i++)
			{
				ICFCItem val = modifiableImplementationObject.Items[i];
				bool num = modifiableImplementationObject.GetExecutionOrder(val) >= 0;
				bool flag = Array.IndexOf(_itemIds, val.Id) >= 0;
				if (num && flag)
				{
					modifiableImplementationObject.Items.RemoveAt(i);
					modifiableImplementationObject.Items.Insert(firstPosition, val);
					RecordSwapping(i, firstPosition);
					firstPosition++;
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
