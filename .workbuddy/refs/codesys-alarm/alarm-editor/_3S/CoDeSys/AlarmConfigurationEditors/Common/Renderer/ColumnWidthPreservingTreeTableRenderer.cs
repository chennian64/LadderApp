using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;

internal class ColumnWidthPreservingTreeTableRenderer : LabelTreeTableViewRenderer
{
	internal ColumnWidthPreservingTreeTableRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
	}

	protected bool IsStoredColumnWidthAvailable(TreeTableViewNode node, int nColumnIndex)
	{
		bool result = false;
		if (node.View is IColumnWidthPreservingTreeTable)
		{
			int columnWidth = ((IColumnWidthPreservingTreeTable)node.View).GetColumnWidth(nColumnIndex);
			result = 0 <= columnWidth;
		}
		return result;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node.View is IColumnWidthPreservingTreeTable)
		{
			int columnWidth = ((IColumnWidthPreservingTreeTable)node.View).GetColumnWidth(nColumnIndex);
			if (0 <= columnWidth)
			{
				return columnWidth - 16;
			}
		}
		return base.GetPreferredWidth(node, nColumnIndex, g);
	}
}
