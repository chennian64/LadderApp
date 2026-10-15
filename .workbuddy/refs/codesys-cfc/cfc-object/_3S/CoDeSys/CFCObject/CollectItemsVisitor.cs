using System;
using System.Collections.Generic;

namespace _3S.CoDeSys.CFCObject;

internal class CollectItemsVisitor : AbstractCFCItemVisitor
{
	private Predicate<ICFCItem> _predicate;

	private List<ICFCItem> _result = new List<ICFCItem>();

	internal IEnumerable<ICFCItem> Result => _result;

	internal CollectItemsVisitor(Predicate<ICFCItem> predicate)
	{
		if (predicate == null)
		{
			throw new ArgumentNullException("predicate");
		}
		_predicate = predicate;
	}

	protected override void DoAction(ICFCConnection item)
	{
		DoAction((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCElement item)
	{
		DoAction((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCParameter item)
	{
		DoAction((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPin item)
	{
		DoAction((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCText item)
	{
		DoAction((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPage item)
	{
		DoAction((ICFCItem)(object)item);
	}

	private void DoAction(ICFCItem item)
	{
		if (_predicate(item))
		{
			_result.Add(item);
		}
	}
}
