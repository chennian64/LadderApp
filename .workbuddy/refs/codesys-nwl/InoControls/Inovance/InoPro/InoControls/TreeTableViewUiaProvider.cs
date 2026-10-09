using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;

namespace Inovance.InoPro.InoControls;

internal class TreeTableViewUiaProvider : AbstractFragmentRootProvider, IGridProvider
{
	private TreeTableView _control;

	public int ColumnCount => _control.Model.ColumnCount;

	public TreeTableView Control => _control;

	public override ProviderOptions ProviderOptions => ProviderOptions.ServerSideProvider | ProviderOptions.UseComThreading;

	public int RowCount
	{
		get
		{
			if (!_control.Nodes.Any())
			{
				return 0;
			}
			return _control.Nodes.Count;
		}
	}

	public TreeTableViewUiaProvider(TreeTableView control)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_control = control;
		AddStaticProperty(AutomationElementIdentifiers.ControlTypeProperty.Id, ControlType.Custom.Id);
		AddStaticProperty(AutomationElementIdentifiers.ClassNameProperty.Id, "TreeTableView");
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "TTView");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, _control.Name);
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsGridPatternAvailableProperty.Id, true);
	}

	protected override IRawElementProviderFragment GetFirstChild()
	{
		if (!Control.Nodes.Any())
		{
			return null;
		}
		return new TreeTableViewNodeUiaFragmentProvider(Control.Nodes.First(), this, this, new List<int>());
	}

	public IRawElementProviderSimple GetItem(int row, int column)
	{
		if (!_control.Nodes.Any())
		{
			throw new ApplicationException("Grid contains no items");
		}
		if (_control.Nodes.Count <= row)
		{
			throw new ArgumentOutOfRangeException("row");
		}
		if (_control.Model.ColumnCount <= column)
		{
			throw new ArgumentOutOfRangeException("column");
		}
		return new TreeTableViewCellUiaProvider(this, _control.Nodes[row], column);
	}

	protected override IRawElementProviderFragment GetLastChild()
	{
		if (!Control.Nodes.Any())
		{
			return null;
		}
		return new TreeTableViewNodeUiaFragmentProvider(Control.Nodes.Last(), this, this, new List<int>());
	}

	protected override string GetName()
	{
		return "TreeTableView";
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId == GridPatternIdentifiers.Pattern.Id)
		{
			return this;
		}
		return base.GetPatternProvider(patternId);
	}

	protected override IntPtr GetWindowHandle()
	{
		return _control.Handle;
	}
}
