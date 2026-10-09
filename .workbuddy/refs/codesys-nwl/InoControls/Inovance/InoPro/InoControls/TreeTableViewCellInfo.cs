using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class TreeTableViewCellInfo
{
	private int _nColumn;

	private TreeTableViewNode _node;

	private ITreeTableViewRenderer _renderer;

	[DataMember]
	internal AbstractTreeTableViewColumnInfo ColumnInfo;

	public AbstractTreeTableViewColumnInfo GetColumnInfo
	{
		get
		{
			if (_renderer == null)
			{
				return null;
			}
			if (_renderer is ITreeTableViewRenderer3)
			{
				return new SpecificTreeTableViewColumnInfo(_renderer as ITreeTableViewRenderer3, _node, _nColumn);
			}
			if (_renderer is IconLabelTreeTableViewRenderer)
			{
				return new IconLabelTreeTableViewColumnInfo(_node.CellValues[_nColumn] as IconLabelTreeTableViewCellData);
			}
			if (_renderer is LabelTreeTableViewRenderer)
			{
				return new LabelTreeTableViewColumnInfo(_renderer.GetStringRepresentation(_node, _nColumn));
			}
			if (_renderer is CheckBoxTreeTableViewRenderer)
			{
				return new CheckBoxTreeTableViewColumnInfo((bool)_node.CellValues[_nColumn]);
			}
			return new GeneralTreeTableViewColumnInfo(_renderer.GetStringRepresentation(_node, _nColumn));
		}
	}

	public TreeTableViewCellInfo(TreeTableViewNode node, TreeTableView ttvControl, int nColumn)
	{
		_node = node;
		_nColumn = nColumn;
		ITreeTableModel model = ttvControl.Model;
		if (model != null)
		{
			_renderer = model.GetColumnRenderer(nColumn);
			ColumnInfo = GetColumnInfo;
		}
	}

	public bool ShouldSerializeColumnInfo()
	{
		return ColumnInfo != null;
	}
}
