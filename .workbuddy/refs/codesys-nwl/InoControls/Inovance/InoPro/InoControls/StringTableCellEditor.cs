using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class StringTableCellEditor : ITableCellEditor
{
	public bool OneClickEdit => false;

	public object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control)
	{
		return control.Text;
	}

	public Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		TableColumnHeader tableColumnHeader = tableView.Columns[nColumn];
		if (tableCell != null && tableCell.Value != null && tableCell.Value is string)
		{
			TextBox textBox = new TextBox();
			textBox.BackColor = tableCell.BackColor;
			textBox.BorderStyle = BorderStyle.Fixed3D;
			textBox.Font = ((tableCell.Font != null) ? tableCell.Font : tableView.Font);
			textBox.ForeColor = tableCell.ForeColor;
			textBox.Multiline = false;
			textBox.ScrollBars = ScrollBars.None;
			textBox.Text = (string)tableCell.Value;
			textBox.TextAlign = tableColumnHeader.TextAlign;
			textBox.SelectAll();
			return textBox;
		}
		return null;
	}
}
