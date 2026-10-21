using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;

internal sealed class HigherPrioAlarmComboBoxTreeTableViewEditor : ITreeTableViewEditor
{
	private AlarmTreeTableModel _tableModel;

	internal HigherPrioAlarmComboBoxTreeTableViewEditor(AlarmTreeTableModel tableModel)
	{
		_tableModel = tableModel;
	}

	private void _cb_DropDown(object sender, EventArgs e)
	{
		TabularComboBox tabularComboBox = (TabularComboBox)sender;
		tabularComboBox.DropDownWidth = 20 + tabularComboBox.GetMaxWithID(tabularComboBox.Font) + 4 + tabularComboBox.GetMaxWithDetails(tabularComboBox.Font) + 20;
	}

	private bool HasReferenceTo(Dictionary<string, string> references, string stID, string stReferenceID)
	{
		if (string.IsNullOrEmpty(stID))
		{
			return false;
		}
		if (stID.Equals(stReferenceID))
		{
			return true;
		}
		string value = null;
		while (references.TryGetValue(stID, out value))
		{
			if (value.Equals(stReferenceID))
			{
				return true;
			}
			stID = value;
		}
		return false;
	}

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node != null)
		{
			string text = node.CellValues[nColumnIndex] as string;
			string stReferenceID = node.CellValues[0] as string;
			int num = -1;
			int num2 = -1;
			AlarmTreeTableNode[] nodes = _tableModel.Nodes;
			TabularComboBox tabularComboBox = new TabularComboBox();
			tabularComboBox.DropDownStyle = ComboBoxStyle.DropDownList;
			tabularComboBox.DropDown += _cb_DropDown;
			tabularComboBox.Font = new Font(FontFamily.GenericMonospace, 8f, FontStyle.Regular);
			if (nodes != null)
			{
				Dictionary<string, string> dictionary = new Dictionary<string, string>();
				for (int i = 0; i < nodes.Length; i++)
				{
					IAlarm alarm = nodes[i].Alarm;
					if (alarm != null && !string.IsNullOrEmpty(alarm.HigherPrioAlarm))
					{
						dictionary.Add(alarm.ID, alarm.HigherPrioAlarm);
					}
				}
				tabularComboBox.Items.Add(new IconComboBoxItem(string.Empty, null, null));
				for (int j = 0; j < nodes.Length; j++)
				{
					if (node.Equals(nodes[j]))
					{
						continue;
					}
					IAlarm alarm2 = nodes[j].Alarm;
					if (alarm2 != null && !HasReferenceTo(dictionary, alarm2.ID, stReferenceID))
					{
						Icon icon = AlarmTreeTableModel.DetermineIcon(alarm2.ObservationType);
						IconComboBoxItem item = new IconComboBoxItem(alarm2.ID, icon, alarm2);
						num++;
						tabularComboBox.Items.Add(item);
						if (!string.IsNullOrEmpty(text) && text.Equals(alarm2.ID))
						{
							num2 = num;
						}
					}
				}
			}
			TreeTableView view = node.View;
			if (view != null)
			{
				tabularComboBox.BackColor = view.BackColor;
				tabularComboBox.Bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable);
				tabularComboBox.Font = view.Font;
				tabularComboBox.ForeColor = view.ForeColor;
				tabularComboBox.IntegralHeight = true;
				if (0 <= num2)
				{
					tabularComboBox.SelectedIndex = num2;
				}
			}
			return tabularComboBox;
		}
		return null;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		object result = null;
		if (control is ComboBox)
		{
			ComboBox comboBox = (ComboBox)control;
			if (comboBox.SelectedItem is IconComboBoxItem)
			{
				result = ((IconComboBoxItem)comboBox.SelectedItem).Tag;
			}
		}
		return result;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
