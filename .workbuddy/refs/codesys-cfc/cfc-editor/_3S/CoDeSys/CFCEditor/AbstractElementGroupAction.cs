using System;
using System.Collections;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractElementGroupAction : AbstractAction
{
	protected Guid? _groupId = Guid.NewGuid();

	protected long[] _selectedItems;

	public AbstractElementGroupAction(IHost host, long[] selectedItems)
		: base(host)
	{
		_selectedItems = selectedItems;
		_groupId = _host.SelectedGroup;
	}

	protected void Ungroup()
	{
		foreach (ICFCItem5 item in ((IEnumerable)_host.ImplementationObject.Items).OfType<ICFCItem5>().Where(delegate(ICFCItem5 item)
		{
			Guid? elementGroupId = item.ElementGroupId;
			Guid? groupId = _groupId;
			if (elementGroupId.HasValue != groupId.HasValue)
			{
				return false;
			}
			return !elementGroupId.HasValue || elementGroupId.GetValueOrDefault() == groupId.GetValueOrDefault();
		}))
		{
			item.ElementGroupId = null;
		}
	}

	protected object Group()
	{
		//IL_0074: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Expected O, but got Unknown
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		if (!_groupId.HasValue)
		{
			_groupId = Guid.NewGuid();
		}
		LList<ICFCElement> lList = new LList<ICFCElement>();
		long[] selectedItems = _selectedItems;
		foreach (long num in selectedItems)
		{
			ICFCItem obj = _host.ImplementationObject.Find(num);
			ICFCItem5 val = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
			if (val is ICFCElement && val != null)
			{
				lList.Add((ICFCElement)(object)((val is ICFCElement) ? val : null));
				foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(_host.ImplementationObject, (ICFCElement)val))
				{
					if (associatedConnection is ICFCItem5)
					{
						((ICFCItem5)associatedConnection).ElementGroupId = _groupId.Value;
					}
				}
			}
			if (val != null)
			{
				val.ElementGroupId = _groupId.Value;
			}
		}
		return lList.Select((ICFCElement element) => ((ICFCItem)element).Id).ToArray();
	}
}
