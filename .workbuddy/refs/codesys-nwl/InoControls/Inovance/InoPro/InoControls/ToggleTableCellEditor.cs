using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ToggleTableCellEditor : ITableCellEditor
{
	private class DummyControl : Control
	{
		private bool _bValue;

		public bool Value => _bValue;

		public DummyControl(bool bValue)
		{
			_bValue = bValue;
		}
	}

	public bool OneClickEdit => true;

	public object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control)
	{
		return ((DummyControl)control).Value;
	}

	public Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		DummyControl result = null;
		if (tableCell != null && tableCell.Value != null && tableCell.Value is bool)
		{
			result = new DummyControl(!(bool)tableCell.Value);
			bEditComplete = true;
		}
		return result;
	}
}
