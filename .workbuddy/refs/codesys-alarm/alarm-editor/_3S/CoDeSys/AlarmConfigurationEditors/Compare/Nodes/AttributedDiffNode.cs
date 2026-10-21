using System.Collections.Generic;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal abstract class AttributedDiffNode : IDiffGenericNodeWithAttribute
{
	private Dictionary<string, object> _htAttributes;

	internal void AddAttribute(string stAttribute)
	{
		if (_htAttributes == null)
		{
			_htAttributes = new Dictionary<string, object>();
		}
		if (!_htAttributes.ContainsKey(stAttribute))
		{
			_htAttributes.Add(stAttribute, null);
		}
	}

	public bool HasAttribute(string stAttribute)
	{
		if (_htAttributes == null)
		{
			return false;
		}
		return _htAttributes.ContainsKey(stAttribute);
	}
}
