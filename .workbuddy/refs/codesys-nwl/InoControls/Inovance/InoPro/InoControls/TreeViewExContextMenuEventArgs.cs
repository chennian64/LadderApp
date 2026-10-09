using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TreeViewExContextMenuEventArgs
{
	private Point _clientPosition;

	private TreeNode _node;

	public Point ClientPosition => _clientPosition;

	public TreeNode Node => _node;

	public TreeViewExContextMenuEventArgs(Point position, TreeNode node)
	{
		_node = node;
		_clientPosition = position;
	}
}
