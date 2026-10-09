using System.Drawing;

namespace Inovance.InoPro.InoControls;

public interface ITableCellRenderer
{
	void Draw(Graphics g, TableView tableView, int nRow, int nColumn);
}
