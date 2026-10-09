using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;
using Newtonsoft.Json;

namespace Inovance.InoPro.InoControls;

internal class TreeTableViewNodeUiaFragmentProvider : AbstractFragmentProvider, IExpandCollapseProvider, IValueProvider, ISelectionItemProvider, IInvokeProvider, IGridProvider
{
	private TreeTableViewNode _node;

	private List<int> _path;

	public override Rect BoundingRectangle
	{
		get
		{
			Rectangle rectangle = _node.View.RectangleToScreen(_node.Bounds);
			return new Rect(rectangle.X, rectangle.Y, rectangle.Width, rectangle.Height);
		}
	}

	public int ColumnCount => Control.Model?.ColumnCount ?? 0;

	private TreeTableView Control => (_fragmentRoot as TreeTableViewUiaProvider).Control;

	public ExpandCollapseState ExpandCollapseState
	{
		get
		{
			if (!_node.Nodes.Any())
			{
				return ExpandCollapseState.LeafNode;
			}
			if (!_node.Expanded)
			{
				return ExpandCollapseState.Collapsed;
			}
			return ExpandCollapseState.Expanded;
		}
	}

	public bool IsReadOnly => true;

	public bool IsSelected => _node.Selected;

	public int RowCount => 1;

	public IRawElementProviderSimple SelectionContainer => _fragmentParent;

	public string Value
	{
		get
		{
			TreeTableView control = (_fragmentRoot as TreeTableViewUiaProvider).Control;
			TreeTableViewNodeInfo value = new TreeTableViewNodeInfo(_node, control);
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

	public TreeTableViewNodeUiaFragmentProvider(TreeTableViewNode node, IRawElementProviderFragment fragmentParent, IRawElementProviderFragmentRoot fragmentRoot, List<int> path)
		: base(fragmentParent, fragmentRoot)
	{
		_node = node;
		_path = path;
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "Node");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, "node " + _node.Index);
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsExpandCollapsePatternAvailableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsValuePatternAvailableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsSelectionItemPatternAvailableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsInvokePatternAvailableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsGridPatternAvailableProperty.Id, true);
	}

	public void AddToSelection()
	{
		_node.View.SetSelected(_node, bSelected: true);
	}

	public void Collapse()
	{
		_node.Collapse();
	}

	public void Expand()
	{
		_node.Expand();
	}

	protected override IRawElementProviderFragment GetFirstChild()
	{
		if (_node.Nodes.Any())
		{
			List<int> list = new List<int>(_path.Count + 1);
			list.AddRange(_path);
			list.Add(_node.Index);
			return new TreeTableViewNodeUiaFragmentProvider(_node.Nodes.First(), this, _fragmentRoot, list);
		}
		return null;
	}

	public IRawElementProviderSimple GetItem(int row, int column)
	{
		if (!Control.Nodes.Any())
		{
			throw new ApplicationException("Grid contains no items");
		}
		if (ColumnCount <= column)
		{
			throw new ArgumentOutOfRangeException("column");
		}
		return new TreeTableViewCellUiaProvider(this, _node, column);
	}

	protected override IRawElementProviderFragment GetLastChild()
	{
		if (_node.Nodes.Any())
		{
			List<int> list = new List<int>(_path.Count + 1);
			list.AddRange(_path);
			list.Add(_node.Index);
			return new TreeTableViewNodeUiaFragmentProvider(_node.Nodes.Last(), this, _fragmentRoot, list);
		}
		return null;
	}

	protected override string GetName()
	{
		string text = null;
		ITreeTableModel model = Control.Model;
		if (model != null)
		{
			_ = model.ColumnCount;
			text = model.GetColumnRenderer(0).GetStringRepresentation(_node, 0);
		}
		if (text != null)
		{
			return text;
		}
		if (_node.Item != null)
		{
			return _node.Item.Text.Trim();
		}
		return _node.CellValues[0].ToString();
	}

	protected override IRawElementProviderFragment GetNextSibling()
	{
		if (_node.NextNode != null)
		{
			return new TreeTableViewNodeUiaFragmentProvider(_node.NextNode, _fragmentParent, _fragmentRoot, _path);
		}
		return null;
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId != ExpandCollapsePatternIdentifiers.Pattern.Id && patternId != ValuePatternIdentifiers.Pattern.Id && patternId != SelectionItemPatternIdentifiers.Pattern.Id && patternId != InvokePatternIdentifiers.Pattern.Id && patternId != GridPatternIdentifiers.Pattern.Id)
		{
			return base.GetPatternProvider(patternId);
		}
		return this;
	}

	protected override IRawElementProviderFragment GetPreviousSibling()
	{
		if (_node.PrevNode != null)
		{
			return new TreeTableViewNodeUiaFragmentProvider(_node.PrevNode, _fragmentParent, _fragmentRoot, _path);
		}
		return null;
	}

	public override int[] GetRuntimeId()
	{
		List<int> list = new List<int>(_path.Count + 1);
		list.Add(3);
		list.AddRange(_path);
		list.Add(_node.Index);
		return list.ToArray();
	}

	public void Invoke()
	{
		int modelColumnIndex = _node.View.GetModelColumnIndex(0);
		_node.View.InvokeNode(_node, modelColumnIndex);
	}

	public void RemoveFromSelection()
	{
		_node.View.SetSelected(_node, bSelected: false);
	}

	public void Select()
	{
		int modelColumnIndex = _node.View.GetModelColumnIndex(0);
		_node.EnsureVisible(modelColumnIndex);
		_node.View.DeselectAll();
		_node.View.SetSelected(_node, bSelected: true);
	}

	public override void SetFocus()
	{
		_node.Focus(0, bScroll: true);
	}

	public void SetValue(string value)
	{
	}
}
