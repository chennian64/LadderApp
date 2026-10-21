#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

internal sealed class AlarmGroupObjectEditorController : AlarmObjectEditorController, IAlarmGroupObjectEditorViewListener, IAlarmObjectEditorViewListener, IEditor, IAlarmGroupObjectModel
{
	private class DefaultTextListAdapterComparer : IComparer<DefaultTextListAdapter>
	{
		public int Compare(DefaultTextListAdapter x, DefaultTextListAdapter y)
		{
			return x.Name.CompareTo(y.Name);
		}
	}

	private IAlarmGroupObjectEditorModelListener _alarmGroupObjectEditorModelListener;

	private AlarmTreeTableModel _alarmTreeTableModel;

	private int[] _selectedAlarms;

	private IObservationType[] _possibleObservationTypes;

	private IAlarmClassObject[] _alarmClasses;

	private IAlarmStorageObject[] _alarmStorageObjects;

	private ITextListAdapter _textListAdapter;

	private LocalUniqueIdGenerator _alarmIDGenerator = new LocalUniqueIdGenerator();

	private bool _bEventHandlerRegistered;

	private IProjectStructure _projectStructure;

	private int _iCountLatchVariables = 2;

	private int _iCountMessageIDs = 1;

	private bool CanApplyChange
	{
		get
		{
			if (!_bDuringReload)
			{
				if (AlarmGroupObjectToRead == null)
				{
					return false;
				}
				return true;
			}
			return false;
		}
	}

	private AlarmTreeTableNode[] SelectedNodes
	{
		get
		{
			AlarmTreeTableNode[] result = null;
			if (_selectedAlarms != null && _selectedAlarms.Length != 0)
			{
				List<AlarmTreeTableNode> list = new List<AlarmTreeTableNode>();
				for (int i = 0; i < _selectedAlarms.Length; i++)
				{
					AlarmTreeTableNode alarmTreeTableNode = (AlarmTreeTableNode)_alarmTreeTableModel.Sentinel.GetChild(_selectedAlarms[i]);
					if (!alarmTreeTableNode.IsEmpty)
					{
						list.Add(alarmTreeTableNode);
					}
				}
				if (0 < list.Count)
				{
					result = list.ToArray();
				}
			}
			return result;
		}
	}

	private IObservationType SelectedObservationType
	{
		get
		{
			AlarmTreeTableNode[] selectedNodes = SelectedNodes;
			IObservationType result = null;
			if (selectedNodes != null && 1 == selectedNodes.Length)
			{
				result = selectedNodes[0].Alarm.ObservationType;
			}
			return result;
		}
	}

	public IAlarmStorageObject[] AlarmStorageObjects => _alarmStorageObjects;

	public IAlarmGroupObject AlarmGroupObjectToRead
	{
		get
		{
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Expected O, but got Unknown
			IMetaObject objectToRead = GetObjectToRead();
			Debug.Assert(objectToRead != null);
			return (IAlarmGroupObject)objectToRead.Object;
		}
	}

	public IAlarmGroupObject AlarmGroupObjectToModify
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0018: Expected O, but got Unknown
			IAlarmGroupObject result = null;
			try
			{
				IMetaObject objectToModify = GetObjectToModify();
				if (objectToModify != null)
				{
					result = (IAlarmGroupObject)objectToModify.Object;
				}
			}
			catch
			{
			}
			return result;
		}
	}

	public AlarmTreeTableModel AlarmTreeTableModel => _alarmTreeTableModel;

	public ITextListAdapter TextListAdapter
	{
		get
		{
			return _textListAdapter;
		}
		set
		{
			_textListAdapter = value;
		}
	}

	public IUniqueIdGenerator AlarmIDGenerator => (IUniqueIdGenerator)(object)_alarmIDGenerator;

	public long[] AlreadyUsedAlarmIDs
	{
		get
		{
			long[] result = null;
			IAlarm[] alarms = AlarmGroupObjectToRead.Alarms;
			if (alarms != null)
			{
				List<long> list = new List<long>();
				for (int i = 0; i < alarms.Length; i++)
				{
					long result2 = 0L;
					if (long.TryParse(alarms[i].ID, out result2))
					{
						list.Add(result2);
					}
				}
				result = list.ToArray();
			}
			return result;
		}
	}

	public IAlarmClassObject[] AlarmClasses => _alarmClasses;

	public int CountLatchVariables
	{
		get
		{
			return _iCountLatchVariables;
		}
		set
		{
			_iCountLatchVariables = value;
		}
	}

	public int CountMessages
	{
		get
		{
			return _iCountMessageIDs;
		}
		set
		{
			_iCountMessageIDs = value;
		}
	}

	internal ITextListObject TextListObjectToModify
	{
		get
		{
			//IL_004e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0054: Expected O, but got Unknown
			if (_textListAdapter != null && _textListAdapter.TextListObject != null)
			{
				try
				{
					IMetaObject val = ((IObject)_textListAdapter.TextListObject).MetaObject;
					if (val != null)
					{
						if (!val.IsToModify)
						{
							val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(val.ProjectHandle, val.ObjectGuid);
						}
						return (ITextListObject)val.Object;
					}
					return null;
				}
				catch
				{
				}
			}
			return null;
		}
	}

	internal AlarmGroupObjectEditorController(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectEditorModelListener)
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Expected O, but got Unknown
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Expected O, but got Unknown
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		//IL_007d: Expected O, but got Unknown
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Expected O, but got Unknown
		_alarmGroupObjectEditorModelListener = alarmGroupObjectEditorModelListener;
		_undoMgr.ActionRedone += new UndoEventHandler(OnActionUndoneOrRedone);
		_undoMgr.ActionUndone += new UndoEventHandler(OnActionUndoneOrRedone);
		IObservationTypeFactory val = APEnvironment.CreateObservationTypeFactory();
		_possibleObservationTypes = val.SupportedInstances;
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
		APEnvironment.TextListObjectChangeNotifier.TextListRowChanged += new TextListRowEventHandler(OnTextListRowChanged);
		_bEventHandlerRegistered = true;
	}

	~AlarmGroupObjectEditorController()
	{
		UnregisterEventHandler();
	}

	private void UnregisterEventHandler()
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Expected O, but got Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected O, but got Unknown
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Expected O, but got Unknown
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Expected O, but got Unknown
		if (_bEventHandlerRegistered)
		{
			_undoMgr.ActionRedone -= new UndoEventHandler(OnActionUndoneOrRedone);
			_undoMgr.ActionUndone -= new UndoEventHandler(OnActionUndoneOrRedone);
			DetachFromModel();
			((IObjectManager)APEnvironment.ObjectMgr).ObjectModified -= new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
			APEnvironment.TextListObjectChangeNotifier.TextListRowChanged -= new TextListRowEventHandler(OnTextListRowChanged);
			_bEventHandlerRegistered = false;
		}
		if (_projectStructure != null)
		{
			_projectStructure.Changed -= ProjectStructure_OnProjectChanged;
			_projectStructure = null;
		}
	}

	private void OnObjectMgr_ObjectAdded(int iProjectHandle, Guid objectGuid)
	{
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Expected O, but got Unknown
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(iProjectHandle, objectGuid);
		if (typeof(IAlarmClassObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			ReloadAlarmClasses();
		}
		else if (typeof(IAlarmStorageObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			LoadStorageObjects();
		}
		else if (typeof(ITextListObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			if (!_textListAdapter.Available && _textListAdapter.TechnicalName.Equals(metaObjectStub.Name))
			{
				ITextListObject textList = (ITextListObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid).Object;
				_textListAdapter = new DefaultTextListAdapter(textList);
				_alarmGroupObjectEditorModelListener.SetTextListName(_textListAdapter);
				_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
			}
			LoadTextlists();
		}
	}

	private void OnObjectMgr_ObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		OnObjectMgr_ObjectModified(e.ProjectHandle, e.ObjectGuid);
	}

	private void OnObjectMgr_ObjectModified(int nProjectHandle, Guid objectGuid)
	{
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_008c: Expected O, but got Unknown
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objectGuid);
		if (typeof(IAlarmClassObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			ReloadAlarmClasses();
		}
		else if (typeof(ITextListObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			try
			{
				ITextListObject textList = AlarmGroupObjectToRead.TextList;
				Guid objectGuid2 = ((IObject)textList).MetaObject.ObjectGuid;
				if (((IObject)textList).MetaObject.ProjectHandle == nProjectHandle && objectGuid2.Equals(objectGuid))
				{
					textList = (ITextListObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(nProjectHandle, objectGuid).Object;
					_textListAdapter = new DefaultTextListAdapter(textList);
					_alarmGroupObjectEditorModelListener.SetTextListName(_textListAdapter);
					_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
				}
			}
			catch (TextListNotFoundException)
			{
			}
			LoadTextlists();
		}
		else if (typeof(IAlarmStorageObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			LoadStorageObjects();
		}
	}

	private void OnObjectMgr_ObjectRemoved(Type objectType, int iProjectHandle, Guid objectGuid, string objectName)
	{
		//IL_0075: Expected O, but got Unknown
		if (typeof(IAlarmClassObject).IsAssignableFrom(objectType))
		{
			ReloadAlarmClasses();
		}
		else if (typeof(ITextListObject).IsAssignableFrom(objectType))
		{
			bool flag = false;
			try
			{
				ITextListObject textList = AlarmGroupObjectToRead.TextList;
				if (textList != null && ((IObject)textList).MetaObject.ProjectHandle == iProjectHandle && ((IObject)textList).MetaObject.ObjectGuid.Equals(objectGuid))
				{
					_textListAdapter = new NonExistingTextListAdapter(objectName);
					flag = true;
				}
			}
			catch (TextListNotFoundException val)
			{
				TextListNotFoundException val2 = val;
				flag = true;
				_textListAdapter = new NonExistingTextListAdapter(val2.TextListName);
			}
			if (flag)
			{
				_alarmGroupObjectEditorModelListener.SetTextListName(_textListAdapter);
				_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
			}
			LoadTextlists();
		}
		else if (typeof(IAlarmStorageObject).IsAssignableFrom(objectType))
		{
			LoadStorageObjects();
			IAlarmGroupObject alarmGroupObjectToRead = AlarmGroupObjectToRead;
			IAlarmStorageObject val3 = null;
			try
			{
				val3 = alarmGroupObjectToRead.GetAlarmStorage(_nProjectHandle);
			}
			catch (AlarmStorageNotFoundException)
			{
			}
			if (val3 != null && ((IObject)val3).MetaObject.ProjectHandle == iProjectHandle && ((IObject)val3).MetaObject.ObjectGuid.Equals(objectGuid))
			{
				StorageObjectChanged(null);
			}
		}
	}

	private void ProjectStructure_OnProjectChanged(object sender, PSChangedEventArgs e)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Expected I4, but got Unknown
		for (int i = 0; i < e.Changes.Length; i++)
		{
			IPSNode affectedNode = e.Changes[i].AffectedNode;
			PSChangeAction action = e.Changes[i].Action;
			switch ((int)action)
			{
			case 0:
				OnObjectMgr_ObjectAdded(affectedNode.ProjectHandle, affectedNode.ObjectGuid);
				break;
			case 1:
				OnObjectMgr_ObjectRemoved(affectedNode.ObjectType, affectedNode.ProjectHandle, affectedNode.ObjectGuid, affectedNode.GetName(false));
				break;
			case 4:
				OnObjectMgr_ObjectModified(affectedNode.ProjectHandle, affectedNode.ObjectGuid);
				break;
			}
		}
	}

	private void LoadStorageObjects()
	{
		//IL_0036: Expected O, but got Unknown
		IAlarmStorageObject[] storageObjects = DetermineStorageObjects();
		_alarmGroupObjectEditorModelListener.SetStorageObjects(storageObjects);
		IAlarmStorageObject val = null;
		try
		{
			val = AlarmGroupObjectToRead.GetAlarmStorage(_nProjectHandle);
			_alarmGroupObjectEditorModelListener.StorageObjectChanged(val);
		}
		catch (AlarmStorageNotFoundException val2)
		{
			AlarmStorageNotFoundException asnfex = val2;
			HandleAlarmStorageNotFoundException(asnfex);
		}
	}

	private void LoadTextlists()
	{
		ITextListObject[] array = DetermineTextlists();
		if (array != null)
		{
			List<DefaultTextListAdapter> list = new List<DefaultTextListAdapter>();
			for (int i = 0; i < array.Length; i++)
			{
				list.Add(new DefaultTextListAdapter(array[i]));
			}
			list.Sort(new DefaultTextListAdapterComparer());
			DefaultTextListAdapter[] textListNames = list.ToArray();
			_alarmGroupObjectEditorModelListener.SetTextListNames(textListNames);
		}
		_alarmGroupObjectEditorModelListener.SetTextListName(_textListAdapter);
	}

	private void ReloadAlarmClasses()
	{
		_alarmClasses = DetermineAlarmClasses();
		if (_alarmTreeTableModel != null)
		{
			_alarmTreeTableModel.SetAlarmClasses(_alarmClasses);
			_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
		}
	}

	private void OnTextListRowChanged(object sender, TextListRowChangedEventArgs e)
	{
		//IL_00f6: Expected O, but got Unknown
		//IL_00de: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e4: Expected O, but got Unknown
		if (e.ColumnIndex != 0 && 1 != e.ColumnIndex)
		{
			return;
		}
		bool flag = false;
		try
		{
			ITextListObject textList = AlarmGroupObjectToRead.TextList;
			Guid objectGuid = ((IObject)textList).MetaObject.ObjectGuid;
			int projectHandle = ((IObject)textList).MetaObject.ProjectHandle;
			if (projectHandle == e.ProjectHandle && objectGuid.Equals(e.ObjectGuid))
			{
				IEditorView[] editorViews = APEnvironment.Engine.Frame.GetEditorViews();
				if (editorViews != null)
				{
					bool flag2 = false;
					int num = 0;
					while (!flag2 && num < editorViews.Length)
					{
						if (editorViews[num].Editor.ObjectGuid.Equals(objectGuid) && editorViews[num].Editor.ProjectHandle == projectHandle)
						{
							flag2 = true;
						}
						else
						{
							num++;
						}
					}
					if (flag2)
					{
						editorViews[num].Editor.Save(true);
					}
				}
				textList = (ITextListObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(projectHandle, objectGuid).Object;
				_textListAdapter = new DefaultTextListAdapter(textList);
				flag = true;
			}
		}
		catch (TextListNotFoundException val)
		{
			TextListNotFoundException val2 = val;
			_textListAdapter = new NonExistingTextListAdapter(val2.TextListName);
			string stErrMsg = string.Format(Strings.TextListNotFound_Error, val2.TextListName);
			AddErrorMessage(stErrMsg, (EditorPosition)127);
		}
		if (flag)
		{
			_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
		}
	}

	private IAlarmClassObject[] DetermineAlarmClasses()
	{
		//IL_005c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0066: Expected O, but got Unknown
		IAlarmClassObject[] result = null;
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_nProjectHandle, typeof(IAlarmClassObject));
		allObjects = FilterMyApplicationOrPoolObjects(allObjects);
		if (allObjects.Count == 0)
		{
			AddErrorMessage(Strings.NoAlarmClasses_Error, (EditorPosition)0);
		}
		else
		{
			List<IAlarmClassObject> list = new List<IAlarmClassObject>();
			for (int i = 0; i < allObjects.Count; i++)
			{
				if (!(allObjects[i] is IAlarmClassTemplateObject))
				{
					list.Add((IAlarmClassObject)allObjects[i]);
				}
			}
			result = list.ToArray();
		}
		return result;
	}

	private IAlarmStorageObject[] DetermineStorageObjects()
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Expected O, but got Unknown
		_alarmStorageObjects = null;
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_nProjectHandle, typeof(IAlarmStorageObject));
		allObjects = FilterMyApplicationOrPoolObjects(allObjects);
		if (allObjects.Count != 0)
		{
			_alarmStorageObjects = (IAlarmStorageObject[])(object)new IAlarmStorageObject[allObjects.Count];
			for (int i = 0; i < allObjects.Count; i++)
			{
				_alarmStorageObjects[i] = (IAlarmStorageObject)allObjects[i];
			}
		}
		return _alarmStorageObjects;
	}

	private ITextListObject[] DetermineTextlists()
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Expected O, but got Unknown
		ITextListObject[] array = null;
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_nProjectHandle, typeof(ITextListObject));
		allObjects = FilterMyApplicationOrPoolObjects(allObjects);
		if (allObjects.Count != 0)
		{
			array = (ITextListObject[])(object)new ITextListObject[allObjects.Count];
			for (int i = 0; i < allObjects.Count; i++)
			{
				array[i] = (ITextListObject)allObjects[i];
			}
		}
		return array;
	}

	public override bool CanExecuteStandardCommand(Guid commandGuid)
	{
		if (base.CanExecuteStandardCommand(commandGuid))
		{
			return true;
		}
		if (Guids.EDIT_DELETE == commandGuid || Guids.EDIT_COPY == commandGuid || Guids.EDIT_CUT == commandGuid)
		{
			return SelectedNodes != null;
		}
		if (Guids.EDIT_PASTE == commandGuid)
		{
			if (_selectedAlarms != null)
			{
				return _selectedAlarms.Length != 0;
			}
			return false;
		}
		if (Guids.EDIT_SELECT_ALL == commandGuid)
		{
			return true;
		}
		return false;
	}

	public override void ExecuteStandardCommand(Guid commandGuid)
	{
		base.ExecuteStandardCommand(commandGuid);
		if (Guids.EDIT_DELETE == commandGuid)
		{
			Delete();
		}
		else if (Guids.EDIT_COPY == commandGuid)
		{
			CopyToClipboard();
		}
		else if (Guids.EDIT_CUT == commandGuid)
		{
			CopyToClipboard();
			Delete();
		}
		else if (Guids.EDIT_PASTE == commandGuid)
		{
			PasteFromClipboard();
		}
		else if (Guids.EDIT_SELECT_ALL == commandGuid)
		{
			SelectAll();
		}
	}

	public override void SetObject(int nProjectHandle, Guid objectGuid)
	{
		//IL_00a7: Expected O, but got Unknown
		base.SetObject(nProjectHandle, objectGuid);
		_alarmGroupObjectEditorModelListener.InitializeIntellisenseDeactivationAlarmGroup(_nProjectHandle, _applObjectGuid, InputAssistantHelper.DeactivationExpressionInputAssistant, InputAssistantHelper.DeactivationExpressionIntelliSense);
		_alarmGroupObjectEditorModelListener.InitializeIntellisenseDigitalObservation(_nProjectHandle, _applObjectGuid, InputAssistantHelper.DigitalObservationExpressionInputAssistant, InputAssistantHelper.DigitalObservationExpressionIntelliSense);
		_alarmGroupObjectEditorModelListener.InitializeIntellisenseNumericObservation(_nProjectHandle, _applObjectGuid, InputAssistantHelper.NumericLimitExpressionInputAssistant, InputAssistantHelper.NumericLimitExpressionIntelliSense);
		_alarmGroupObjectEditorModelListener.InitializeIntellisenseAnyTypeObservation(_nProjectHandle, _applObjectGuid, InputAssistantHelper.AnyTypeExpressionInputAssistant, InputAssistantHelper.AnyTypeExpressionIntelliSense);
		try
		{
			ITextListObject textList = AlarmGroupObjectToRead.TextList;
			_textListAdapter = new DefaultTextListAdapter(textList);
		}
		catch (TextListNotFoundException val)
		{
			TextListNotFoundException val2 = val;
			_textListAdapter = new NonExistingTextListAdapter(val2.TextListName);
			string stErrMsg = string.Format(Strings.TextListNotFound_Error, val2.TextListName);
			AddErrorMessage(stErrMsg, (EditorPosition)127);
		}
		_alarmGroupObjectEditorModelListener.SetTextListName(_textListAdapter);
		if (_projectStructure == null)
		{
			_projectStructure = APEnvironment.ObjectMgr.GetProjectStructure(nProjectHandle);
		}
		else
		{
			_projectStructure.Changed -= ProjectStructure_OnProjectChanged;
		}
		if (_projectStructure != null)
		{
			_projectStructure.Changed += ProjectStructure_OnProjectChanged;
		}
	}

	public void DeactivationChanged(string stDeactivation)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IAlarmGroupObject alarmGroupObjectToRead = AlarmGroupObjectToRead;
		if (alarmGroupObjectToRead.Deactivation != stDeactivation)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify == null)
			{
				_alarmGroupObjectEditorModelListener.DeactivationChanged(alarmGroupObjectToRead.Deactivation);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeDeactivationAction(alarmGroupObjectToModify.Deactivation, stDeactivation, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void SelectedAlarmsChanged(int[] selection)
	{
		_selectedAlarms = selection;
		IObservationType selectedObservationType = SelectedObservationType;
		if (selectedObservationType == null)
		{
			_alarmGroupObjectEditorModelListener.ActivateDetailView(SubObject.SubObjectUndefined, null);
		}
		else
		{
			ChangeAlarmObservationTypeTreeTableNodeAction.HandleObservationTypeChanged(selectedObservationType, _alarmGroupObjectEditorModelListener);
		}
	}

	public void StorageObjectChanged(IAlarmStorageObject storageObject)
	{
		//IL_0021: Expected O, but got Unknown
		if (!CanApplyChange)
		{
			return;
		}
		IAlarmGroupObject alarmGroupObjectToRead = AlarmGroupObjectToRead;
		IAlarmStorageObject val = null;
		try
		{
			val = alarmGroupObjectToRead.GetAlarmStorage(_nProjectHandle);
		}
		catch (AlarmStorageNotFoundException val2)
		{
			AlarmStorageNotFoundException asnfex = val2;
			HandleAlarmStorageNotFoundException(asnfex);
		}
		if ((val == null && storageObject != null) || (val != null && storageObject == null) || (val != null && storageObject != null && !((object)val).Equals((object)storageObject)))
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify == null)
			{
				_alarmGroupObjectEditorModelListener.StorageObjectChanged(val);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeAlarmStorageAction(val, storageObject, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void TextListChanged(ITextListAdapter textListAdapter)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IAlarmGroupObject alarmGroupObjectToRead = AlarmGroupObjectToRead;
		ITextListObject textListObject = textListAdapter.TextListObject;
		ITextListObject val = null;
		try
		{
			val = alarmGroupObjectToRead.TextList;
		}
		catch (TextListNotFoundException)
		{
		}
		if ((val != null || textListObject == null) && (val == null || textListObject != null) && (val == null || textListObject == null || ((object)val).Equals((object)textListObject)))
		{
			return;
		}
		IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
		if (alarmGroupObjectToModify == null)
		{
			if (val != null)
			{
				DefaultTextListAdapter textListName = new DefaultTextListAdapter(val);
				_alarmGroupObjectEditorModelListener.SetTextListName(textListName);
			}
		}
		else
		{
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeTextListAction(val, textListObject, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void SortingChanged(int iSortColumn)
	{
		_alarmTreeTableModel.SortByColumn(iSortColumn);
	}

	public void ObservedExpressionChanged(ObservationType observationType, string stExpression)
	{
		AlarmTreeTableNode selectedNode = null;
		IExpressionObservation expressionObservation = null;
		DetermineExpressionUndoableParameters(out expressionObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeObservedExpressionAction.CreateAction(expressionObservation, selectedNode, stExpression, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public void CompareOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		AlarmTreeTableNode selectedNode = null;
		IUndoableAction val = null;
		ISingleComparisonObservation singleComparisonObservation = null;
		DetermineSingleComparisonUndoableParameters(out singleComparisonObservation, out selectedNode);
		val = ChangeSingleComparisonAction.CreateAction(singleComparisonObservation, selectedNode, operatorAdapter, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(val);
	}

	public void CompareExpressionChanged(ObservationType observationType, string stExpression)
	{
		AlarmTreeTableNode selectedNode = null;
		IUndoableAction val = null;
		ISingleComparisonObservation singleComparisonObservation = null;
		DetermineSingleComparisonUndoableParameters(out singleComparisonObservation, out selectedNode);
		val = ChangeExpressionToCompareAction.CreateAction(singleComparisonObservation, selectedNode, stExpression, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(val);
	}

	public void HysteresisExpressionChanged(ObservationType observationType, string stExpression)
	{
		AlarmTreeTableNode selectedNode = null;
		IHysteresisSupportingObservation hysteresisSupportingObservation = null;
		DetermineHysteresisUndoableParameters(out hysteresisSupportingObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeHysteresisAction.CreateAction(hysteresisSupportingObservation, selectedNode, stExpression, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public void LowerBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		AlarmTreeTableNode selectedNode = null;
		IAreaObservation areaObservation = null;
		DetermineAreaUndoableParameters(out areaObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeLowerBoundComparisonAction.CreateAction(areaObservation, selectedNode, operatorAdapter, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public void LowerBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		AlarmTreeTableNode selectedNode = null;
		IAreaObservation areaObservation = null;
		DetermineAreaUndoableParameters(out areaObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeLowerBoundExpressionAction.CreateAction(areaObservation, selectedNode, stExpression, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public void UpperBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		AlarmTreeTableNode selectedNode = null;
		IAreaObservation areaObservation = null;
		DetermineAreaUndoableParameters(out areaObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeUpperBoundComparisonAction.CreateAction(areaObservation, selectedNode, operatorAdapter, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public void UpperBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		AlarmTreeTableNode selectedNode = null;
		IAreaObservation areaObservation = null;
		DetermineAreaUndoableParameters(out areaObservation, out selectedNode);
		IUndoableAction undoableAction = ChangeUpperBoundExpressionAction.CreateAction(areaObservation, selectedNode, stExpression, this, _alarmGroupObjectEditorModelListener);
		ExecuteUndoableAction(undoableAction);
	}

	public override void PresentationLayerDisposed()
	{
		base.PresentationLayerDisposed();
		UnregisterEventHandler();
	}

	public void AddLatchVariable()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between I4 and Unknown
		if (2 == (int)APEnvironment.MessageService.Prompt(Strings.AddLatchVariable_Message, (PromptChoice)2, (PromptResult)3, "AddLatchVariable_Message", (object[])null) && CanApplyChange)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify != null)
			{
				IUndoableAction undoableAction = (IUndoableAction)(object)new AddLatchVariableAction(this, _alarmGroupObjectEditorModelListener);
				ExecuteUndoableAction(undoableAction);
			}
		}
	}

	public void RemoveLatchVariable(int iSelectedLatchVarIndex)
	{
		if (CanApplyChange)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify != null && 2 < iSelectedLatchVarIndex)
			{
				IUndoableAction undoableAction = (IUndoableAction)(object)new RemoveLatchVariableAction(this, _alarmGroupObjectEditorModelListener, iSelectedLatchVarIndex);
				ExecuteUndoableAction(undoableAction);
			}
		}
	}

	public void AddMessage()
	{
		if (CanApplyChange)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify != null)
			{
				IUndoableAction undoableAction = (IUndoableAction)(object)new AddMessageAction(this, _alarmGroupObjectEditorModelListener);
				ExecuteUndoableAction(undoableAction);
			}
		}
	}

	public void RemoveMessage(int iSelectedMessageIndex)
	{
		if (CanApplyChange)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			if (alarmGroupObjectToModify != null && 2 <= iSelectedMessageIndex)
			{
				IUndoableAction undoableAction = (IUndoableAction)(object)new RemoveMessageAction(this, _alarmGroupObjectEditorModelListener, iSelectedMessageIndex);
				ExecuteUndoableAction(undoableAction);
			}
		}
	}

	private void DetermineExpressionUndoableParameters(out IExpressionObservation expressionObservation, out AlarmTreeTableNode selectedNode)
	{
		IObservationType selectedObservationType = SelectedObservationType;
		expressionObservation = (IExpressionObservation)(object)((selectedObservationType is IExpressionObservation) ? selectedObservationType : null);
		selectedNode = null;
		if (expressionObservation != null && CanApplyChange)
		{
			AlarmTreeTableNode[] selectedNodes = SelectedNodes;
			selectedNode = selectedNodes[0];
		}
	}

	private void DetermineSingleComparisonUndoableParameters(out ISingleComparisonObservation singleComparisonObservation, out AlarmTreeTableNode selectedNode)
	{
		IObservationType selectedObservationType = SelectedObservationType;
		singleComparisonObservation = (ISingleComparisonObservation)(object)((selectedObservationType is ISingleComparisonObservation) ? selectedObservationType : null);
		selectedNode = null;
		if (singleComparisonObservation != null && CanApplyChange)
		{
			AlarmTreeTableNode[] selectedNodes = SelectedNodes;
			selectedNode = selectedNodes[0];
		}
	}

	private void DetermineHysteresisUndoableParameters(out IHysteresisSupportingObservation hysteresisSupportingObservation, out AlarmTreeTableNode selectedNode)
	{
		IObservationType selectedObservationType = SelectedObservationType;
		hysteresisSupportingObservation = (IHysteresisSupportingObservation)(object)((selectedObservationType is IHysteresisSupportingObservation) ? selectedObservationType : null);
		selectedNode = null;
		if (hysteresisSupportingObservation != null && CanApplyChange)
		{
			AlarmTreeTableNode[] selectedNodes = SelectedNodes;
			selectedNode = selectedNodes[0];
		}
	}

	private void DetermineAreaUndoableParameters(out IAreaObservation areaObservation, out AlarmTreeTableNode selectedNode)
	{
		IObservationType selectedObservationType = SelectedObservationType;
		areaObservation = (IAreaObservation)(object)((selectedObservationType is IAreaObservation) ? selectedObservationType : null);
		selectedNode = null;
		if (areaObservation != null && CanApplyChange)
		{
			AlarmTreeTableNode[] selectedNodes = SelectedNodes;
			selectedNode = selectedNodes[0];
		}
	}

	private void Delete()
	{
		if (GetObjectToModify() != null)
		{
			IUndoableAction undoableAction = (IUndoableAction)(object)new DeleteAlarmTreeTableNodeAction(_selectedAlarms, SelectedNodes, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	private void SelectAll()
	{
		int rowCount = _alarmTreeTableModel.RowCount;
		_selectedAlarms = new int[rowCount];
		for (int i = 0; i < rowCount; i++)
		{
			_selectedAlarms[i] = i;
		}
		_alarmGroupObjectEditorModelListener.SelectAll();
	}

	private bool CanPaste()
	{
		return IsClipboardDataOfFormat("Alarms");
	}

	private void CopyToClipboard()
	{
		AlarmTreeTableNode[] selectedNodes = SelectedNodes;
		if (selectedNodes != null)
		{
			IAlarm[] array = (IAlarm[])(object)new IAlarm[selectedNodes.Length];
			for (int i = 0; i < selectedNodes.Length; i++)
			{
				array[i] = selectedNodes[i].Alarm;
			}
			try
			{
				_alarmGroupObjectEditorModelListener.ShowWaitCursor(bWaitCursor: true);
				AlarmClipboardData clipboardData = new AlarmClipboardData(array);
				CopyToClipboard(clipboardData);
			}
			finally
			{
				_alarmGroupObjectEditorModelListener.ShowWaitCursor(bWaitCursor: false);
			}
		}
	}

	private void PasteFromClipboard()
	{
		try
		{
			_alarmGroupObjectEditorModelListener.ShowWaitCursor(bWaitCursor: true);
			IClipboardData fromClipboard = GetFromClipboard("Alarms");
			if (fromClipboard != null && fromClipboard is AlarmClipboardData { Alarms: not null } alarmClipboardData)
			{
				int iInsertPosition = _alarmTreeTableModel.RowCount - 1;
				bool bExactlyOneRowSelected = false;
				bool bDetermineNewIDs = _alarmTreeTableModel.RowCount > 1;
				AlarmTreeTableNode[] selectedNodes = SelectedNodes;
				if (selectedNodes != null && 1 == selectedNodes.Length)
				{
					bExactlyOneRowSelected = true;
					iInsertPosition = SelectedNodes[0].GetIndex(SelectedNodes[0]);
				}
				IUndoableAction undoableAction = (IUndoableAction)(object)new InsertAlarmTreeTableNodeAction(alarmClipboardData.Alarms, iInsertPosition, bExactlyOneRowSelected, bDetermineNewIDs, this, _alarmGroupObjectEditorModelListener);
				ExecuteUndoableAction(undoableAction);
			}
		}
		finally
		{
			_alarmGroupObjectEditorModelListener.ShowWaitCursor(bWaitCursor: false);
		}
	}

	private bool IsEditableObjectNotAvailable(char c)
	{
		return AlarmGroupObjectToModify == null;
	}

	protected override void LoadObjectForEditing()
	{
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Expected O, but got Unknown
		_alarmClasses = DetermineAlarmClasses();
		LoadStorageObjects();
		LoadTextlists();
		IImagePoolSearcher obj = APEnvironment.CreateImagePoolSearcher();
		obj.Initialize(_nProjectHandle, _applObjectGuid, true);
		AlarmTreeTableModel.ImagePoolSearcher = obj;
		IAlarmGroupObject alarmGroupObjectToRead = AlarmGroupObjectToRead;
		_alarmGroupObjectEditorModelListener.DeactivationChanged(alarmGroupObjectToRead.Deactivation);
		IAlarm[] alarms = alarmGroupObjectToRead.Alarms;
		CreateAlarmsTableModel(alarms);
		_alarmGroupObjectEditorModelListener.SetUserInputCallback(new UserInputCallback(IsEditableObjectNotAvailable));
	}

	internal void CreateAlarmsTableModel(IAlarm[] alarms)
	{
		if (alarms != null && alarms.Length != 0)
		{
			IAlarmColumnLookup2 alarmColumnLookup = Utils.GetAlarmColumnLookup(alarms[0]);
			_iCountLatchVariables = alarmColumnLookup.CountLatchVariables;
			_iCountMessageIDs = alarmColumnLookup.CountMessageColumns;
		}
		_alarmTreeTableModel = new AlarmTreeTableModel(_possibleObservationTypes, _alarmClasses, alarms, this, _alarmGroupObjectEditorModelListener, _nProjectHandle, _applObjectGuid, _metaObject.ObjectGuid, InputAssistantHelper.DeactivationExpressionInputAssistant, InputAssistantHelper.DeactivationExpressionIntelliSense, InputAssistantHelper.LatchVariableInputAssistant, InputAssistantHelper.LatchVariableIntelliSense);
		SortingChanged(0);
		_alarmGroupObjectEditorModelListener.SetTableModel(_alarmTreeTableModel);
		AttachToModel();
		_alarmIDGenerator.Reset();
		if (alarms == null)
		{
			return;
		}
		for (int i = 0; i < alarms.Length; i++)
		{
			long result = 0L;
			if (long.TryParse(alarms[i].ID, out result))
			{
				_alarmIDGenerator.Use(result);
			}
		}
	}

	private void OnActionUndoneOrRedone(object sender, UndoEventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (e.Result is EditorPosition)
		{
			EditorPosition focus = (EditorPosition)e.Result;
			_alarmGroupObjectEditorModelListener.SetFocus(focus);
		}
	}

	private void AttachToModel()
	{
		_alarmTreeTableModel.AlarmAdded += OnAlarmAdded;
		_alarmTreeTableModel.AlarmChanged += OnAlarmChanged;
	}

	private void DetachFromModel()
	{
		if (_alarmTreeTableModel != null)
		{
			_alarmTreeTableModel.AlarmAdded -= OnAlarmAdded;
			_alarmTreeTableModel.AlarmChanged -= OnAlarmChanged;
		}
	}

	private void OnAlarmAdded(AlarmTreeTableNode node, int iRow, int iCol, object value)
	{
		if (AlarmGroupObjectToModify != null)
		{
			IUndoableAction undoableAction = (IUndoableAction)(object)new AddAlarmTreeTableNodeAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
			if (1 == iCol && node.Alarm != null)
			{
				ChangeAlarmObservationTypeTreeTableNodeAction.HandleObservationTypeChanged(node.Alarm.ObservationType, _alarmGroupObjectEditorModelListener);
			}
		}
	}

	private void OnAlarmChanged(AlarmTreeTableNode node, int iRow, int iCol, object value)
	{
		IUndoableAction val = null;
		switch (iCol)
		{
		case 0:
			val = ChangeAlarmIDTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		case 1:
			val = ChangeAlarmObservationTypeTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		case 2:
			val = ChangeAlarmDetailTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		case 4:
			val = ChangeAlarmClassTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		case 5:
			val = ChangeAlarmMessageTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		case 3:
			val = ChangeAlarmDeactivationTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			break;
		default:
		{
			IAlarmColumnLookup2 alarmColumnLookup = Utils.GetAlarmColumnLookup(node.Alarm);
			int columnIndex = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)7);
			int columnIndex2 = ((IAlarmColumnLookup)alarmColumnLookup).GetColumnIndex((AlarmProperty)10);
			int num = -1;
			int iWhichMessage = -1;
			if (iCol == columnIndex)
			{
				val = ChangeAlarmMinPendingTimeTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			}
			else if (alarmColumnLookup.IsLatchVariable(iCol, ref num))
			{
				val = ChangeAlarmLatchVariableTreeTableNodeAction.CreateAction(node, iCol, value, (byte)num, this, _alarmGroupObjectEditorModelListener);
			}
			else if (iCol == columnIndex2)
			{
				val = ChangeHigherPrioAlarmTreeTableNodeAction.CreateAction(node, iCol, value, this, _alarmGroupObjectEditorModelListener);
			}
			else if (alarmColumnLookup.IsMessageColumn(iCol, ref iWhichMessage))
			{
				val = ChangeAlarmAdditionalMessageTreeTableNodeAction.CreateAction(node, iCol, iWhichMessage, value, this, _alarmGroupObjectEditorModelListener);
			}
			break;
		}
		}
		if (val != null)
		{
			ExecuteUndoableAction(val);
		}
	}

	private void HandleAlarmStorageNotFoundException(AlarmStorageNotFoundException asnfex)
	{
		string stErrMsg = string.Format(Strings.AlarmStorageNotFound_Error, asnfex.AlarmStorageName);
		AddErrorMessage(stErrMsg, (EditorPosition)126);
		_alarmGroupObjectEditorModelListener.StorageObjectNotFound(stErrMsg);
	}

	public override void FocusGot(string stControl, int iCaretPosition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		//IL_01dc: Unknown result type (might be due to invalid IL or missing references)
		//IL_01dd: Invalid comparison between I8 and Unknown
		//IL_008c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0206: Unknown result type (might be due to invalid IL or missing references)
		//IL_020b: Unknown result type (might be due to invalid IL or missing references)
		//IL_020d: Unknown result type (might be due to invalid IL or missing references)
		//IL_020e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0210: Unknown result type (might be due to invalid IL or missing references)
		//IL_0213: Expected I8, but got Unknown
		//IL_01df: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e2: Expected I8, but got Unknown
		//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_0118: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d6: Unknown result type (might be due to invalid IL or missing references)
		//IL_016d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_01bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_0173: Unknown result type (might be due to invalid IL or missing references)
		//IL_012a: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_0179: Unknown result type (might be due to invalid IL or missing references)
		//IL_01cb: Unknown result type (might be due to invalid IL or missing references)
		//IL_017f: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d1: Unknown result type (might be due to invalid IL or missing references)
		EditorPosition val = (EditorPosition)0;
		IObservationType selectedObservationType = SelectedObservationType;
		IChangeObservation val2 = (IChangeObservation)(object)((selectedObservationType is IChangeObservation) ? selectedObservationType : null);
		IDigitalObservation val3 = (IDigitalObservation)(object)((selectedObservationType is IDigitalObservation) ? selectedObservationType : null);
		IUpperLimitObservation val4 = (IUpperLimitObservation)(object)((selectedObservationType is IUpperLimitObservation) ? selectedObservationType : null);
		ILowerLimitObservation val5 = (ILowerLimitObservation)(object)((selectedObservationType is ILowerLimitObservation) ? selectedObservationType : null);
		IOutOfAreaObservation val6 = (IOutOfAreaObservation)(object)((selectedObservationType is IOutOfAreaObservation) ? selectedObservationType : null);
		IForbiddenAreaObservation val7 = (IForbiddenAreaObservation)(object)((selectedObservationType is IForbiddenAreaObservation) ? selectedObservationType : null);
		if ("_deactivationControl".Equals(stControl))
		{
			val = (EditorPosition)101;
		}
		else if (val2 != null)
		{
			if ("_tbExpression".Equals(stControl))
			{
				val = (EditorPosition)125;
			}
		}
		else if (val3 != null)
		{
			if (!(stControl == "_tbExpression"))
			{
				if (stControl == "_tbCompareWith")
				{
					val = (EditorPosition)104;
				}
			}
			else
			{
				val = (EditorPosition)102;
			}
		}
		else if (val4 != null)
		{
			switch (stControl)
			{
			case "_tbExpression":
				val = (EditorPosition)105;
				break;
			case "_tbCompareWith":
				val = (EditorPosition)107;
				break;
			case "_tbHysteresis":
				val = (EditorPosition)108;
				break;
			}
		}
		else if (val5 != null)
		{
			switch (stControl)
			{
			case "_tbExpression":
				val = (EditorPosition)109;
				break;
			case "_tbCompareWith":
				val = (EditorPosition)111;
				break;
			case "_tbHysteresis":
				val = (EditorPosition)112;
				break;
			}
		}
		else if (val6 != null)
		{
			switch (stControl)
			{
			case "_tbExpression":
				val = (EditorPosition)113;
				break;
			case "_tbLowerBound":
				val = (EditorPosition)115;
				break;
			case "_tbUpperBound":
				val = (EditorPosition)117;
				break;
			case "_tbHysteresis":
				val = (EditorPosition)118;
				break;
			}
		}
		else if (val7 != null)
		{
			switch (stControl)
			{
			case "_tbExpression":
				val = (EditorPosition)119;
				break;
			case "_tbLowerBound":
				val = (EditorPosition)121;
				break;
			case "_tbUpperBound":
				val = (EditorPosition)123;
				break;
			case "_tbHysteresis":
				val = (EditorPosition)124;
				break;
			}
		}
		if ((int)val != 0)
		{
			long num = 0L;
			if (101 == (long)val)
			{
				num = (long)val;
			}
			else
			{
				IAlarm alarm = SelectedNodes[0].Alarm;
				EditorPosition val8 = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, alarm.ID.GetHashCode(), (byte)2);
				num = val | val8;
			}
			_alarmGroupObjectEditorModelListener.SetSelection(num, 0);
		}
	}

	public override void FocusGot(EmbeddedSubelement eWhichTable, int iRow, int iColumn, int iCaretPosition)
	{
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Invalid comparison between I4 and Unknown
		//IL_02cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_02d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_02dc: Unknown result type (might be due to invalid IL or missing references)
		//IL_02e4: Expected I8, but got Unknown
		IEditorPositionCalculator2 editorPositionCalculator = APEnvironment.EditorPositionCalculator;
		AlarmTreeTableNode[] selectedNodes = SelectedNodes;
		if (selectedNodes == null || selectedNodes.Length == 0)
		{
			return;
		}
		IAlarm alarm = selectedNodes[0].Alarm;
		AlarmProperty property = ((IAlarmColumnLookup)Utils.GetAlarmColumnLookup(alarm)).GetProperty(iColumn);
		if (3 == (int)property && 0 <= iCaretPosition)
		{
			IObservationType selectedObservationType = SelectedObservationType;
			IChangeObservation val = (IChangeObservation)(object)((selectedObservationType is IChangeObservation) ? selectedObservationType : null);
			IDigitalObservation val2 = (IDigitalObservation)(object)((selectedObservationType is IDigitalObservation) ? selectedObservationType : null);
			IUpperLimitObservation val3 = (IUpperLimitObservation)(object)((selectedObservationType is IUpperLimitObservation) ? selectedObservationType : null);
			ILowerLimitObservation val4 = (ILowerLimitObservation)(object)((selectedObservationType is ILowerLimitObservation) ? selectedObservationType : null);
			IOutOfAreaObservation val5 = (IOutOfAreaObservation)(object)((selectedObservationType is IOutOfAreaObservation) ? selectedObservationType : null);
			IForbiddenAreaObservation val6 = (IForbiddenAreaObservation)(object)((selectedObservationType is IForbiddenAreaObservation) ? selectedObservationType : null);
			string text = null;
			try
			{
				text = ((IConfigurable)selectedObservationType).Details;
			}
			catch (IncompleteConfigurationException)
			{
				text = string.Empty;
			}
			if (val != null)
			{
				FocusGot("_tbExpression", iCaretPosition);
			}
			else if (val2 != null)
			{
				int iPosStart = 0;
				int iPosEnd = 0;
				if (Utils.FindOperator(text, out iPosStart, out iPosEnd, " = ", " <> "))
				{
					if (iPosEnd <= iCaretPosition)
					{
						FocusGot("_tbCompareWith", iCaretPosition);
					}
					else if (iCaretPosition <= iPosStart)
					{
						FocusGot("_tbExpression", iCaretPosition);
					}
				}
			}
			else if (val3 != null)
			{
				int iPosStart2 = 0;
				int iPosEnd2 = 0;
				if (Utils.FindOperator(text, out iPosStart2, out iPosEnd2, " > ", " >= "))
				{
					if (iPosEnd2 <= iCaretPosition)
					{
						FocusGot("_tbCompareWith", iCaretPosition);
					}
					else if (iCaretPosition <= iPosStart2)
					{
						FocusGot("_tbExpression", iCaretPosition);
					}
				}
			}
			else if (val4 != null)
			{
				int iPosStart3 = 0;
				int iPosEnd3 = 0;
				if (Utils.FindOperator(text, out iPosStart3, out iPosEnd3, " < ", " <= "))
				{
					if (iPosEnd3 <= iCaretPosition)
					{
						FocusGot("_tbCompareWith", iCaretPosition);
					}
					else if (iCaretPosition <= iPosStart3)
					{
						FocusGot("_tbExpression", iCaretPosition);
					}
				}
			}
			else
			{
				if (val5 == null && val6 == null)
				{
					return;
				}
				int iPosStart4 = 0;
				int iPosEnd4 = 0;
				if (!Utils.FindOperator(text, out iPosStart4, out iPosEnd4, " AND "))
				{
					return;
				}
				string stSTSnippet = text.Substring(0, iPosStart4);
				string stSTSnippet2 = text.Substring(iPosEnd4);
				int iPosStart5 = 0;
				int iPosEnd5 = 0;
				int iPosStart6 = 0;
				int iPosEnd6 = 0;
				if (Utils.FindOperator(stSTSnippet, out iPosStart5, out iPosEnd5, "<", "<=") && Utils.FindOperator(stSTSnippet2, out iPosStart6, out iPosEnd6, "<", "<="))
				{
					iPosStart6 += iPosEnd4;
					iPosEnd6 += iPosEnd4;
					if (iPosEnd6 <= iCaretPosition)
					{
						FocusGot("_tbUpperBound", iCaretPosition);
					}
					else if (iPosEnd4 <= iCaretPosition && iCaretPosition <= iPosStart6)
					{
						FocusGot("_tbExpression", iCaretPosition);
					}
					else if (iPosEnd5 <= iCaretPosition && iCaretPosition <= iPosStart4)
					{
						FocusGot("_tbExpression", iCaretPosition);
					}
					else if (iCaretPosition <= iPosStart5)
					{
						FocusGot("_tbLowerBound", iCaretPosition);
					}
				}
			}
		}
		else
		{
			EditorPosition val8 = ((IEditorPositionCalculator)editorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, alarm.ID.GetHashCode(), (byte)iColumn);
			_alarmGroupObjectEditorModelListener.SetSelection((long)val8, 0);
		}
	}

	internal void ImportAlarms(IAlarm[] newAlarms, string stNewTextListContent)
	{
		if (CanApplyChange)
		{
			IAlarmGroupObject alarmGroupObjectToModify = AlarmGroupObjectToModify;
			ITextListObject val = null;
			if (_textListAdapter != null && _textListAdapter.TextListObject != null)
			{
				val = _textListAdapter.TextListObject;
			}
			if (alarmGroupObjectToModify == null)
			{
				APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(Strings.ImportNoEditableAlarmgroupObject_Error, (Severity)2, -1, -1));
				return;
			}
			if (val == null)
			{
				APEnvironment.MessageStorage.AddMessage(ImportMessageCategory.Singleton, (IMessage)(object)new AlarmImportMessage(Strings.ImportNoEditableTextListObject_Error, (Severity)2, -1, -1));
				return;
			}
			IAlarm[] alarms = alarmGroupObjectToModify.Alarms;
			StringBuilder stringBuilder = new StringBuilder();
			StringWriter stringWriter = new StringWriter(stringBuilder);
			val.Dump((TextWriter)stringWriter);
			string stOldTextListContent = stringBuilder.ToString();
			IUndoableAction undoableAction = (IUndoableAction)(object)new ImportAlarmsAction(alarms, newAlarms, stOldTextListContent, stNewTextListContent, this, _alarmGroupObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}
}
