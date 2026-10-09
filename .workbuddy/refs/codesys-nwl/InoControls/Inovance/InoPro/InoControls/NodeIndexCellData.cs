namespace Inovance.InoPro.InoControls;

public class NodeIndexCellData
{
	private int _nModelColumnIndex;

	private TreeTableViewNode _node;

	public int ColumnIndex => _nModelColumnIndex;

	public TreeTableViewNode Node => _node;

	public NodeIndexCellData(TreeTableViewNode node, int nModelColumnIndex)
	{
		_node = node;
		_nModelColumnIndex = nModelColumnIndex;
	}
}
