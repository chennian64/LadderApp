using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;

internal sealed class ChangeLimitAction : AbstractAction, IUndoableAction
{
	private static readonly Dictionary<FileLimit, Func<IFileLimit>> s_MapFileLimitToCreatorFunc;

	private IFileLimit _oldFileLimit;

	private IFileLimit _newFileLimit;

	public string Description => string.Format(Strings.ChangeFileLimitAction_Description, _oldFileLimit, _newFileLimit);

	static ChangeLimitAction()
	{
		s_MapFileLimitToCreatorFunc = new Dictionary<FileLimit, Func<IFileLimit>>();
		s_MapFileLimitToCreatorFunc.Add((FileLimit)0, APEnvironment.CreateNoLimit);
		s_MapFileLimitToCreatorFunc.Add((FileLimit)1, APEnvironment.CreateCountRecordsLimit);
		s_MapFileLimitToCreatorFunc.Add((FileLimit)2, APEnvironment.CreateStorageSizeLimit);
	}

	internal ChangeLimitAction(IFileLimit oldFileLimit, FileLimit newFileLimit, IDatabaseFileAlarmStorageObjectModel databaseFileAlarmStorageObjectModel, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectModel, databaseFileAlarmStorageObjectEditorModelListener)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		_oldFileLimit = oldFileLimit;
		_newFileLimit = CreateInstance(newFileLimit);
	}

	public object Undo()
	{
		return SetFileLimit(_oldFileLimit);
	}

	public object Redo()
	{
		return SetFileLimit(_newFileLimit);
	}

	private IFileLimit CreateInstance(FileLimit type)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		IFileLimit result = null;
		Func<IFileLimit> value = null;
		if (s_MapFileLimitToCreatorFunc.TryGetValue(type, out value))
		{
			result = value();
		}
		return result;
	}

	private EditorPosition SetFileLimit(IFileLimit limit)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Expected I4, but got Unknown
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_008c: Unknown result type (might be due to invalid IL or missing references)
		((IDatabaseFileRuntimeStorage)_databaseFileAlarmStorageObjectModel.DatabaseFileAlarmStorageObjectToModify).FileLimit = limit;
		_databaseFileAlarmStorageObjectEditorModelListener.LimitChanged(limit.Type);
		EnableComponents(limit.Type, _databaseFileAlarmStorageObjectEditorModelListener);
		ulong ulCountRecords = 0uL;
		ulong ulSize = 0uL;
		StorageSizeUnit unit = (StorageSizeUnit)1024;
		FileLimit type = limit.Type;
		switch ((int)type)
		{
		case 1:
		{
			ICountRecordsLimit val2 = (ICountRecordsLimit)(object)((limit is ICountRecordsLimit) ? limit : null);
			if (val2 != null)
			{
				ulCountRecords = val2.CountRecords;
			}
			break;
		}
		case 2:
		{
			IStorageSizeLimit val = (IStorageSizeLimit)(object)((limit is IStorageSizeLimit) ? limit : null);
			if (val != null)
			{
				ulSize = val.Size;
				unit = val.Unit;
			}
			break;
		}
		}
		_databaseFileAlarmStorageObjectEditorModelListener.CountRecordsChanged(ulCountRecords);
		_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeChanged(ulSize);
		_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeUnitChanged(unit);
		return GetEditorPosition(limit.Type);
	}

	private EditorPosition GetEditorPosition(FileLimit limit)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected I4, but got Unknown
		EditorPosition result = EditorPosition.Undefined;
		switch ((int)limit)
		{
		case 0:
			result = EditorPosition.NoLimit;
			break;
		case 1:
			result = EditorPosition.CountRecords;
			break;
		case 2:
			result = EditorPosition.MaximumStorage;
			break;
		}
		return result;
	}

	internal static void EnableComponents(FileLimit limit, IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between I4 and Unknown
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between I4 and Unknown
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Invalid comparison between I4 and Unknown
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Invalid comparison between Unknown and I4
		databaseFileAlarmStorageObjectEditorModelListener.SetEnabled(EditorPosition.MaximumStorageValue, 2 == (int)limit);
		databaseFileAlarmStorageObjectEditorModelListener.SetEnabled(EditorPosition.MaximumStorageUnit, 2 == (int)limit);
		databaseFileAlarmStorageObjectEditorModelListener.SetEnabled(EditorPosition.CountRecordsValue, 1 == (int)limit);
		databaseFileAlarmStorageObjectEditorModelListener.CircularBufferChanged((int)limit > 0);
	}
}
