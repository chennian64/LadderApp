#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class EnEnoAction : AbstractAction
{
	private long[] _itemIds;

	private bool _bEnEno;

	private SingleEnEnoAction[] _subActions;

	public override string Description => string.Empty;

	public EnEnoAction(IHost host, long[] itemIds)
		: base(host)
	{
		if (itemIds == null)
		{
			throw new ArgumentNullException("itemIds");
		}
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		LList<long> lList = new LList<long>();
		_bEnEno = false;
		foreach (long num in itemIds)
		{
			ICFCItem obj = modifiableImplementationObject.Find(num);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			if (val != null && val.HasEnEno)
			{
				lList.Add(num);
				if (!val.EnEno)
				{
					_bEnEno = true;
				}
			}
		}
		_itemIds = lList.ToArray();
		_subActions = new SingleEnEnoAction[_itemIds.Length];
		for (int j = 0; j < _itemIds.Length; j++)
		{
			long num2 = _itemIds[j];
			ICFCItem obj2 = modifiableImplementationObject.Find(num2);
			ICFCElement val2 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
			Debug.Assert(val2 != null);
			_subActions[j] = new SingleEnEnoAction(host, val2, _bEnEno);
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		SingleEnEnoAction[] subActions = _subActions;
		for (int i = 0; i < subActions.Length; i++)
		{
			subActions[i].Undo(modifiableImplementationObject);
		}
		return _itemIds;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		SingleEnEnoAction[] subActions = _subActions;
		for (int i = 0; i < subActions.Length; i++)
		{
			subActions[i].Redo(modifiableImplementationObject);
		}
		return _itemIds;
	}
}
