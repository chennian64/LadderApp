using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class NumericTableCellEditor : ITableCellEditor
{
	private bool _bHexadecimal;

	private decimal _decIncrement;

	private decimal _decMaximum;

	private decimal _decMinimum;

	private int _nDecimalPlaces;

	public bool OneClickEdit => false;

	public NumericTableCellEditor(decimal decMinimum, decimal decMaximum, decimal decIncrement, int nDecimalPlaces, bool bHexadecimal)
	{
		_decMinimum = decMinimum;
		_decMaximum = decMaximum;
		_decIncrement = decIncrement;
		_nDecimalPlaces = nDecimalPlaces;
		_bHexadecimal = bHexadecimal;
	}

	public object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control)
	{
		return ((NumericUpDown)control).Value;
	}

	public Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		TableColumnHeader tableColumnHeader = tableView.Columns[nColumn];
		if (tableCell != null && tableCell.Value != null && tableCell.Value is decimal)
		{
			return new NumericUpDown
			{
				BackColor = tableCell.BackColor,
				BorderStyle = BorderStyle.Fixed3D,
				Font = ((tableCell.Font != null) ? tableCell.Font : tableView.Font),
				ForeColor = tableCell.ForeColor,
				TextAlign = tableColumnHeader.TextAlign,
				Minimum = _decMinimum,
				Maximum = _decMaximum,
				Increment = _decIncrement,
				DecimalPlaces = _nDecimalPlaces,
				Hexadecimal = _bHexadecimal,
				Value = (decimal)tableCell.Value
			};
		}
		return null;
	}
}
