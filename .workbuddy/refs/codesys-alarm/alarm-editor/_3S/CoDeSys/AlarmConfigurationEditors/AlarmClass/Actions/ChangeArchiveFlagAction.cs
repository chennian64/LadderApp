using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;

internal sealed class ChangeArchiveFlagAction : AbstractAction, IUndoableAction
{
	private bool _bNewFlag;

	public string Description => string.Format(Strings.ChangeArchiveFlagAction_Description, _bNewFlag);

	internal ChangeArchiveFlagAction(bool bNewFlag, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_bNewFlag = bNewFlag;
	}

	public object Undo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.Archiving = !_bNewFlag;
		_alarmClassObjectEditorModelListener.ArchivingChanged(!_bNewFlag);
		return (object)(EditorPosition)2;
	}

	public object Redo()
	{
		_alarmClassObjectModel.AlarmClassObjectToModify.Archiving = _bNewFlag;
		_alarmClassObjectEditorModelListener.ArchivingChanged(_bNewFlag);
		return (object)(EditorPosition)2;
	}
}
