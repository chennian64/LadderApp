using System;
using System.Collections;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class FixedChoiceTreeTableViewEditor : ITreeTableViewEditor
{
	private LList<object> _items = new LList<object>();

	public FixedChoiceTreeTableViewEditor(ICollection items)
	{
		_items.Capacity = items.Count;
		foreach (object item in items)
		{
			_items.Add(item);
		}
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		return ((ComboBox)control).SelectedIndex;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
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
		object obj = node.CellValues[nModelColumnIndex];
		ComboBox comboBox = new ComboBox
		{
			BackColor = view.BackColor,
			Bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable),
			DropDownStyle = ComboBoxStyle.DropDownList,
			Font = view.Font,
			ForeColor = view.ForeColor,
			IntegralHeight = true,
			Sorted = false
		};
		foreach (object item2 in _items)
		{
			string item = ConvertToString(item2);
			comboBox.Items.Add(item);
		}
		comboBox.SelectedIndex = (int)obj;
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
