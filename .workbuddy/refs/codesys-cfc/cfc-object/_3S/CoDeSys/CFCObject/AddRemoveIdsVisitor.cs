using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class AddRemoveIdsVisitor : AbstractCFCItemVisitor
{
	private LDictionary<long, ICFCItem> _id2Item;

	private IUniqueIdGenerator _idGenerator;

	private long _tempId;

	private bool _add;

	internal long TempId => _tempId;

	internal AddRemoveIdsVisitor(LDictionary<long, ICFCItem> id2Item, IUniqueIdGenerator idGenerator, long tempId, bool add)
	{
		if (id2Item == null)
		{
			throw new ArgumentNullException("id2Item");
		}
		_id2Item = id2Item;
		_idGenerator = idGenerator;
		_tempId = tempId;
		_add = add;
	}

	protected override void DoAction(ICFCConnection item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCElement item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCParameter item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPin item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCText item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPage item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	private void ItemWork(ICFCItem item)
	{
		if (_add)
		{
			if (item.Id < 0 || _id2Item.ContainsKey(item.Id))
			{
				if (_idGenerator == null)
				{
					item.Id = _tempId--;
				}
				else
				{
					item.Id = _idGenerator.GetNext(true);
				}
			}
			_id2Item[item.Id] = item;
		}
		else
		{
			_id2Item.Remove(item.Id);
		}
	}
}
