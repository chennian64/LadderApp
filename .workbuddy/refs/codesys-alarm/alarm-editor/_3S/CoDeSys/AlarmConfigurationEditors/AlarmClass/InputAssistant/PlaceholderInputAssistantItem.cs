using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.InputAssistant;

internal sealed class PlaceholderInputAssistantItem : IInputAssistantItem2, IInputAssistantItem
{
	private string _stPlaceholder;

	private string _stHtmlDocumentation;

	public Icon Icon => Utils.GetIcon("Placeholder");

	public string Name => _stPlaceholder;

	public string QualifiedName => Name;

	public string Type => null;

	public string HtmlDocumentation => _stHtmlDocumentation;

	public bool Selectable
	{
		get
		{
			return true;
		}
		set
		{
		}
	}

	public string Comment => null;

	internal PlaceholderInputAssistantItem(string stPlaceholder, string stHtmlDocumentation)
	{
		_stPlaceholder = stPlaceholder;
		_stHtmlDocumentation = stHtmlDocumentation;
	}

	public IInputAssistantItem[] GetItems()
	{
		return (IInputAssistantItem[])(object)new IInputAssistantItem[0];
	}

	public void AddIntelliSenseItems(string stAccessPath, Dictionary<string, IInputAssistantItem> items)
	{
		if (!items.ContainsKey(Name))
		{
			items[Name] = (IInputAssistantItem)(object)this;
		}
	}
}
