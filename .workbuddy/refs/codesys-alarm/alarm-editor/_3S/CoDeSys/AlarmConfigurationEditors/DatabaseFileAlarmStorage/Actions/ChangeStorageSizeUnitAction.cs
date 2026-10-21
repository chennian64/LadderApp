using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal sealed class ChangeStorageSizeUnitAction : AbstractAction, IUndoableAction
{
	private StorageSizeUnit _oldUnit;

	private StorageSizeUnit _newUnit;

	public string Description => string.Format(Strings.ChangeStorageSizeUnitAction_Description, _oldUnit, _newUnit);

	internal ChangeStorageSizeUnitAction(StorageSizeUnit oldUnit, StorageSizeUnit newUnit, IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectModel, databaseFileAlarmStorageObjectEditorModelListener)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		_oldUnit = oldUnit;
		_newUnit = newUnit;
	}

	public object Undo()
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		return SetUnit(_oldUnit);
	}

	public object Redo()
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		return SetUnit(_newUnit);
	}

	private EditorPosition SetUnit(StorageSizeUnit unit)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).FileLimit;
		((IStorageSizeLimit)((fileLimit is IStorageSizeLimit) ? fileLimit : null)).Unit = unit;
		_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeUnitChanged(unit);
		return EditorPosition.MaximumStorageUnit;
	}
}
