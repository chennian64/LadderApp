using System;
using System.ComponentModel;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableViewCancelEventArgs : CancelEventArgs
{
	private TreeTableViewAction _action;

	private TreeTableViewNode _node;

	public TreeTableViewAction Action => _action;

	public TreeTableViewNode Node => _node;

	public TreeTableViewCancelEventArgs(TreeTableViewNode node, TreeTableViewAction action)
	{
		_node = node;
		_action = action;
	}
}
