using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class NonEditableDiffNode : AttributedDiffNode, IDiffGenericNode
{
	protected readonly object _value;

	public IList<IDiffGenericNode> ChildNodes => (IList<IDiffGenericNode>)(object)new IDiffGenericNode[0];

	public virtual Icon Icon => null;

	internal NonEditableDiffNode(object value)
	{
		_value = value;
	}

	public virtual bool EqualsFlat(IDiffGenericNode other)
	{
		if (!(other is NonEditableDiffNode nonEditableDiffNode))
		{
			return false;
		}
		if (_value == null)
		{
			return nonEditableDiffNode._value == null;
		}
		return _value.Equals(nonEditableDiffNode._value);
	}

	public virtual string GetString()
	{
		if (_value == null)
		{
			return string.Empty;
		}
		return _value.ToString();
	}
}
