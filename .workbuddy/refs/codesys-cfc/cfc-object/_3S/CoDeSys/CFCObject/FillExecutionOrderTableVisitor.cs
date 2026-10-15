using System;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class FillExecutionOrderTableVisitor : AbstractCFCItemVisitor
{
	private LDictionary<long, int> _table = new LDictionary<long, int>();

	private int _nCurrentOrder;

	internal FillExecutionOrderTableVisitor(LDictionary<long, int> table)
	{
		if (table == null)
		{
			throw new ArgumentNullException("table");
		}
		_table = table;
	}

	protected override void DoAction(ICFCElement item)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (item is ICFCItem4)
		{
			if (((ICFCItem4)item).HasExecutionOrder)
			{
				_table[((ICFCItem)item).Id] = _nCurrentOrder++;
			}
		}
		else if (((ICFCItem)item).Statements != null)
		{
			_table[((ICFCItem)item).Id] = _nCurrentOrder++;
		}
	}
}
