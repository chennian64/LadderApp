using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;

internal sealed class ObservationTypeComboBoxTreeTableViewEditor : IconComboBoxTreeTableViewEditor
{
	private string[] _stComboItems;

	internal ObservationTypeComboBoxTreeTableViewEditor(List<IconComboBoxItem> comboBoxItems)
		: base(comboBoxItems)
	{
		_stComboItems = new string[comboBoxItems.Count];
		for (int i = 0; i < comboBoxItems.Count; i++)
		{
			_stComboItems[i] = comboBoxItems[i].Text;
		}
	}

	public override int GetIndexToSelect(object value)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		int result = -1;
		if (value != null && value is IObservationType)
		{
			int num = 0;
			bool flag = false;
			string name = ((IConfigurable)(IObservationType)value).Name;
			while (num < _stComboItems.Length && !flag)
			{
				if (name.Equals(_stComboItems[num]))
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
