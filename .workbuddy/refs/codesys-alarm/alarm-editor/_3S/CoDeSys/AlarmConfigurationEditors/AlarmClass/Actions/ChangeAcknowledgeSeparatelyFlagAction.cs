using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;

internal sealed class ChangeAcknowledgeSeparatelyFlagAction : AbstractAction, IUndoableAction
{
	private bool _bNewFlag;

	public string Description => string.Format(Strings.ChangeAcknowledgeSeparatelyAction_Description, _bNewFlag);

	internal ChangeAcknowledgeSeparatelyFlagAction(bool bNewFlag, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_bNewFlag = bNewFlag;
	}

	public object Undo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.AcknowledgeSeparately = !_bNewFlag;
		_alarmClassObjectEditorModelListener.AcknowledgeSeparatelyChanged(!_bNewFlag);
		return (object)(EditorPosition)4;
	}

	public object Redo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.AcknowledgeSeparately = _bNewFlag;
		_alarmClassObjectEditorModelListener.AcknowledgeSeparatelyChanged(_bNewFlag);
		return (object)(EditorPosition)4;
	}
}
