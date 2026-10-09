using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableViewDragEventArgs : EventArgs
{
	private MouseButtons _button;

	private TreeTableViewNode _node;

	public MouseButtons Button => _button;

	public TreeTableViewNode Node => _node;

	public TreeTableViewDragEventArgs(TreeTableViewNode node, MouseButtons button)
	{
		_node = node;
		_button = button;
	}
}
