using System;

namespace _3S.CoDeSys.CFCObject;

internal class AttachDetachEventsVisitor : AbstractCFCItemVisitor
{
	private CFCItemChangedEventHandler _changed;

	private CFCItemEventHandler _added;

	private CFCItemEventHandler _removed;

	private bool _attach;

	internal AttachDetachEventsVisitor(CFCItemChangedEventHandler changed, CFCItemEventHandler added, CFCItemEventHandler removed, bool attach)
	{
		if (changed == null)
		{
			throw new ArgumentNullException("changed");
		}
		if (added == null)
		{
			throw new ArgumentNullException("added");
		}
		if (removed == null)
		{
			throw new ArgumentNullException("removed");
		}
		_changed = changed;
		_added = added;
		_removed = removed;
		_attach = attach;
	}

	protected override void DoAction(ICFCImplementationObject item)
	{
		ListWork(item.Items);
	}

	protected override void DoAction(ICFCElement item)
	{
		ItemWork((ICFCItem)(object)item);
		ListWork(item.Inputs);
		ListWork(item.Outputs);
		ListWork(item.Texts);
		ListWork(item.Parameters);
		ListWork(item.Items);
	}

	protected override void DoAction(ICFCText item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPin item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCConnection item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCParameter item)
	{
		ItemWork((ICFCItem)(object)item);
	}

	protected override void DoAction(ICFCPage item)
	{
		ItemWork((ICFCItem)(object)item);
		((ICFCItem)item.Name).Accept((ICFCItemVisitor)(object)this);
		((ICFCItem)item.Description).Accept((ICFCItemVisitor)(object)this);
	}

	private void ItemWork(ICFCItem item)
	{
		if (_attach)
		{
			item.ItemChanged += _changed;
		}
		else
		{
			item.ItemChanged -= _changed;
		}
	}

	private void ListWork(ICFCItemList list)
	{
		if (list != null)
		{
			if (_attach)
			{
				list.ItemAdded += _added;
				list.ItemRemoved += _removed;
			}
			else
			{
				list.ItemAdded -= _added;
				list.ItemRemoved -= _removed;
			}
		}
	}
}
