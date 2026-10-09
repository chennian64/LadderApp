using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TreeViewExEventArgs
{
	private bool _bSelect;

	private TreeNode _node;

	public TreeNode Node => _node;

	public bool Select => _bSelect;

	public TreeViewExEventArgs(TreeNode node, bool bSelect)
	{
		_node = node;
		_bSelect = bSelect;
	}
}
