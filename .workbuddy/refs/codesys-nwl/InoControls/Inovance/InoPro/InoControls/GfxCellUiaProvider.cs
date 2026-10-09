using System.Collections.Generic;
using System.Drawing;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Automation.Provider;
using Inovance.InoPro.InoControls.Common;
using Newtonsoft.Json;

namespace Inovance.InoPro.InoControls;

public class GfxCellUiaProvider : AbstractFragmentProvider, IValueProvider, ISelectionItemProvider
{
	private GfxCell _gfxCell;

	private int _nIndexInParent;

	private List<int> _path;

	public override Rect BoundingRectangle
	{
		get
		{
			Rectangle rectangle = _gfxCell.Control.RectangleToScreen(_gfxCell.AbsoluteBounds);
			return new Rect(rectangle.X, rectangle.Y, rectangle.Width, rectangle.Height);
		}
	}

	public bool IsReadOnly => true;

	public bool IsSelected => _gfxCell.Selected;

	public IRawElementProviderSimple SelectionContainer => _fragmentParent;

	public string Value
	{
		get
		{
			GfxCellInfo value = new GfxCellInfo(_gfxCell);
			try
			{
				return JsonConvert.SerializeObject(value, Formatting.Indented);
			}
			catch (JsonSerializationException)
			{
				return "Exception";
			}
		}
	}

	public GfxCellUiaProvider(GfxCell gfxCell, IRawElementProviderFragment fragmentParent, int indexInParent, List<int> path)
		: base(fragmentParent, fragmentParent.FragmentRoot)
	{
		_path = path;
		_gfxCell = gfxCell;
		_nIndexInParent = indexInParent;
		AddStaticProperty(AutomationElementIdentifiers.ControlTypeProperty.Id, ControlType.Custom.Id);
		AddStaticProperty(AutomationElementIdentifiers.LocalizedControlTypeProperty.Id, "GfxCell");
		AddStaticProperty(30107, "UI Automation Provider for GfxCell");
		AddStaticProperty(AutomationElementIdentifiers.AutomationIdProperty.Id, string.Join("_", _path));
		AddStaticProperty(AutomationElementIdentifiers.IsKeyboardFocusableProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsControlElementProperty.Id, true);
		AddStaticProperty(AutomationElementIdentifiers.IsContentElementProperty.Id, true);
	}

	public void AddToSelection()
	{
		_gfxCell.Selected = true;
	}

	protected override IRawElementProviderFragment GetFirstChild()
	{
		if (_gfxCell.HasChildren)
		{
			int num = 0;
			List<int> list = new List<int>(_path.Count + 1);
			list.AddRange(_path);
			list.Add(_nIndexInParent);
			return new GfxCellUiaProvider(_gfxCell.Cells[num], this, num, list);
		}
		return null;
	}

	protected override IRawElementProviderFragment GetLastChild()
	{
		if (_gfxCell.HasChildren)
		{
			int num = _gfxCell.Cells.Count - 1;
			List<int> list = new List<int>(_path.Count + 1);
			list.AddRange(_path);
			list.Add(_nIndexInParent);
			return new GfxCellUiaProvider(_gfxCell.Cells[num], this, num, list);
		}
		return null;
	}

	protected override string GetName()
	{
		return _gfxCell.GetType().Name;
	}

	protected override IRawElementProviderFragment GetNextSibling()
	{
		GfxCellCollection container = _gfxCell.Container;
		if (_nIndexInParent < container.Count - 1)
		{
			int num = _nIndexInParent + 1;
			new List<int>(_path.Count + 1);
			return new GfxCellUiaProvider(container[num], _fragmentParent, num, _path);
		}
		return null;
	}

	public override object GetPatternProvider(int patternId)
	{
		if (patternId != ValuePatternIdentifiers.Pattern.Id && patternId != SelectionItemPatternIdentifiers.Pattern.Id)
		{
			return base.GetPatternProvider(patternId);
		}
		return this;
	}

	protected override IRawElementProviderFragment GetPreviousSibling()
	{
		GfxCellCollection container = _gfxCell.Container;
		if (_nIndexInParent > 0)
		{
			int num = _nIndexInParent - 1;
			return new GfxCellUiaProvider(container[num], _fragmentParent, num, _path);
		}
		return null;
	}

	public override object GetPropertyValue(int propertyId)
	{
		return base.GetPropertyValue(propertyId);
	}

	public override int[] GetRuntimeId()
	{
		List<int> list = new List<int>(_path.Count + 1);
		list.Add(3);
		list.AddRange(_path);
		list.Add(_nIndexInParent);
		return list.ToArray();
	}

	public void RemoveFromSelection()
	{
		_gfxCell.Selected = false;
	}

	public void Select()
	{
		_gfxCell.Selected = true;
	}

	public void SetValue(string value)
	{
	}
}
