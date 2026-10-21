using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal sealed class ChangeCountRecordsAction : AbstractAction, IUndoableAction
{
	private ulong _ulOldCountRecords;

	private ulong _ulNewCountRecords;

	public string Description => string.Format(Strings.ChangeCountRecordsAction_Description, _ulOldCountRecords, _ulNewCountRecords);

	internal ChangeCountRecordsAction(ulong ulOldCountRecords, ulong ulNewCountRecords, IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectModel, databaseFileAlarmStorageObjectEditorModelListener)
	{
		_ulOldCountRecords = ulOldCountRecords;
		_ulNewCountRecords = ulNewCountRecords;
	}

	public object Undo()
	{
		return SetCountRecords(_ulOldCountRecords);
	}

	public object Redo()
	{
		return SetCountRecords(_ulNewCountRecords);
	}

	private EditorPosition SetCountRecords(ulong ulCountRecords)
	{
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).FileLimit;
		((ICountRecordsLimit)((fileLimit is ICountRecordsLimit) ? fileLimit : null)).CountRecords = ulCountRecords;
		_databaseFileAlarmStorageObjectEditorModelListener.CountRecordsChanged(ulCountRecords);
		return EditorPosition.CountRecordsValue;
	}
}
