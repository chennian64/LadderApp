using System;
using System.ComponentModel;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TreeTableViewEditEventArgs : CancelEventArgs
{
	private int _nModelColumnIndex;

	private TreeTableViewNode _node;

	private object _value;

	public int ColumnIndex => _nModelColumnIndex;

	public TreeTableViewNode Node => _node;

	public object Value => _value;

	public TreeTableViewEditEventArgs(TreeTableViewNode node, int nModelColumnIndex, object value)
	{
		_node = node;
		_nModelColumnIndex = nModelColumnIndex;
		_value = value;
	}
}
