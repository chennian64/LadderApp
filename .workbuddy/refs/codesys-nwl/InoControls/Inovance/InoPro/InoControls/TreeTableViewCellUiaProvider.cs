using System;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;
using Newtonsoft.Json;

namespace Inovance.InoPro.InoControls;

internal class TreeTableViewCellUiaProvider : AbstractSimpleProvider, IGridItemProvider, IValueProvider, IToggleProvider
{
	private int _nColumn;

	private TreeTableViewNode _node;

	private AbstractSimpleProvider _parent;

	private ITreeTableViewRenderer _renderer;

	public int Column => _nColumn;

	public int ColumnSpan => 1;

	public IRawElementProviderSimple ContainingGrid => _parent;

	public bool IsReadOnly => !_node.View.GetModelNode(_node).IsEditable(_nColumn);

	public int Row => _node.Index;

	public int RowSpan => 1;

	public ToggleState ToggleState
	{
		get
		{
			if (!(_renderer is CheckBoxTreeTableViewRenderer))
			{
				throw new ApplicationException("Cannot get toggle state of cell with " + _renderer.GetStringRepresentation(_node, _nColumn));
			}
			if (!(bool)_node.CellValues[_nColumn])
			{
				return ToggleState.Off;
			}
			return ToggleState.On;
		}
	}

	public string Value
	{
		get
		{
			TreeTableViewCellInfo value = new TreeTableViewCellInfo(_node, _node.View, _nColumn);
			string result = string.Empty;
			try
			{
				result = JsonConvert.SerializeObject(value, Formatting.Indented);
			}
			catch (JsonSerializationException)
			{
			}
			return result;
		}
	}

	public TreeTableViewCellUiaProvider(AbstractSimpleProvider parent, TreeTableViewNode node, int nColumn)
	{
		_node = node;
		_parent = parent;
		_nColumn = nColumn;
		ITreeTableModel model = _node.View.Model;
		if (model != null)
		{
			_renderer = model.GetColumnRenderer(nColumn);
		}
		AddStaticProperty(AutomationElementIdentifiers.ControlTypeProperty.Id, ControlType.Custom.Id);
		AddStaticProperty(AutomationElementIdentifiers.ClassNameProperty.Id, "Cell");
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "cell");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, $"{_node.Index}:{nColumn}");
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsEnabledProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsGridItemPatternAvailableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsValuePatternAvailableProperty.Id, true);
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId == GridItemPatternIdentifiers.Pattern.Id)
		{
			return this;
		}
		if (patternId == ValuePatternIdentifiers.Pattern.Id)
		{
			return this;
		}
		if (patternId == TogglePatternIdentifiers.Pattern.Id && _renderer is CheckBoxTreeTableViewRenderer)
		{
			return this;
		}
		return base.GetPatternProvider(patternId);
	}

	public void SetValue(string value)
	{
		if (IsReadOnly)
		{
			throw new ApplicationException("Cell is readonly");
		}
		if (!(_renderer is LabelTreeTableViewRenderer))
		{
			throw new NotSupportedException("Cell type unsupported, cannot change text");
		}
		_node.View.GetModelNode(_node)?.SetValue(_nColumn, value);
	}

	public void Toggle()
	{
		ToggleState toggleState = ToggleState;
		_node.View.GetModelNode(_node)?.SetValue(_nColumn, toggleState != ToggleState.On);
	}
}
