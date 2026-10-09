using System;
using System.Collections;
using System.ComponentModel;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class StringChoiceTreeTableViewEditor : ITreeTableViewEditor
{
	private bool _bResultWithApostrophe;

	private bool _bSorted;

	private Hashtable _htStringToItem;

	private ArrayList _items;

	public StringChoiceTreeTableViewEditor(ICollection items)
	{
		_items = new ArrayList();
		_htStringToItem = new Hashtable();
		_bResultWithApostrophe = true;
		_items.AddRange(items);
	}

	public StringChoiceTreeTableViewEditor(ICollection items, bool bResultWithApostrophe, bool bSorted)
	{
		_items = new ArrayList();
		_htStringToItem = new Hashtable();
		_bResultWithApostrophe = true;
		_items.AddRange(items);
		_bResultWithApostrophe = bResultWithApostrophe;
		_bSorted = bSorted;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (((ComboBox)control).SelectedIndex < 0)
		{
			return ((ComboBox)control).Text;
		}
		object selectedItem = ((ComboBox)control).SelectedItem;
		object result = _htStringToItem[selectedItem];
		if (_bResultWithApostrophe)
		{
			return string.Concat("'", selectedItem, "'");
		}
		return result;
	}

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		string text = (string)node.CellValues[nColumnIndex];
		if (text.Length > 2 && _bResultWithApostrophe)
		{
			text = text.Substring(1, text.Length - 2);
		}
		ComboBox comboBox = new ComboBox
		{
			BackColor = view.BackColor,
			Bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable),
			DropDownStyle = ComboBoxStyle.DropDown,
			Font = view.Font,
			ForeColor = view.ForeColor,
			IntegralHeight = true,
			Sorted = _bSorted
		};
		_htStringToItem.Clear();
		int selectedIndex = 0;
		string selectedItem = string.Empty;
		int num = 0;
		foreach (object item in _items)
		{
			string text2 = ConvertToString(item);
			if (text2.Equals(text))
			{
				selectedIndex = num;
				selectedItem = text2;
			}
			comboBox.Items.Add(text2);
			_htStringToItem.Add(text2, item);
			num++;
		}
		if (_bSorted)
		{
			comboBox.SelectedItem = selectedItem;
			return comboBox;
		}
		comboBox.SelectedIndex = selectedIndex;
		return comboBox;
	}

	protected virtual string ConvertToString(object value)
	{
		if (value != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(value);
			if (converter != null && converter.CanConvertTo(typeof(string)))
			{
				return converter.ConvertToString(value);
			}
		}
		return null;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
