using System;
using System.Collections.Generic;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CollectItemsVisitor : AbstractCFCItemVisitor
{
	private Predicate<ICFCItem> _predicate;

	private LList<ICFCItem> _result = new LList<ICFCItem>();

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

	protected override bool DoAction(ICFCElement item)
	{
		DoAction((ICFCItem)(object)item);
		return true;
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

	protected override bool DoAction(ICFCPage item)
	{
		DoAction((ICFCItem)(object)item);
		return true;
	}

	private void DoAction(ICFCItem item)
	{
		if (_predicate(item))
		{
			_result.Add(item);
		}
	}
}
