using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class InvisibleRootDiffNode : ParentDiffNode, IDiffGenericListNode, IDiffGenericNode
{
	public override Icon Icon => null;

	public override string GetString()
	{
		return null;
	}

	public void InsertAndDeleteFromList(IObject obj, IEnumerable<IDiffGenericListMemberNode> insertions, IEnumerable<IDiffGenericListMemberNode> deletions)
	{
	}

	public override bool EqualsFlat(IDiffGenericNode other)
	{
		return false;
	}
}
