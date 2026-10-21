using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;

internal sealed class ChangePriorityAction : AbstractAction, IUndoableAction
{
	private byte _byOldPriority;

	private byte _byNewPriority;

	public string Description => string.Format(Strings.ChangePriorityAction_Description, _byOldPriority, _byNewPriority);

	internal ChangePriorityAction(byte byOldPriority, byte byNewPriority, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_byOldPriority = byOldPriority;
		_byNewPriority = byNewPriority;
	}

	public object Undo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.Priority = _byOldPriority;
		_alarmClassObjectEditorModelListener.PriorityChanged(_byOldPriority);
		return (object)(EditorPosition)1;
	}

	public object Redo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.Priority = _byNewPriority;
		_alarmClassObjectEditorModelListener.PriorityChanged(_byNewPriority);
		return (object)(EditorPosition)1;
	}
}
