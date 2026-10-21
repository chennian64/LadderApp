using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal abstract class ParentDiffNode : AttributedDiffNode, IDiffGenericNode
{
	private LList<IDiffGenericNode> _children;

	public IList<IDiffGenericNode> ChildNodes => _children;

	public abstract Icon Icon { get; }

	internal ParentDiffNode()
	{
		_children = new LList<IDiffGenericNode>();
	}

	public abstract bool EqualsFlat(IDiffGenericNode other);

	public abstract string GetString();

	internal void AddChild(IDiffGenericNode node)
	{
		_children.Add(node);
	}
}
