using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal sealed class ChangeStorageSizeAction : AbstractAction, IUndoableAction
{
	private ulong _ulOldSize;

	private ulong _ulNewSize;

	public string Description => string.Format(Strings.ChangeStorageSizeAction_Description, _ulOldSize, _ulNewSize);

	internal ChangeStorageSizeAction(ulong ulOldSize, ulong ulNewSize, IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectModel, databaseFileAlarmStorageObjectEditorModelListener)
	{
		_ulOldSize = ulOldSize;
		_ulNewSize = ulNewSize;
	}

	public object Undo()
	{
		return SetSize(_ulOldSize);
	}

	public object Redo()
	{
		return SetSize(_ulNewSize);
	}

	private EditorPosition SetSize(ulong ulSize)
	{
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).FileLimit;
		((IStorageSizeLimit)((fileLimit is IStorageSizeLimit) ? fileLimit : null)).Size = ulSize;
		_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeChanged(ulSize);
		return EditorPosition.MaximumStorageValue;
	}
}
