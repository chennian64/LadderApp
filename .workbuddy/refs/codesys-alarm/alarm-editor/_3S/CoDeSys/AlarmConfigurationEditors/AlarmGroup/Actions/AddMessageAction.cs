using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class AddMessageAction : AbstractAction, IUndoableAction
{
	private int _iOldCountMessages;

	private int _iNewCountMessages;

	private string[] _stNewIDs;

	private bool[] _bNewIdsAlreadyExist;

	private AlarmGroupObjectEditorController _alarmGroupObjectEditorController;

	public string Description => Strings.AddMessageAction_Description;

	internal AddMessageAction(AlarmGroupObjectEditorController alarmGroupObjectEditorController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectEditorController, alarmGroupObjectEditorModelListener)
	{
		_iOldCountMessages = alarmGroupObjectEditorController.CountMessages;
		_iNewCountMessages = _iOldCountMessages + 1;
		IAlarm[] alarms = alarmGroupObjectEditorController.AlarmGroupObjectToModify.Alarms;
		int num = alarms.Length;
		_stNewIDs = new string[num];
		_bNewIdsAlreadyExist = new bool[num];
		if (num != 0)
		{
			for (int i = 0; i < num; i++)
			{
				string additionalTextID = Utils.GetAdditionalTextID(alarms[i], _iNewCountMessages);
				_stNewIDs[i] = additionalTextID;
				_bNewIdsAlreadyExist[i] = alarmGroupObjectEditorController.TextListAdapter.ContainsId(additionalTextID);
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
					val.RemoveMessage(_iNewCountMessages);
					if (!_bNewIdsAlreadyExist[i])
					{
						_alarmGroupObjectModel.TextListAdapter.RemoveId(_stNewIDs[i]);
					}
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
			for (int i = 0; i < alarms.Length; i++)
			{
				IAlarm obj = alarms[i];
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val != null)
				{
					val.AddMessage();
					val.SetMessageID(_iNewCountMessages, _stNewIDs[i]);
				}
				if (!_bNewIdsAlreadyExist[i])
				{
					_alarmGroupObjectModel.TextListAdapter.AddId(_stNewIDs[i]);
				}
			}
		}
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(alarms);
		return (object)(EditorPosition)0;
	}
}
