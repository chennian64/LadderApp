using System;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableModelEventArgs : EventArgs
{
	private bool _bDontCreateViewNode;

	private ITreeTableNode _child;

	private int _nChildIndex;

	private ITreeTableNode _parent;

	public ITreeTableNode Child => _child;

	public int ChildIndex => _nChildIndex;

	public bool DontCreateViewNode => _bDontCreateViewNode;

	public ITreeTableNode Parent => _parent;

	public TreeTableModelEventArgs(ITreeTableNode parent, int nChildIndex, ITreeTableNode child)
	{
		_parent = parent;
		_nChildIndex = nChildIndex;
		_child = child;
		_bDontCreateViewNode = false;
	}

	public TreeTableModelEventArgs(ITreeTableNode parent, int nChildIndex, ITreeTableNode child, bool bDoNotCreateViewNode)
	{
		_parent = parent;
		_nChildIndex = nChildIndex;
		_child = child;
		_bDontCreateViewNode = bDoNotCreateViewNode;
	}
}
