using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public abstract class DialogTableCellEditor : ITableCellEditor
{
	public bool OneClickEdit => false;

	public object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control)
	{
		return ((TextBoxWithButton)control).TextBox.Text;
	}

	public Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		TableColumnHeader tableColumnHeader = tableView.Columns[nColumn];
		if (tableCell != null && tableCell.Value != null && tableCell.Value is string)
		{
			TextBoxWithButton textBoxWithButton = new TextBoxWithButton();
			textBoxWithButton.TextBox.BackColor = tableCell.BackColor;
			textBoxWithButton.TextBox.BorderStyle = BorderStyle.Fixed3D;
			textBoxWithButton.TextBox.Font = ((tableCell.Font != null) ? tableCell.Font : tableView.Font);
			textBoxWithButton.TextBox.ForeColor = tableCell.ForeColor;
			textBoxWithButton.TextBox.Multiline = false;
			textBoxWithButton.TextBox.ScrollBars = ScrollBars.None;
			textBoxWithButton.TextBox.Text = (string)tableCell.Value;
			textBoxWithButton.TextBox.TextAlign = tableColumnHeader.TextAlign;
			textBoxWithButton.Button.Click += OnButtonClick;
			textBoxWithButton.TextBox.SelectAll();
			return textBoxWithButton;
		}
		return null;
	}

	protected abstract void HandleButtonClick(TextBoxWithButton control);

	private void OnButtonClick(object sender, EventArgs e)
	{
		TextBoxWithButton control = (TextBoxWithButton)((Control)sender).Parent;
		HandleButtonClick(control);
	}
}
