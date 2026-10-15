using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

public class ConnectionMarkInputAssistantItem : IInputAssistantItem2, IInputAssistantItem
{
	public string Comment => string.Format(Strings.ConnectionMarkInputAssistantItem_Comment, Name);

	public string HtmlDocumentation => null;

	public Icon Icon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCObject.Resources.ConnectionMarkSmall.ico");

	public string Name { get; private set; }

	public string QualifiedName => Name;

	public bool Selectable { get; set; }

	public string Type => null;

	public ConnectionMarkInputAssistantItem(string stName)
	{
		Name = stName;
		Selectable = true;
	}

	public void AddIntelliSenseItems(string stAccessPath, Dictionary<string, IInputAssistantItem> items)
	{
		if (string.IsNullOrEmpty(stAccessPath))
		{
			items[Name] = (IInputAssistantItem)(object)this;
		}
	}

	public IInputAssistantItem[] GetItems()
	{
		return null;
	}
}
