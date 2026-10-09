using System;
using System.Collections.Generic;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;

namespace Inovance.InoPro.InoControls;

public class GfxEdControlUiaProvider : AbstractFragmentRootProvider, ISelectionProvider
{
	private GfxEdControl _control;

	public bool CanSelectMultiple => true;

	public bool IsSelectionRequired => false;

	public GfxEdControlUiaProvider(GfxEdControl control)
	{
		_control = control;
		AddStaticProperty(AutomationElementIdentifiers.ControlTypeProperty.Id, ControlType.Custom.Id);
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "GfxEdControl");
		AddStaticProperty(30107, "UI Automation Provider for GfxEdControl");
		AddStaticProperty(AutomationElementIdentifiers.HelpTextProperty.Id, "GfxEdControl is a common container control for graphical languages");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, _control.Name);
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
	}

	public override IRawElementProviderFragment ElementProviderFromPoint(double x, double y)
	{
		return null;
	}

	protected override IRawElementProviderFragment GetFirstChild()
	{
		if (_control.HasChildren)
		{
			int num = 0;
			return new GfxCellUiaProvider(_control.Cells[num], this, num, new List<int>());
		}
		return null;
	}

	protected override IRawElementProviderFragment GetLastChild()
	{
		if (_control.HasChildren)
		{
			int num = _control.Cells.Count - 1;
			return new GfxCellUiaProvider(_control.Cells[num], this, num, new List<int>());
		}
		return null;
	}

	protected override string GetName()
	{
		return "GfxEdControl";
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId == SelectionPatternIdentifiers.Pattern.Id)
		{
			return this;
		}
		return base.GetPatternProvider(patternId);
	}

	public override object GetPropertyValue(int propertyId)
	{
		return base.GetPropertyValue(propertyId);
	}

	public IRawElementProviderSimple[] GetSelection()
	{
		List<IRawElementProviderSimple> list = new List<IRawElementProviderSimple>();
		foreach (GfxCell selectedCell in _control.SelectedCells)
		{
			IRawElementProviderSimple item = new GfxCellUiaProvider(selectedCell, this, _control.SelectedCells.IndexOf(selectedCell), new List<int>());
			list.Add(item);
		}
		return list.ToArray();
	}

	protected override IntPtr GetWindowHandle()
	{
		return _control.Handle;
	}
}
