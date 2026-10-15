using System;
using System.Collections;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractClipboardContentCollector : AbstractCFCItemVisitor
{
	private LList<ICFCItem> _topLevelItemList = new LList<ICFCItem>();

	private LList<ICFCConnection> _connectionList = new LList<ICFCConnection>();

	private LHashSet<ICFCPin> _inputPins = new LHashSet<ICFCPin>();

	private LHashSet<ICFCPin> _outputPins = new LHashSet<ICFCPin>();

	private ICFCItem[] _itemsToCopy;

	public ICFCItem[] ItemsToCopy => _itemsToCopy;

	public long[] GetItemIdsToCopy()
	{
		return Array.ConvertAll(_itemsToCopy, (ICFCItem item) => item.Id);
	}

	protected override void DoAction(ICFCConnection item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		_connectionList.Add(item);
	}

	protected override void DoAction(ICFCPin item)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Expected I4, but got Unknown
		PinDirection direction = item.Direction;
		switch ((int)direction)
		{
		case 0:
		case 2:
			_inputPins.Add(item);
			break;
		case 1:
			_outputPins.Add(item);
			break;
		}
	}

	protected abstract bool IsSelected(ICFCElement element);

	protected abstract bool IsSelected(ICFCPage page);

	protected override bool DoAction(ICFCElement item)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		if (!IsSelected(item))
		{
			return false;
		}
		_topLevelItemList.Add((ICFCItem)(object)item);
		if (item.Inputs != null)
		{
			foreach (ICFCItem item2 in (IEnumerable)item.Inputs)
			{
				item2.Accept((ICFCItemVisitor)(object)this);
			}
		}
		if (item.Outputs != null)
		{
			foreach (ICFCItem item3 in (IEnumerable)item.Outputs)
			{
				item3.Accept((ICFCItemVisitor)(object)this);
			}
		}
		return false;
	}

	protected override bool DoAction(ICFCPage item)
	{
		if (!IsSelected(item))
		{
			return false;
		}
		_topLevelItemList.Add((ICFCItem)(object)item);
		return false;
	}

	protected override void DoActionFinal(ICFCImplementationObject impl)
	{
		LList<ICFCItem> lList = new LList<ICFCItem>(_topLevelItemList);
		foreach (ICFCConnection connection in _connectionList)
		{
			if (_outputPins.Contains(connection.SourcePin) && _inputPins.Contains(connection.DestinationPin))
			{
				lList.Add((ICFCItem)(object)connection);
			}
		}
		_itemsToCopy = (ICFCItem[])(object)new ICFCItem[lList.Count];
		lList.CopyTo(_itemsToCopy);
	}
}
