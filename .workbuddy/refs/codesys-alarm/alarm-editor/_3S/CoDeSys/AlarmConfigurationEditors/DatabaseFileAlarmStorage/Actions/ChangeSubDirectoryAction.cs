using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal sealed class ChangeSubDirectoryAction : AbstractAction, IUndoableAction
{
	private string _stOldSubDirectory;

	private string _stNewSubDirectory;

	public string Description => string.Format(Strings.ChangeSubdirectoryAction_Description, _stOldSubDirectory, _stNewSubDirectory);

	internal ChangeSubDirectoryAction(string stOldSubDirectory, string stNewSubDirectory, IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectModel, databaseFileAlarmStorageObjectEditorModelListener)
	{
		_stOldSubDirectory = stOldSubDirectory;
		_stNewSubDirectory = stNewSubDirectory;
	}

	public object Undo()
	{
		((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).SubDirectory = _stOldSubDirectory;
		_databaseFileAlarmStorageObjectEditorModelListener.SubDirectoryChanged(_stOldSubDirectory);
		return EditorPosition.SubDirectory;
	}

	public object Redo()
	{
		((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).SubDirectory = _stNewSubDirectory;
		_databaseFileAlarmStorageObjectEditorModelListener.SubDirectoryChanged(_stNewSubDirectory);
		return EditorPosition.SubDirectory;
	}
}
