using System;
using System.Collections;
using System.Collections.Specialized;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class FixedChoiceTableCellEditor : ITableCellEditor
{
	private StringCollection _itemList = new StringCollection();

	public string[] Items
	{
		get
		{
			string[] array = new string[_itemList.Count];
			_itemList.CopyTo(array, 0);
			return array;
		}
	}

	public bool OneClickEdit => false;

	public FixedChoiceTableCellEditor(ICollection itemList)
	{
		foreach (string item in itemList)
		{
			_itemList.Add(item);
		}
	}

	public object AcceptEdit(TableView tableView, int nRow, int nColumn, Control control)
	{
		return ((ComboBox)control).SelectedIndex;
	}

	public Control BeginEdit(TableView tableView, int nRow, int nColumn, ref bool bEditComplete)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		if (tableCell == null || tableCell.Value == null || !(tableCell.Value is int))
		{
			return null;
		}
		ComboBox comboBox = new ComboBox();
		StringEnumerator enumerator = _itemList.GetEnumerator();
		try
		{
			while (enumerator.MoveNext())
			{
				string current = enumerator.Current;
				comboBox.Items.Add(current);
			}
		}
		finally
		{
			if (enumerator is IDisposable disposable)
			{
				disposable.Dispose();
			}
		}
		comboBox.BackColor = tableCell.BackColor;
		comboBox.DropDownStyle = ComboBoxStyle.DropDownList;
		comboBox.Font = ((tableCell.Font != null) ? tableCell.Font : tableView.Font);
		comboBox.ForeColor = tableCell.ForeColor;
		comboBox.IntegralHeight = true;
		comboBox.SelectedIndex = (int)tableCell.Value;
		comboBox.Sorted = false;
		return comboBox;
	}
}
