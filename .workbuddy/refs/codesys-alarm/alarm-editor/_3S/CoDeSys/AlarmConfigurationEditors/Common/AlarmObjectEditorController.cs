#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Messages;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal abstract class AlarmObjectEditorController : IEditor, IAlarmObjectEditorViewListener
{
	protected IMetaObject _metaObject;

	protected int _nProjectHandle;

	protected Guid _objectGuid;

	protected bool _bDuringSave;

	protected bool _bDuringReload;

	protected Guid _applObjectGuid;

	protected IUndoManager _undoMgr;

	private IAlarmObjectEditorModelListener _alarmObjectEditorModelListener;

	private bool _bEventHandlerRegistered;

	public string Description => ((IObjectManager)APEnvironment.ObjectMgr).GetFullName(_nProjectHandle, _objectGuid);

	public string Caption => ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(_nProjectHandle, _objectGuid).Name;

	public int ProjectHandle => _nProjectHandle;

	public Guid ObjectGuid => _objectGuid;

	internal AlarmObjectEditorController(IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Expected O, but got Unknown
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		_undoMgr = APEnvironment.CreateUndoMgr();
		_alarmObjectEditorModelListener = alarmObjectEditorModelListener;
		APEnvironment.OnlineMgr.AfterApplicationLogin += new AfterApplicationLoginEventHandler(OnlineMgr_AfterApplicationLogin);
		APEnvironment.OnlineMgr.AfterApplicationLogout += new AfterApplicationLogoutEventHandler(OnlineMgr_AfterApplicationLogout);
		_bEventHandlerRegistered = true;
	}

	~AlarmObjectEditorController()
	{
		UnregisterEventHandler();
	}

	private void UnregisterEventHandler()
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Expected O, but got Unknown
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Expected O, but got Unknown
		if (_bEventHandlerRegistered)
		{
			APEnvironment.OnlineMgr.AfterApplicationLogin -= new AfterApplicationLoginEventHandler(OnlineMgr_AfterApplicationLogin);
			APEnvironment.OnlineMgr.AfterApplicationLogout -= new AfterApplicationLogoutEventHandler(OnlineMgr_AfterApplicationLogout);
			_bEventHandlerRegistered = false;
		}
	}

	private void OnlineMgr_AfterApplicationLogin(object sender, OnlineEventArgs e)
	{
		if (_applObjectGuid.Equals(e.GuidObject))
		{
			_alarmObjectEditorModelListener.SetEnabled(bEnabled: false);
		}
	}

	private void OnlineMgr_AfterApplicationLogout(object sender, OnlineEventArgs e)
	{
		if (_applObjectGuid.Equals(e.GuidObject))
		{
			_alarmObjectEditorModelListener.SetEnabled(bEnabled: true);
		}
	}

	public override bool Equals(object obj)
	{
		AlarmObjectEditorController alarmObjectEditorController = obj as AlarmObjectEditorController;
		bool result = false;
		if (alarmObjectEditorController != null)
		{
			result = _nProjectHandle == alarmObjectEditorController._nProjectHandle && _objectGuid == alarmObjectEditorController._objectGuid;
		}
		return result;
	}

	public override int GetHashCode()
	{
		return _nProjectHandle.GetHashCode() ^ _objectGuid.GetHashCode();
	}

	public virtual bool CanExecuteStandardCommand(Guid commandGuid)
	{
		if (Guids.EDIT_UNDO == commandGuid)
		{
			return _undoMgr.CanUndo;
		}
		if (Guids.EDIT_REDO == commandGuid)
		{
			return _undoMgr.CanRedo;
		}
		return false;
	}

	public virtual void ExecuteStandardCommand(Guid commandGuid)
	{
		if (Guids.EDIT_UNDO == commandGuid)
		{
			if (GetObjectToModify() != null)
			{
				_undoMgr.Undo();
			}
		}
		else if (Guids.EDIT_REDO == commandGuid && GetObjectToModify() != null)
		{
			_undoMgr.Redo();
		}
	}

	public virtual void PresentationLayerDisposed()
	{
		UnregisterEventHandler();
	}

	public virtual void FocusGot(string stControl, int iCaretPosition)
	{
	}

	public virtual void FocusGot(EmbeddedSubelement eWhichTable, int iRow, int iColumn, int iCaretPosition)
	{
	}

	public virtual void SetObject(int nProjectHandle, Guid objectGuid)
	{
		_metaObject = null;
		_nProjectHandle = nProjectHandle;
		_objectGuid = objectGuid;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(nProjectHandle, objectGuid, typeof(IApplicationObject));
		if (val != null)
		{
			_applObjectGuid = val.ObjectGuid;
		}
	}

	public void Reload()
	{
		if (_bDuringSave)
		{
			return;
		}
		try
		{
			_bDuringReload = true;
			if (_metaObject != null)
			{
				Debug.Assert(!_metaObject.IsToModify);
				_metaObject = null;
			}
			else
			{
				GetObjectToRead();
			}
			LoadObjectForEditing();
		}
		finally
		{
			_bDuringReload = false;
		}
	}

	public void Save(bool bCommit)
	{
		try
		{
			_bDuringSave = true;
			if (_metaObject != null && _metaObject.IsToModify)
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(_metaObject, bCommit, (object)this);
				_metaObject = null;
			}
		}
		finally
		{
			_bDuringSave = false;
		}
	}

	public IMetaObject GetObjectToRead()
	{
		if (_metaObject == null)
		{
			_metaObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nProjectHandle, _objectGuid);
		}
		return _metaObject;
	}

	public IMetaObject GetObjectToModify()
	{
		try
		{
			if (_metaObject != null && _metaObject.IsToModify)
			{
				return _metaObject;
			}
			_metaObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_nProjectHandle, _objectGuid);
			return _metaObject;
		}
		catch
		{
			return null;
		}
	}

	protected abstract void LoadObjectForEditing();

	public void ExecuteUndoableAction(IUndoableAction undoableAction)
	{
		if (undoableAction != null)
		{
			try
			{
				_undoMgr.BeginCompoundAction(string.Empty);
				undoableAction.Redo();
				_undoMgr.AddAction(undoableAction);
			}
			finally
			{
				_undoMgr.EndCompoundAction();
			}
		}
	}

	protected void AddErrorMessage(string stErrMsg, EditorPosition position)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		AlarmManagementMessageCategory.AddErrorMessage(stErrMsg, _nProjectHandle, _objectGuid, position);
	}

	protected void CopyToClipboard(IClipboardData clipboardData)
	{
		IArchiveWriter val = APEnvironment.CreateBinaryArchiveWriter();
		if (val != null)
		{
			MemoryStream memoryStream = new MemoryStream();
			val.Initialize((Stream)memoryStream, Encoding.Unicode);
			val.Save((IArchivable)clipboardData);
			memoryStream.Close();
			byte[] buffer = memoryStream.GetBuffer();
			Clipboard.SetDataObject(new DataObject(clipboardData.Format, buffer), copy: true);
		}
	}

	protected bool IsClipboardDataOfFormat(string stFormat)
	{
		IDataObject dataObject = Clipboard.GetDataObject();
		if (dataObject != null)
		{
			return dataObject.GetData(stFormat) is byte[];
		}
		return false;
	}

	protected IClipboardData GetFromClipboard(string stFormat)
	{
		IClipboardData result = null;
		IDataObject dataObject = Clipboard.GetDataObject();
		byte[] array = null;
		if (dataObject != null)
		{
			array = dataObject.GetData(stFormat) as byte[];
		}
		if (array != null)
		{
			MemoryStream memoryStream = new MemoryStream(array);
			IArchiveReader val = APEnvironment.CreateBinaryArchiveReader();
			if (val != null)
			{
				val.Initialize((Stream)memoryStream);
				result = val.Load() as IClipboardData;
			}
		}
		return result;
	}

	protected List<IObject> FilterMyApplicationOrPoolObjects(List<IObject> allObjects)
	{
		List<IObject> list = new List<IObject>();
		foreach (IObject allObject in allObjects)
		{
			bool flag = false;
			bool flag2 = false;
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(allObject.MetaObject.ProjectHandle, allObject.MetaObject.ObjectGuid);
			while (!Guid.Empty.Equals(metaObjectStub.ParentObjectGuid))
			{
				if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					if (_applObjectGuid.Equals(metaObjectStub.ObjectGuid))
					{
						flag = true;
					}
					else
					{
						flag2 = true;
					}
				}
				metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(metaObjectStub.ProjectHandle, metaObjectStub.ParentObjectGuid);
			}
			bool flag3 = false;
			if (!flag && !flag2)
			{
				flag3 = true;
			}
			else if (flag && !flag2)
			{
				flag3 = true;
			}
			if (flag3)
			{
				list.Add(allObject);
			}
		}
		return list;
	}
}
