using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ReducedCFCImplementationObjectBuilder : AbstractCFCItemVisitor
{
	private long _selectedPageId;

	private bool _includePage;

	private LList<ICFCItem> _items = new LList<ICFCItem>();

	private LDictionary<long, ICFCItem> _itemsById = new LDictionary<long, ICFCItem>();

	private LList<ICFCConnection> _pendingConnections = new LList<ICFCConnection>();

	internal LList<ICFCItem> Items => _items;

	internal ReducedCFCImplementationObjectBuilder(long selectedPageId, bool includePage)
	{
		_selectedPageId = selectedPageId;
		_includePage = includePage;
	}

	protected override void DoAction(ICFCConnection item)
	{
		_pendingConnections.Add(item);
	}

	protected override bool DoAction(ICFCElement item)
	{
		ICFCElement2 val = (ICFCElement2)(object)((item is ICFCElement2) ? item : null);
		if (val == null)
		{
			throw new InvalidOperationException("Elements on a page-oriented CFC must implement ICFCElement2.");
		}
		if (val.OwningPageId == _selectedPageId)
		{
			_items.Add((ICFCItem)(object)val);
			_itemsById[((ICFCItem)val).Id] = (ICFCItem)(object)val;
		}
		return false;
	}

	protected override bool DoAction(ICFCPage item)
	{
		if (_includePage && ((ICFCItem)item).Id == _selectedPageId)
		{
			_items.Add((ICFCItem)(object)item);
			_itemsById[((ICFCItem)item).Id] = (ICFCItem)(object)item;
		}
		return false;
	}

	protected override void DoActionFinal(ICFCImplementationObject item)
	{
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b6: Unknown result type (might be due to invalid IL or missing references)
		foreach (ICFCConnection pendingConnection in _pendingConnections)
		{
			if (pendingConnection.SourcePin != null && ((ICFCItem)pendingConnection.SourcePin).OwningList != null && ((ICFCItem)pendingConnection.SourcePin).OwningList.Owner is ICFCItem && _itemsById.ContainsKey(((ICFCItem)((ICFCItem)pendingConnection.SourcePin).OwningList.Owner).Id) && pendingConnection.DestinationPin != null && ((ICFCItem)pendingConnection.DestinationPin).OwningList != null && ((ICFCItem)pendingConnection.DestinationPin).OwningList.Owner is ICFCItem && _itemsById.ContainsKey(((ICFCItem)((ICFCItem)pendingConnection.DestinationPin).OwningList.Owner).Id))
			{
				_items.Add((ICFCItem)(object)pendingConnection);
				_itemsById[((ICFCItem)pendingConnection).Id] = (ICFCItem)(object)pendingConnection;
			}
		}
	}
}
