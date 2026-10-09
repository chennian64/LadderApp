using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class DropDownEditableTreeTableViewEditor : ITreeTableViewEditor
{
	private short _defaultValue;

	private string _sDefaultValue;

	public DropDownEditableTreeTableViewEditor(short iDefault, string sDefault)
	{
		_defaultValue = iDefault;
		if (sDefault == string.Empty)
		{
			_sDefaultValue = Strings.DropDown_StyleValue;
		}
		else
		{
			_sDefaultValue = sDefault;
		}
	}

	public virtual object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (((ComboBox)control).SelectedIndex != -1)
		{
			return _defaultValue;
		}
		if (control.Tag is Type)
		{
			return ConvertFromString(control.Text, (Type)control.Tag);
		}
		return null;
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
			Font = view.Font,
			ForeColor = view.ForeColor,
			DropDownStyle = ComboBoxStyle.DropDown
		};
		comboBox.Items.Add(_sDefaultValue);
		if ((short)obj != _defaultValue)
		{
			comboBox.Text = obj.ToString();
		}
		else
		{
			comboBox.Text = string.Empty;
		}
		comboBox.Tag = obj?.GetType();
		return comboBox;
	}

	protected virtual object ConvertFromString(string stText, Type type)
	{
		if (stText != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(type);
			if (converter != null && converter.CanConvertFrom(typeof(string)))
			{
				return converter.ConvertFromString(stText);
			}
		}
		return null;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
