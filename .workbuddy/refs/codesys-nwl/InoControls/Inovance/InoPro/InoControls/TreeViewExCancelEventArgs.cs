using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TreeViewExCancelEventArgs : TreeViewExEventArgs
{
	private bool _bCancel;

	public bool Cancel
	{
		get
		{
			return _bCancel;
		}
		set
		{
			_bCancel = value;
		}
	}

	public TreeViewExCancelEventArgs(TreeNode node, bool bSelect)
		: base(node, bSelect)
	{
	}
}
