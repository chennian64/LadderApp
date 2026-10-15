using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

internal class AssignIdsVisitor : AbstractCFCItemVisitor
{
	private ICFCImplementationObject _implObj;

	private bool _alwaysAssignNewIds;

	internal AssignIdsVisitor(ICFCImplementationObject implObj, bool alwaysAssignNewIds)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		_implObj = implObj;
		_alwaysAssignNewIds = alwaysAssignNewIds;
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
		if (item.Id < 0 || _alwaysAssignNewIds)
		{
			item.Id = ((IEmbeddedObject)_implObj).OwnerObject.UniqueIdGenerator.GetNext(true);
		}
	}
}
