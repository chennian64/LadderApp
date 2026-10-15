using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{BDEB3A32-6574-4fcc-9C8B-564C0ED4BB1C}")]
[StorageVersion("3.3.0.0")]
public class CFCItemList2 : CFCItemList
{
	private WeakMulticastDelegate _ehItemAdded2;

	public event CFCItemEventHandler ItemAdded2
	{
		add
		{
			_ehItemAdded2 = WeakMulticastDelegate.CombineUnique(_ehItemAdded2, (Delegate)(object)value);
		}
		remove
		{
			_ehItemAdded2 = WeakMulticastDelegate.Remove(_ehItemAdded2, (Delegate)(object)value);
		}
	}

	protected override void OnItemAdded(CFCItemEventArgs e)
	{
		base.OnItemAdded(e);
		OnItemAdded2(e);
	}

	protected virtual void OnItemAdded2(CFCItemEventArgs e)
	{
		if (_ehItemAdded2 != null)
		{
			_ehItemAdded2.Invoke(this, e);
		}
	}
}
