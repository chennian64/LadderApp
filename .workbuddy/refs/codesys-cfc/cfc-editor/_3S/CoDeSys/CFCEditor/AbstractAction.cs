using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractAction : IUndoableAction, IPageAffectedAction
{
	protected IHost _host;

	private long[] _affectedPageIds;

	protected bool _bUseElementPageId;

	public abstract string Description { get; }

	public long[] AffectedPageIds => _affectedPageIds;

	public AbstractAction(IHost host)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		_host = host;
		_affectedPageIds = _host.SelectedPageIds;
	}

	protected ICFCImplementationObject GetModifiableImplementationObject()
	{
		if (!_host.AttemptToModify())
		{
			throw new InvalidOperationException("Cannot modify this object.");
		}
		return _host.ImplementationObject;
	}

	protected void AssignPageId(ICFCItem item)
	{
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Expected O, but got Unknown
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		if (_host.SelectedPageIds == null)
		{
			if (item is ICFCElement2)
			{
				((ICFCElement2)item).OwningPage = null;
			}
		}
		else if (item is ICFCElement2)
		{
			ICFCElement2 val = (ICFCElement2)item;
			if (!_bUseElementPageId && _host.SelectedPageIds.Length != 1)
			{
				throw new InvalidOperationException("None or multiple pages selected.");
			}
			if (!_bUseElementPageId || !long.TryParse(val.OwningPageId.ToString(), out var result))
			{
				result = _host.SelectedPageIds[0];
			}
			ICFCItem obj = _host.ImplementationObject.Find(result);
			ICFCPage owningPage = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
			((ICFCElement2)item).OwningPage = owningPage;
		}
		else if (item is ICFCElement)
		{
			throw new InvalidOperationException("Element being dropped on a page does not implement ICFCElement2.");
		}
	}

	internal static T CreateCloneOfPrototypeItem<T>(T prototypeItem, ICFCImplementationObject implObj, bool bAlwaysAssignNewIds) where T : ICFCItem
	{
		if (prototypeItem == null || implObj == null)
		{
			return default(T);
		}
		AssurePrototypeHasIds((ICFCItem)(object)prototypeItem, implObj, bAlwaysAssignNewIds);
		return (T)((ICloneable)prototypeItem).Clone();
	}

	private static void AssurePrototypeHasIds(ICFCItem prototypeItem, ICFCImplementationObject implObj, bool alwaysAssignNewIds)
	{
		prototypeItem.Accept((ICFCItemVisitor)(object)new AssignIdsVisitor(implObj, alwaysAssignNewIds));
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}

	public abstract object Undo();

	public abstract object Redo();
}
