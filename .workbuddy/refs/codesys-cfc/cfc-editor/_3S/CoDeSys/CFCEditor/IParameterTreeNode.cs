using System.Collections.Generic;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal interface IParameterTreeNode : ITreeTableNode
{
	IList<IParameterTreeNode> ChildNodes { get; }

	int CompareTo(IParameterTreeNode otherNode, int sortColumn);
}
