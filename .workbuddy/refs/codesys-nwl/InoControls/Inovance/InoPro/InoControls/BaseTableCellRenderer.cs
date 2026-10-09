using System.Drawing;
using _3S.CoDeSys.ControlsContrib.Common;

namespace Inovance.InoPro.InoControls;

public abstract class BaseTableCellRenderer : ITableCellRenderer
{
	public abstract void Draw(Graphics g, TableView tableView, int nRow, int nColumn);

	protected Brush GetBackBrush(TableView tableView, int nRow, int nColumn)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		bool flag = tableView.IsSelected(nRow, nColumn);
		if (!tableView.ContainsFocus && tableView.HideSelection)
		{
			flag = false;
		}
		Color color = ((!flag) ? tableCell.BackColor : ((!tableView.ContainsFocus) ? ColorHelper.CalculateColor(SystemColors.InactiveCaption, SystemColors.Window, 70) : ColorHelper.CalculateColor(SystemColors.Highlight, SystemColors.Window, 70)));
		return new SolidBrush(color);
	}

	protected Pen GetFocusPen(TableView tableView, int nRow, int nColumn)
	{
		if (!tableView.IsFocused(nRow, nColumn))
		{
			return null;
		}
		if (tableView.ContainsFocus)
		{
			return SystemPens.Highlight;
		}
		return new Pen(SystemColors.InactiveCaption);
	}
}
