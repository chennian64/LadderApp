using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class RemoveMessageAction : AbstractAction, IUndoableAction
{
	private int _iSelectedMessageIndex;

	private int _iOldCountMessages;

	private int _iNewCountMessages;

	private List<string> _lstOldMessageTextIDs;

	private AlarmGroupObjectEditorController _alarmGroupObjectEditorController;

	public string Description => Strings.RemoveMessageAction_Description;

	internal RemoveMessageAction(AlarmGroupObjectEditorController alarmGroupObjectEditorController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, int iSelectedMessageIndex)
		: base(alarmGroupObjectEditorController, alarmGroupObjectEditorModelListener)
	{
		_iSelectedMessageIndex = iSelectedMessageIndex;
		_iOldCountMessages = alarmGroupObjectEditorController.CountMessages;
		_iNewCountMessages = _iOldCountMessages - 1;
		_lstOldMessageTextIDs = new List<string>();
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
					item = val.GetMessageID(iSelectedMessageIndex);
				}
				_lstOldMessageTextIDs.Add(item);
			}
		}
		_alarmGroupObjectEditorController = alarmGroupObjectEditorController;
	}

	public object Undo()
	{
		_alarmGroupObjectModel.CountMessages = _iOldCountMessages;
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				IAlarm obj = alarms[i];
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.AddMessage();
					for (int num = _iOldCountMessages; num > _iSelectedMessageIndex; num--)
					{
						val.SetMessageID(num, val.GetMessageID(num - 1));
					}
					val.SetMessageID(_iSelectedMessageIndex, _lstOldMessageTextIDs[i]);
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}

	public object Redo()
	{
		_alarmGroupObjectModel.CountMessages = _iNewCountMessages;
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			foreach (IAlarm obj in alarms)
			{
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.RemoveMessage(_iSelectedMessageIndex);
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}
}
