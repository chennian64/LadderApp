using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;

internal abstract class AbstractAction
{
	protected IAlarmClassObjectModel _alarmClassObjectModel;

	protected IAlarmClassObjectEditorModelListener _alarmClassObjectEditorModelListener;

	protected AbstractAction(IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
	{
		_alarmClassObjectModel = alarmClassObjectModel;
		_alarmClassObjectEditorModelListener = alarmClassObjectEditorModelListener;
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}
}
