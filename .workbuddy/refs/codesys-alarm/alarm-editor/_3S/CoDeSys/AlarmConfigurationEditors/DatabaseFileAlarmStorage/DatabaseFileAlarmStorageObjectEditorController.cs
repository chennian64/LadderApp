#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Actions;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

internal sealed class DatabaseFileAlarmStorageObjectEditorController : AlarmObjectEditorController, IDatabaseFileAlarmStorageObjectEditorViewListener, IAlarmObjectEditorViewListener, IEditor, IDatabaseFileAlarmStorageObjectModel
{
	private IDatabaseFileAlarmStorageObjectEditorModelListener _databaseFileAlarmStorageObjectEditorModelListener;

	private bool _bEventHandlerRegistered;

	private bool CanApplyChange
	{
		get
		{
			if (!_bDuringReload)
			{
				if (DatabaseFileAlarmStorageObjectToRead == null)
				{
					return false;
				}
				return true;
			}
			return false;
		}
	}

	private IDatabaseFileAlarmStorageObject DatabaseFileAlarmStorageObjectToRead
	{
		get
		{
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Expected O, but got Unknown
			IMetaObject objectToRead = GetObjectToRead();
			Debug.Assert(objectToRead != null);
			return (IDatabaseFileAlarmStorageObject)objectToRead.Object;
		}
	}

	public IDatabaseFileAlarmStorageObject DatabaseFileAlarmStorageObjectToModify
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0018: Expected O, but got Unknown
			IDatabaseFileAlarmStorageObject result = null;
			try
			{
				IMetaObject objectToModify = GetObjectToModify();
				if (objectToModify != null)
				{
					result = (IDatabaseFileAlarmStorageObject)objectToModify.Object;
				}
			}
			catch
			{
			}
			return result;
		}
	}

	internal DatabaseFileAlarmStorageObjectEditorController(IDatabaseFileAlarmStorageObjectEditorModelListener databaseFileAlarmStorageObjectEditorModelListener)
		: base(databaseFileAlarmStorageObjectEditorModelListener)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Expected O, but got Unknown
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Expected O, but got Unknown
		_databaseFileAlarmStorageObjectEditorModelListener = databaseFileAlarmStorageObjectEditorModelListener;
		_undoMgr.ActionRedone += new UndoEventHandler(OnActionUndoneOrRedone);
		_undoMgr.ActionUndone += new UndoEventHandler(OnActionUndoneOrRedone);
		_bEventHandlerRegistered = true;
	}

	~DatabaseFileAlarmStorageObjectEditorController()
	{
		UnregisterEventHandler();
	}

	private void UnregisterEventHandler()
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Expected O, but got Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected O, but got Unknown
		if (_bEventHandlerRegistered)
		{
			_undoMgr.ActionRedone -= new UndoEventHandler(OnActionUndoneOrRedone);
			_undoMgr.ActionUndone -= new UndoEventHandler(OnActionUndoneOrRedone);
			_bEventHandlerRegistered = false;
		}
	}

	public void SubDirectoryChanged(string stSubDirectory)
	{
		if (!CanApplyChange)
		{
			return;
		}
		string subDirectory = ((IDatabaseFileRuntimeStorage)DatabaseFileAlarmStorageObjectToRead).SubDirectory;
		if (!stSubDirectory.Equals(subDirectory))
		{
			IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToModify = DatabaseFileAlarmStorageObjectToModify;
			if (databaseFileAlarmStorageObjectToModify == null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.SubDirectoryChanged(subDirectory);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeSubDirectoryAction(subDirectory, stSubDirectory, this, _databaseFileAlarmStorageObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void LimitChanged(FileLimit limit)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		if (!CanApplyChange)
		{
			return;
		}
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)DatabaseFileAlarmStorageObjectToRead).FileLimit;
		if (limit != fileLimit.Type)
		{
			IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToModify = DatabaseFileAlarmStorageObjectToModify;
			if (databaseFileAlarmStorageObjectToModify == null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.LimitChanged(fileLimit.Type);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeLimitAction(fileLimit, limit, this, _databaseFileAlarmStorageObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void CountRecordsChanged(ulong ulCountRecords)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)DatabaseFileAlarmStorageObjectToRead).FileLimit;
		ICountRecordsLimit val = (ICountRecordsLimit)(object)((fileLimit is ICountRecordsLimit) ? fileLimit : null);
		if (val == null)
		{
			return;
		}
		ulong countRecords = val.CountRecords;
		if (ulCountRecords != countRecords)
		{
			IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToModify = DatabaseFileAlarmStorageObjectToModify;
			if (databaseFileAlarmStorageObjectToModify == null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.CountRecordsChanged(countRecords);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeCountRecordsAction(countRecords, ulCountRecords, this, _databaseFileAlarmStorageObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void StorageSizeChanged(ulong ulSize)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)DatabaseFileAlarmStorageObjectToRead).FileLimit;
		IStorageSizeLimit val = (IStorageSizeLimit)(object)((fileLimit is IStorageSizeLimit) ? fileLimit : null);
		if (val == null)
		{
			return;
		}
		ulong size = val.Size;
		if (ulSize != size)
		{
			IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToModify = DatabaseFileAlarmStorageObjectToModify;
			if (databaseFileAlarmStorageObjectToModify == null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeChanged(size);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeStorageSizeAction(size, ulSize, this, _databaseFileAlarmStorageObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void StorageSizeUnitChanged(StorageSizeUnit unit)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		if (!CanApplyChange)
		{
			return;
		}
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)DatabaseFileAlarmStorageObjectToRead).FileLimit;
		IStorageSizeLimit val = (IStorageSizeLimit)(object)((fileLimit is IStorageSizeLimit) ? fileLimit : null);
		if (val == null)
		{
			return;
		}
		StorageSizeUnit unit2 = val.Unit;
		if (unit != unit2)
		{
			IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToModify = DatabaseFileAlarmStorageObjectToModify;
			if (databaseFileAlarmStorageObjectToModify == null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeUnitChanged(unit2);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeStorageSizeUnitAction(unit2, unit, this, _databaseFileAlarmStorageObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public override void PresentationLayerDisposed()
	{
		base.PresentationLayerDisposed();
		UnregisterEventHandler();
	}

	protected override void LoadObjectForEditing()
	{
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Expected I8, but got Unknown
		//IL_0096: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00be: Invalid comparison between Unknown and I4
		//IL_00c0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c3: Invalid comparison between Unknown and I4
		//IL_010d: Unknown result type (might be due to invalid IL or missing references)
		IDatabaseFileAlarmStorageObject databaseFileAlarmStorageObjectToRead = DatabaseFileAlarmStorageObjectToRead;
		string subDirectory = ((IDatabaseFileRuntimeStorage)databaseFileAlarmStorageObjectToRead).SubDirectory;
		if (subDirectory != null)
		{
			_databaseFileAlarmStorageObjectEditorModelListener.SubDirectoryChanged(subDirectory);
		}
		Array values = Enum.GetValues(typeof(StorageSizeUnit));
		StorageSizeUnit[] array = (StorageSizeUnit[])(object)new StorageSizeUnit[values.Length];
		int num = 0;
		foreach (StorageSizeUnit item in values)
		{
			array[num] = (StorageSizeUnit)(long)item;
			num++;
		}
		_databaseFileAlarmStorageObjectEditorModelListener.SetStorageSizeUnits(array);
		IFileLimit fileLimit = ((IDatabaseFileRuntimeStorage)databaseFileAlarmStorageObjectToRead).FileLimit;
		_databaseFileAlarmStorageObjectEditorModelListener.LimitChanged(fileLimit.Type);
		ChangeLimitAction.EnableComponents(fileLimit.Type, _databaseFileAlarmStorageObjectEditorModelListener);
		FileLimit type = fileLimit.Type;
		if ((int)type != 1)
		{
			if ((int)type == 2)
			{
				IStorageSizeLimit val2 = (IStorageSizeLimit)(object)((fileLimit is IStorageSizeLimit) ? fileLimit : null);
				if (val2 != null)
				{
					_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeChanged(val2.Size);
					_databaseFileAlarmStorageObjectEditorModelListener.StorageSizeUnitChanged(val2.Unit);
				}
			}
		}
		else
		{
			ICountRecordsLimit val3 = (ICountRecordsLimit)(object)((fileLimit is ICountRecordsLimit) ? fileLimit : null);
			if (val3 != null)
			{
				_databaseFileAlarmStorageObjectEditorModelListener.CountRecordsChanged(val3.CountRecords);
			}
		}
	}

	private void OnActionUndoneOrRedone(object sender, UndoEventArgs e)
	{
		if (e.Result is EditorPosition)
		{
			EditorPosition focus = (EditorPosition)e.Result;
			_databaseFileAlarmStorageObjectEditorModelListener.SetFocus(focus);
		}
	}
}
