using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class ImportAlarmsAction : AbstractAction, IUndoableAction
{
	private IAlarm[] _oldAlarms;

	private IAlarm[] _newAlarms;

	private string _stOldTextListContent;

	private string _stNewTextListContent;

	private AlarmGroupObjectEditorController _alarmGroupController;

	public string Description => Strings.ImportAlarmsAction_Description;

	internal ImportAlarmsAction(IAlarm[] oldAlarms, IAlarm[] newAlarms, string stOldTextListContent, string stNewTextListContent, AlarmGroupObjectEditorController alarmGroupController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupController, alarmGroupObjectEditorModelListener)
	{
		_oldAlarms = oldAlarms;
		_newAlarms = newAlarms;
		_stOldTextListContent = stOldTextListContent;
		_stNewTextListContent = stNewTextListContent;
		_alarmGroupController = alarmGroupController;
	}

	private void PerformChange(IAlarm[] alarmsToDelete, IAlarm[] alarmsToInsert, string stTextListContent)
	{
		if (alarmsToDelete != null)
		{
			for (int i = 0; i < alarmsToDelete.Length; i++)
			{
				_alarmGroupObjectModel.AlarmGroupObjectToModify.RemoveAlarm(alarmsToDelete[i]);
			}
		}
		if (alarmsToInsert != null)
		{
			for (int j = 0; j < alarmsToInsert.Length; j++)
			{
				_alarmGroupObjectModel.AlarmGroupObjectToModify.AddAlarm(alarmsToInsert[j]);
			}
		}
		ITextListObject textListObjectToModify = _alarmGroupController.TextListObjectToModify;
		if (textListObjectToModify != null)
		{
			try
			{
				textListObjectToModify.Import(string.Empty, (TextListFileType)1);
				textListObjectToModify.Import(stTextListContent, (TextListFileType)1);
			}
			finally
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(((IObject)textListObjectToModify).MetaObject, true, (object)null);
			}
		}
		_alarmGroupController.CreateAlarmsTableModel(alarmsToInsert);
	}

	public object Undo()
	{
		PerformChange(_newAlarms, _oldAlarms, _stOldTextListContent);
		return (object)(EditorPosition)0;
	}

	public object Redo()
	{
		PerformChange(_oldAlarms, _newAlarms, _stNewTextListContent);
		return (object)(EditorPosition)0;
	}
}
