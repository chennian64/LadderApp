using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;

internal sealed class AlarmClassComboBoxTreeTableViewEditor : IconComboBoxTreeTableViewEditor
{
	private List<string> _lstComboItems;

	internal AlarmClassComboBoxTreeTableViewEditor(List<IconComboBoxItem> comboBoxItems)
		: base(comboBoxItems)
	{
	}

	internal void SetAlarmClasses(IAlarmClassObject[] alarmClasses)
	{
		_lstComboItems = new List<string>();
		if (alarmClasses != null)
		{
			base.Items = new IconComboBoxItem[alarmClasses.Length];
			for (int i = 0; i < alarmClasses.Length; i++)
			{
				IconComboBoxItem iconComboBoxItem = new IconComboBoxItem(((IObject)alarmClasses[i]).MetaObject.Name, AlarmTreeTableModel.DetermineIcon(alarmClasses[i]), alarmClasses[i]);
				base.Items[i] = iconComboBoxItem;
				_lstComboItems.Add(iconComboBoxItem.Text);
			}
		}
	}

	public override int GetIndexToSelect(object value)
	{
		int result = -1;
		if (value != null && value is IAlarmClassAdapter && _lstComboItems != null)
		{
			int num = 0;
			bool flag = false;
			string name = ((IAlarmClassAdapter)value).Name;
			while (num < _lstComboItems.Count && !flag)
			{
				if (name.Equals(_lstComboItems[num]))
				{
					flag = true;
					result = num;
				}
				else
				{
					num++;
				}
			}
		}
		return result;
	}
}
