using System.Runtime.Serialization;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class TreeTableViewNodeInfo
{
	[DataMember]
	internal LList<AbstractTreeTableViewColumnInfo> Columns = new LList<AbstractTreeTableViewColumnInfo>();

	public TreeTableViewNodeInfo(TreeTableViewNode node, TreeTableView ttvControl)
	{
		ITreeTableModel model = ttvControl.Model;
		if (model == null)
		{
			return;
		}
		for (int i = 0; i < model.ColumnCount; i++)
		{
			AbstractTreeTableViewColumnInfo getColumnInfo = new TreeTableViewCellInfo(node, ttvControl, i).GetColumnInfo;
			if (getColumnInfo != null)
			{
				Columns.Add(getColumnInfo);
			}
		}
	}
}
