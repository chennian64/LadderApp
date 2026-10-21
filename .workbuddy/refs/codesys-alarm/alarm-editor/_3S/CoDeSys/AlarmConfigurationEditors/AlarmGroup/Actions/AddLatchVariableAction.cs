using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class AddLatchVariableAction : AbstractAction, IUndoableAction
{
	private int _iOldCountLatchVariables;

	private int _iNewCountLatchVariables;

	private AlarmGroupObjectEditorController _alarmGroupObjectEditorController;

	public string Description => Strings.AddLatchVariableAction_Description;

	internal AddLatchVariableAction(AlarmGroupObjectEditorController alarmGroupObjectEditorController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectEditorController, alarmGroupObjectEditorModelListener)
	{
		_iOldCountLatchVariables = alarmGroupObjectEditorController.CountLatchVariables;
		_iNewCountLatchVariables = _iOldCountLatchVariables + 1;
		_alarmGroupObjectEditorController = alarmGroupObjectEditorController;
	}

	public object Undo()
	{
		_alarmGroupObjectModel.CountLatchVariables = _iOldCountLatchVariables;
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			foreach (IAlarm obj in alarms)
			{
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.RemoveLatchVariable(_iNewCountLatchVariables);
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}

	public object Redo()
	{
		_alarmGroupObjectModel.CountLatchVariables = _iNewCountLatchVariables;
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			foreach (IAlarm obj in alarms)
			{
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.AddLatchVariable();
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}
}
