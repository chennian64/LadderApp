using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal abstract class AbstractAction
{
	protected IAlarmGroupObjectModel _alarmGroupObjectModel;

	protected IAlarmGroupObjectEditorModelListener _alarmGroupObjectEditorModelListener;

	protected AbstractAction(IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		_alarmGroupObjectModel = alarmGroupObjectModel;
		_alarmGroupObjectEditorModelListener = alarmGroupObjectEditorModelListener;
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}

	protected void UpdateAlarmIDGenerator()
	{
		long[] alreadyUsedAlarmIDs = _alarmGroupObjectModel.AlreadyUsedAlarmIDs;
		_alarmGroupObjectModel.AlarmIDGenerator.Reset();
		_alarmGroupObjectModel.AlarmIDGenerator.RestoreFromString("-1");
		if (alreadyUsedAlarmIDs != null)
		{
			for (int i = 0; i < alreadyUsedAlarmIDs.Length; i++)
			{
				_alarmGroupObjectModel.AlarmIDGenerator.Use(alreadyUsedAlarmIDs[i]);
			}
		}
	}
}
