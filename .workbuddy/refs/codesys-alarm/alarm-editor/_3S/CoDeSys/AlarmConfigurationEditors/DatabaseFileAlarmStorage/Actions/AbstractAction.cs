using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal abstract class AbstractAction
{
	protected IDatabaseFileAlarmStorageObjectModel _databaseFileAlarmStorageObjectModel;

	protected IDatabaseFileAlarmStorageObjectEditorModelListener _databaseFileAlarmStorageObjectEditorModelListener;

	protected AbstractAction(IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
	{
		_databaseFileAlarmStorageObjectModel = databaseFileAlarmStorageObjectModel;
		_databaseFileAlarmStorageObjectEditorModelListener = databaseFileAlarmStorageObjectEditorModelListener;
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}
}
