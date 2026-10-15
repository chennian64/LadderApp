using System;
using System.Collections.Generic;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class AddAction : AbstractAction
{
	private ICFCItem _item;

	private int _nIndex;

	private bool _bAlwaysAssignNewIds;

	public override string Description => string.Empty;

	public AddAction(IHost host, ICFCItem item, int nIndex, bool bAlwaysAssignNewIds, bool assignPageId, ICFCConnectionPathTable routingTable)
		: base(host)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		_item = item;
		_nIndex = nIndex;
		_bAlwaysAssignNewIds = bAlwaysAssignNewIds;
		if (assignPageId)
		{
			AssignPageId(item);
		}
	}

	public override object Undo()
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Expected O, but got Unknown
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		if (_nIndex < 0)
		{
			_nIndex = modifiableImplementationObject.Items.IndexOf(_item);
		}
		if (_item is ICFCConnection && modifiableImplementationObject is ICFCRoutingImplementationObject)
		{
			ICFCItem item = _item;
			ICFCConnection val = (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
			Common.RemoveConnectionOutOfRoutingTable(((ICFCRoutingImplementationObject)modifiableImplementationObject).RoutingPaths, (ICFCConnection)_item, bConnectionDeleted: true);
			ICFCItem obj = modifiableImplementationObject.Find(val.SourcePinId);
			ICFCPin val2 = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val2 != null)
			{
				IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(modifiableImplementationObject, val2);
				if (associatedConnections != null && associatedConnections.Count > 0)
				{
					foreach (ICFCConnection item2 in associatedConnections)
					{
						Common.RemoveConnectionOutOfRoutingTable(((ICFCRoutingImplementationObject)modifiableImplementationObject).RoutingPaths, item2, bConnectionDeleted: true);
					}
				}
			}
		}
		modifiableImplementationObject.Items.Remove(_item);
		return new long[1] { _item.Id };
	}

	public override object Redo()
	{
		//IL_005c: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCItem val = AbstractAction.CreateCloneOfPrototypeItem<ICFCItem>(_item, modifiableImplementationObject, _bAlwaysAssignNewIds);
		_bAlwaysAssignNewIds = false;
		if (_nIndex < 0)
		{
			modifiableImplementationObject.Items.Add(val);
		}
		else
		{
			modifiableImplementationObject.Items.Insert(_nIndex, val);
		}
		if (!(val is ICFCConnection))
		{
			return new long[1] { val.Id };
		}
		return new long[2]
		{
			((ICFCConnection)val).SourcePinId,
			((ICFCConnection)val).DestinationPinId
		};
	}
}
