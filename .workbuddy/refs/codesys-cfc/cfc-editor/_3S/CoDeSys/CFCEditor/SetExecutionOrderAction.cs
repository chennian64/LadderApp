#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetExecutionOrderAction : AbstractOrderAction
{
	private int _nNewOrder;

	public override string Description => null;

	public SetExecutionOrderAction(IHost host, long nSelectedItemId, int nNewOrder, long selectedPageId)
		: base(host, new long[1] { nSelectedItemId }, selectedPageId)
	{
		_nNewOrder = nNewOrder;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		if (base.FirstRedo)
		{
			ICFCItem val = modifiableImplementationObject.Find(_itemIds[0]);
			Debug.Assert(val != null);
			int num = modifiableImplementationObject.Items.IndexOf(val);
			Debug.Assert(num >= 0);
			modifiableImplementationObject.Items.RemoveAt(num);
			int i;
			for (i = 0; i < modifiableImplementationObject.Items.Count; i++)
			{
				ICFCItem val2 = modifiableImplementationObject.Items[i];
				if (modifiableImplementationObject.GetExecutionOrder(val2) == _nNewOrder)
				{
					modifiableImplementationObject.Items.Insert(i, val);
					RecordSwapping(num, i);
					return _itemIds;
				}
			}
			modifiableImplementationObject.Items.Insert(i, val);
			RecordSwapping(num, i);
			return _itemIds;
		}
		RedoSwapping(modifiableImplementationObject.Items);
		return _itemIds;
	}
}
