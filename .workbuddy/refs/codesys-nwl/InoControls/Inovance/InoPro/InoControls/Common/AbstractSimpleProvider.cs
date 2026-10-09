using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Windows.Automation;
using System.Windows.Automation.Provider;

namespace Inovance.InoPro.InoControls.Common;

[ComVisible(true)]
public abstract class AbstractSimpleProvider : IRawElementProviderSimple
{
	private Dictionary<int, object> _staticProps = new Dictionary<int, object>();

	public static readonly int ProviderOptionUseComThreading = 32;

	public IRawElementProviderSimple HostRawElementProvider
	{
		get
		{
			if (!(GetWindowHandle() != IntPtr.Zero))
			{
				return null;
			}
			return AutomationInteropProvider.HostProviderFromHandle(GetWindowHandle());
		}
	}

	public virtual ProviderOptions ProviderOptions => (ProviderOptions)(2 | ProviderOptionUseComThreading);

	protected void AddStaticProperty(int propertyId, object value)
	{
		_staticProps.Add(propertyId, value);
	}

	protected virtual string GetName()
	{
		return null;
	}

	public virtual object GetPatternProvider(int patternId)
	{
		return null;
	}

	public virtual object GetPropertyValue(int propertyId)
	{
		if (_staticProps.ContainsKey(propertyId))
		{
			return _staticProps[propertyId];
		}
		if (propertyId == AutomationElementIdentifiers.NameProperty.Id)
		{
			return GetName();
		}
		return null;
	}

	protected virtual IntPtr GetWindowHandle()
	{
		return IntPtr.Zero;
	}
}
