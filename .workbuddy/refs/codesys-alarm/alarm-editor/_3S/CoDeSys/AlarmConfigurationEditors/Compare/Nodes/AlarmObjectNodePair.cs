using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class AlarmObjectNodePair : IDiffGenericNodePair
{
	private IDiffGenericNode _left;

	private IDiffGenericNode _right;

	public IDiffGenericNode Left => _left;

	public IDiffGenericNode Right => _right;

	internal AlarmObjectNodePair(IDiffGenericNode leftnode, IDiffGenericNode rightnode)
	{
		_left = leftnode;
		_right = rightnode;
	}
}
