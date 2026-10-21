using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class RemoveLatchVariableAction : AbstractAction, IUndoableAction
{
	private int _iSelectedLatchVarIndex;

	private int _iOldCountLatchVariables;

	private int _iNewCountLatchVariables;

	private List<string> _lstOldLatchVarValues;

	private AlarmGroupObjectEditorController _alarmGroupObjectEditorController;

	public string Description => Strings.RemoveLatchVariableAction_Description;

	internal RemoveLatchVariableAction(AlarmGroupObjectEditorController alarmGroupObjectEditorController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, int iSelectedLatchVarIndex)
		: base(alarmGroupObjectEditorController, alarmGroupObjectEditorModelListener)
	{
		_iSelectedLatchVarIndex = iSelectedLatchVarIndex;
		_iOldCountLatchVariables = alarmGroupObjectEditorController.CountLatchVariables;
		_iNewCountLatchVariables = _iOldCountLatchVariables - 1;
		_lstOldLatchVarValues = new List<string>();
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToRead.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				string item = string.Empty;
				IAlarm obj = alarms[i];
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					item = val.GetLatchVariable(iSelectedLatchVarIndex);
				}
				_lstOldLatchVarValues.Add(item);
			}
		}
		_alarmGroupObjectEditorController = alarmGroupObjectEditorController;
	}

	public object Undo()
	{
		_alarmGroupObjectModel.CountLatchVariables = _iOldCountLatchVariables;
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				IAlarm obj = alarms[i];
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.AddLatchVariable();
					for (int num = _iOldCountLatchVariables; num > _iSelectedLatchVarIndex; num--)
					{
						val.SetLatchVariable(num, val.GetLatchVariable(num - 1));
					}
					val.SetLatchVariable(_iSelectedLatchVarIndex, _lstOldLatchVarValues[i]);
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
					val.RemoveLatchVariable(_iSelectedLatchVarIndex);
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}
}
