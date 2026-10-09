using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class IconComboBoxTreeTableViewEditor : ITreeTableViewEditor
{
	private IconComboBoxItem[] _items;

	protected IconComboBoxItem[] Items
	{
		get
		{
			return _items;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException("Items");
			}
			_items = value;
		}
	}

	public IconComboBoxTreeTableViewEditor(IEnumerable<IconComboBoxItem> comboBoxItems)
	{
		if (comboBoxItems == null)
		{
			throw new ArgumentNullException("comboBoxItems");
		}
		_items = Fun.ToArr(comboBoxItems);
	}

	public virtual object AcceptEdit(TreeTableViewNode node, Control control)
	{
		object result = null;
		if (control is IconComboBox)
		{
			IconComboBox iconComboBox = (IconComboBox)control;
			if (iconComboBox.SelectedItem is IconComboBoxItem)
			{
				result = ((IconComboBoxItem)iconComboBox.SelectedItem).Tag;
			}
		}
		return result;
	}

	public virtual Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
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
		return BeginEdit(node.CellValues[nModelColumnIndex], node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable), view.BackColor, view.ForeColor, view.Font, nModelColumnIndex, cImmediate, ref bEditComplete);
	}

	public virtual Control BeginEdit(object value, Rectangle bounds, Color backColor, Color foreColor, Font font, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		IconComboBox obj = new IconComboBox
		{
			DropDownStyle = ComboBoxStyle.DropDownList
		};
		ComboBox.ObjectCollection items = obj.Items;
		object[] items2 = _items;
		items.AddRange(items2);
		obj.BackColor = backColor;
		obj.Bounds = bounds;
		obj.Font = font;
		obj.ForeColor = foreColor;
		obj.IntegralHeight = true;
		obj.SelectedIndex = GetIndexToSelect(value);
		return obj;
	}

	public virtual int GetIndexToSelect(object value)
	{
		object[] items = _items;
		return Array.IndexOf(items, value);
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
