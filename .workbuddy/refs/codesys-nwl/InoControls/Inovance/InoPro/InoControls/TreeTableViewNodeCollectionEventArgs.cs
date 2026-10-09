using System;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableViewNodeCollectionEventArgs : EventArgs
{
	private int[] _indices;

	private TreeTableViewNode[] _nodes;

	private TreeTableViewNode[] _oldNodes;

	public int[] Indices => _indices;

	public TreeTableViewNode[] Nodes => _nodes;

	public TreeTableViewNode[] OldNodes => _oldNodes;

	public TreeTableViewNodeCollectionEventArgs(int nIndex, TreeTableViewNode node)
		: this(nIndex, node, null)
	{
	}

	public TreeTableViewNodeCollectionEventArgs(int[] indices, TreeTableViewNode[] nodes)
		: this(indices, nodes, null)
	{
	}

	public TreeTableViewNodeCollectionEventArgs(int nIndex, TreeTableViewNode node, TreeTableViewNode oldNode)
	{
		int[] indices = new int[1] { nIndex };
		TreeTableViewNode[] nodes = new TreeTableViewNode[1] { node };
		Init(indices, nodes, null);
	}

	public TreeTableViewNodeCollectionEventArgs(int[] indices, TreeTableViewNode[] nodes, TreeTableViewNode[] oldNodes)
	{
		Init(indices, nodes, oldNodes);
	}

	private void Init(int[] indices, TreeTableViewNode[] nodes, TreeTableViewNode[] oldNodes)
	{
		_indices = indices;
		_nodes = nodes;
		_oldNodes = oldNodes;
	}
}
