using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class TitledDiffNode : ParentDiffNode, IDiffGenericNode, IDiffGenericListMemberNode
{
	private readonly string _stTitle;

	private readonly Icon _icon;

	public override Icon Icon => _icon;

	public virtual int VirtualIndex
	{
		get
		{
			return 0;
		}
		set
		{
		}
	}

	internal TitledDiffNode(string stTitle, Icon icon)
	{
		_stTitle = stTitle;
		_icon = icon;
	}

	public override bool EqualsFlat(IDiffGenericNode other)
	{
		if (other is TitledDiffNode titledDiffNode)
		{
			return titledDiffNode.GetString() == GetString();
		}
		return false;
	}

	public override string GetString()
	{
		return _stTitle;
	}

	public virtual void InsertAndDeleteFromList(IObject obj, IEnumerable<IDiffGenericListMemberNode> insertions, IEnumerable<IDiffGenericListMemberNode> deletions)
	{
	}
}
