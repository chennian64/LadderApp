using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class ChangeAlarmStorageAction : AbstractAction, IUndoableAction
{
	private IAlarmStorageObject _oldAlarmStorage;

	private IAlarmStorageObject _newAlarmStorage;

	public string Description
	{
		get
		{
			string arg = "(none)";
			string arg2 = "(none)";
			if (_oldAlarmStorage != null)
			{
				arg = ((IObject)_oldAlarmStorage).MetaObject.Name;
			}
			if (_newAlarmStorage != null)
			{
				arg2 = ((IObject)_newAlarmStorage).MetaObject.Name;
			}
			return string.Format(Strings.ChangeAlarmStorageAction_Description, arg, arg2);
		}
	}

	internal ChangeAlarmStorageAction(IAlarmStorageObject oldAlarmStorage, IAlarmStorageObject newAlarmStorage, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_oldAlarmStorage = oldAlarmStorage;
		_newAlarmStorage = newAlarmStorage;
	}

	public object Undo()
	{
		_alarmGroupObjectModel.AlarmGroupObjectToModify.SetAlarmStorage(_oldAlarmStorage);
		_alarmGroupObjectEditorModelListener.StorageObjectChanged(_oldAlarmStorage);
		_alarmGroupObjectEditorModelListener.StorageObjectNotFound(null);
		return (object)(EditorPosition)126;
	}

	public object Redo()
	{
		_alarmGroupObjectModel.AlarmGroupObjectToModify.SetAlarmStorage(_newAlarmStorage);
		_alarmGroupObjectEditorModelListener.StorageObjectChanged(_newAlarmStorage);
		_alarmGroupObjectEditorModelListener.StorageObjectNotFound(null);
		return (object)(EditorPosition)126;
	}
}
