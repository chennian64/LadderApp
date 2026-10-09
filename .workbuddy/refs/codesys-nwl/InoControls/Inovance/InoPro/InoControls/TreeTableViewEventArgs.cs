using System;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableViewEventArgs : EventArgs
{
	private TreeTableViewAction _action;

	private TreeTableViewNode _node;

	public TreeTableViewAction Action => _action;

	public TreeTableViewNode Node => _node;

	public TreeTableViewEventArgs(TreeTableViewNode node, TreeTableViewAction action)
	{
		_node = node;
		_action = action;
	}
}
