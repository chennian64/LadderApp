namespace Inovance.InoPro.InoControls;

public interface IPropertyNode
{
	int ChildCount { get; }

	int Index { get; }

	IPropertyNode ParentNode { get; set; }

	IPropertyItem PropertyItem { get; set; }

	void AppendChild(IPropertyNode node);

	IPropertyNode GetChild(string stName);

	void RemoveAllChilds();
}
