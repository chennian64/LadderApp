using System;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;

namespace Inovance.InoPro.InoControls;

internal class SynEdControlUiaProvider : AbstractSimpleProvider, IValueProvider
{
	private SynEdControl _control;

	public bool IsReadOnly => false;

	public string Value => _control.Text;

	public SynEdControlUiaProvider(SynEdControl control)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_control = control;
		AddStaticProperty(AutomationElementIdentifiers.ControlTypeProperty.Id, ControlType.Custom.Id);
		AddStaticProperty(AutomationElementIdentifiers.ClassNameProperty.Id, "SynEdControl");
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "SynEdControl");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, _control.Name);
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsValuePatternAvailableProperty.Id, true);
	}

	protected override IntPtr GetWindowHandle()
	{
		return _control.Handle;
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId == ValuePatternIdentifiers.Pattern.Id)
		{
			return this;
		}
		return base.GetPatternProvider(patternId);
	}

	public void SetValue(string value)
	{
		_control.Text = value;
	}
}
