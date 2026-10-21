using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class ChangeDeactivationAction : AbstractAction, IUndoableAction
{
	private string _stOldDeactivation;

	private string _stNewDeactivation;

	public string Description => string.Format(Strings.ChangeDeactivationAlarmGroupAction_Description, _stOldDeactivation, _stNewDeactivation);

	internal ChangeDeactivationAction(string stOldDeactivation, string stNewDeactivation, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stOldDeactivation = stOldDeactivation;
		_stNewDeactivation = stNewDeactivation;
	}

	public object Undo()
	{
		_alarmGroupObjectModel.AlarmGroupObjectToModify.Deactivation = _stOldDeactivation;
		_alarmGroupObjectEditorModelListener.DeactivationChanged(_stOldDeactivation);
		return (object)(EditorPosition)101;
	}

	public object Redo()
	{
		_alarmGroupObjectModel.AlarmGroupObjectToModify.Deactivation = _stNewDeactivation;
		_alarmGroupObjectEditorModelListener.DeactivationChanged(_stNewDeactivation);
		return (object)(EditorPosition)101;
	}
}
