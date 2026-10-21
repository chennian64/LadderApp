using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

internal interface IAlarmGroupObjectModel
{
	IAlarmGroupObject AlarmGroupObjectToModify { get; }

	IAlarmGroupObject AlarmGroupObjectToRead { get; }

	AlarmTreeTableModel AlarmTreeTableModel { get; }

	ITextListAdapter TextListAdapter { get; set; }

	IUniqueIdGenerator AlarmIDGenerator { get; }

	long[] AlreadyUsedAlarmIDs { get; }

	IAlarmStorageObject[] AlarmStorageObjects { get; }

	IAlarmClassObject[] AlarmClasses { get; }

	int CountLatchVariables { get; set; }

	int CountMessages { get; set; }

	void SelectedAlarmsChanged(int[] selection);
}
