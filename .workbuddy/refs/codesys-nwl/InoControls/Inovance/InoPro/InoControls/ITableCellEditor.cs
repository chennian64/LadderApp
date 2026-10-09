using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public interface ITableCellEditor
{
	bool OneClickEdit { get; }

	object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control);

	Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete);
}
