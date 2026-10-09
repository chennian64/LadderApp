using System;
using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.SFCObject;

internal class SimpleInputAssistantItem : IInputAssistantItem2, IInputAssistantItem
{
	private string _stLabel;

	private Icon _icon;

	public bool Selectable => true;

	public string HtmlDocumentation => null;

	public string Name => _stLabel;

	public string QualifiedName => _stLabel;

	public string Type => null;

	public Icon Icon => _icon;

	bool IInputAssistantItem2.Selectable
	{
		set
		{
		}
	}

	public string Comment => string.Empty;

	public SimpleInputAssistantItem(string stLabel, Icon icon)
	{
		if (stLabel == null)
		{
			throw new ArgumentNullException("stLabel");
		}
		_stLabel = stLabel;
		_icon = icon;
	}

	public IInputAssistantItem[] GetItems()
	{
		return null;
	}

	public void AddIntelliSenseItems(string stAccessPath, Dictionary<string, IInputAssistantItem> items)
	{
		if (!items.ContainsKey(Name))
		{
			items[Name] = (IInputAssistantItem)(object)this;
		}
	}
}
