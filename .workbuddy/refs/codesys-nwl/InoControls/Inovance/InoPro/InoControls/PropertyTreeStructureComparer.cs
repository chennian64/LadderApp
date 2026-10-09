using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class PropertyTreeStructureComparer
{
	private PropertyNode _rootNode;

	internal PropertyTreeStructureComparer(IPropertyNode node)
	{
		_rootNode = (PropertyNode)node;
	}

	internal PropertyTreeStructureComparisonResult Compare(IPropertyNode node)
	{
		PropertyTreeStructureComparisonResult result = new PropertyTreeStructureComparisonResult();
		PropertyNode newNode = (PropertyNode)node;
		DoCompare(_rootNode, newNode, result);
		return result;
	}

	private void DoCompare(PropertyNode oldNode, PropertyNode newNode, PropertyTreeStructureComparisonResult result)
	{
		LDictionary<string, PropertyNode> lDictionary = FillChildrenByNameDictionary(oldNode);
		LDictionary<string, PropertyNode> lDictionary2 = FillChildrenByNameDictionary(newNode);
		foreach (KeyValuePair<string, PropertyNode> item in lDictionary)
		{
			if (lDictionary2.TryGetValue(item.Key, out var value))
			{
				DoCompare(item.Value, value, result);
			}
			else
			{
				result.AddRemoved(item.Value);
			}
		}
		foreach (KeyValuePair<string, PropertyNode> item2 in lDictionary2)
		{
			if (!lDictionary.TryGetValue(item2.Key, out var _))
			{
				result.AddInserted(item2.Value);
			}
		}
	}

	private LDictionary<string, PropertyNode> FillChildrenByNameDictionary(PropertyNode node)
	{
		LDictionary<string, PropertyNode> lDictionary = new LDictionary<string, PropertyNode>(node.ChildCount);
		for (int i = 0; i < node.ChildCount; i++)
		{
			PropertyNode propertyNode = (PropertyNode)node.GetChild(i);
			lDictionary[propertyNode.PropertyItem.Name] = propertyNode;
		}
		return lDictionary;
	}
}
