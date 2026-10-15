#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class NegateAction : AbstractAction
{
	private long[] _itemIds;

	private bool _bNegate;

	public override string Description => string.Empty;

	public NegateAction(IHost host, long[] itemIds)
		: base(host)
	{
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		if (itemIds == null)
		{
			throw new ArgumentNullException("itemIds");
		}
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		LList<long> lList = new LList<long>();
		_bNegate = false;
		foreach (long num in itemIds)
		{
			ICFCItem val = modifiableImplementationObject.Find(num);
			if (val is ICFCPin)
			{
				lList.Add(num);
				if (!((ICFCPin)val).Negated)
				{
					_bNegate = true;
				}
			}
		}
		_itemIds = lList.ToArray();
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		long[] itemIds = _itemIds;
		foreach (long num in itemIds)
		{
			ICFCItem obj = modifiableImplementationObject.Find(num);
			ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
			Debug.Assert(obj2 != null);
			((ICFCPin)obj2).Negated = !_bNegate;
		}
		return _itemIds;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		long[] itemIds = _itemIds;
		foreach (long num in itemIds)
		{
			ICFCItem obj = modifiableImplementationObject.Find(num);
			ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
			Debug.Assert(obj2 != null);
			((ICFCPin)obj2).Negated = _bNegate;
		}
		return _itemIds;
	}
}
