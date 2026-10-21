#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.InputAssistant;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

internal sealed class AlarmClassObjectEditorController : AlarmObjectEditorController, IAlarmClassObjectEditorViewListener, IAlarmObjectEditorViewListener, IEditor, IAlarmClassObjectModel
{
	private const string ATTRIBUTE_ADDITIONAL_PARAMETER_STRUCTURE = "AlarmManagerAdditionalData";

	private IAlarmClassObjectEditorModelListener _alarmClassObjectEditorModelListener;

	private AlarmNotificationTreeTableModel _alarmNotificationTreeTableModel;

	private DisplayOptionsTreeTableModel _displayOptionsTreeTableModel;

	private AdditionalParameterStructureTreeTableModel _additionalParameterStructureTreeTableModel;

	private int[] _selectedNotificationActions;

	private IAlarmNotifiable[] _possibleNotifiables;

	private static Dictionary<Type, SubObject> s_MapIAlarmNotifiableToSubObject;

	private InputAssistantHelper _inputAssistantHelper = new InputAssistantHelper();

	private bool _bEventHandlerRegistered;

	private IAlarmNotificationActionColumnLookup _alarmNotificationActionColumnLookup;

	private bool CanApplyChange
	{
		get
		{
			if (!_bDuringReload)
			{
				if (AlarmClassObjectToRead == null)
				{
					return false;
				}
				return true;
			}
			return false;
		}
	}

	private AlarmNotificationTreeTableNode[] SelectedNodes
	{
		get
		{
			AlarmNotificationTreeTableNode[] result = null;
			if (_selectedNotificationActions != null && _selectedNotificationActions.Length != 0)
			{
				List<AlarmNotificationTreeTableNode> list = new List<AlarmNotificationTreeTableNode>();
				for (int i = 0; i < _selectedNotificationActions.Length; i++)
				{
					AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = (AlarmNotificationTreeTableNode)_alarmNotificationTreeTableModel.Sentinel.GetChild(_selectedNotificationActions[i]);
					if (!alarmNotificationTreeTableNode.IsEmpty)
					{
						list.Add(alarmNotificationTreeTableNode);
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

	private IAlarmNotificationAction SelectedAlarmNotificationAction
	{
		get
		{
			AlarmNotificationTreeTableNode[] selectedNodes = SelectedNodes;
			IAlarmNotificationAction result = null;
			if (selectedNodes != null && 1 == selectedNodes.Length)
			{
				result = selectedNodes[0].AlarmNotificationAction;
			}
			return result;
		}
	}

	public IAlarmNotifiable SelectedAlarmNotifiable
	{
		get
		{
			IAlarmNotifiable result = null;
			IAlarmNotificationAction selectedAlarmNotificationAction = SelectedAlarmNotificationAction;
			if (selectedAlarmNotificationAction != null)
			{
				result = selectedAlarmNotificationAction.Executable;
			}
			return result;
		}
	}

	private IAlarmNotificationActionColumnLookup AlarmNotificationActionColumnLookup
	{
		get
		{
			if (_alarmNotificationActionColumnLookup == null)
			{
				_alarmNotificationActionColumnLookup = (IAlarmNotificationActionColumnLookup)(object)new AlarmNotificationTableColumns();
			}
			IAlarmNotificationAction selectedAlarmNotificationAction = SelectedAlarmNotificationAction;
			if (selectedAlarmNotificationAction != null)
			{
				_alarmNotificationActionColumnLookup.Initialize(selectedAlarmNotificationAction.StateGraph.Transitions.Length);
			}
			return _alarmNotificationActionColumnLookup;
		}
	}

	private IAlarmClassObject AlarmClassObjectToRead
	{
		get
		{
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Expected O, but got Unknown
			IMetaObject objectToRead = GetObjectToRead();
			Debug.Assert(objectToRead != null);
			return (IAlarmClassObject)objectToRead.Object;
		}
	}

	public IAlarmClassObject AlarmClassObjectToModify
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0018: Expected O, but got Unknown
			IAlarmClassObject result = null;
			try
			{
				IMetaObject objectToModify = GetObjectToModify();
				if (objectToModify != null)
				{
					result = (IAlarmClassObject)objectToModify.Object;
				}
			}
			catch
			{
			}
			return result;
		}
	}

	public AlarmNotificationTreeTableModel AlarmNotificationTreeTableModel => _alarmNotificationTreeTableModel;

	public DisplayOptionsTreeTableModel DisplayOptionsTreeTableModel => _displayOptionsTreeTableModel;

	public AdditionalParameterStructureTreeTableModel AdditionalParameterStructureTreeTableModel => _additionalParameterStructureTreeTableModel;

	static AlarmClassObjectEditorController()
	{
		s_MapIAlarmNotifiableToSubObject = new Dictionary<Type, SubObject>();
		s_MapIAlarmNotifiableToSubObject.Add(typeof(IVariableNotifiable), SubObject.VariableNotifiable);
		s_MapIAlarmNotifiableToSubObject.Add(typeof(IMessageNotifiable), SubObject.MessageNotifiable);
		s_MapIAlarmNotifiableToSubObject.Add(typeof(IExecuteNotifiable), SubObject.ExecuteNotifiable);
		s_MapIAlarmNotifiableToSubObject.Add(typeof(ICallNotifiable), SubObject.CallNotifiable);
	}

	internal AlarmClassObjectEditorController(IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectEditorModelListener)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Expected O, but got Unknown
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Expected O, but got Unknown
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Expected O, but got Unknown
		_alarmClassObjectEditorModelListener = alarmClassObjectEditorModelListener;
		_undoMgr.ActionRedone += new UndoEventHandler(OnActionUndoneOrRedone);
		_undoMgr.ActionUndone += new UndoEventHandler(OnActionUndoneOrRedone);
		IAlarmNotifiableFactory val = APEnvironment.CreateAlarmNotifiableFactory();
		_possibleNotifiables = val.SupportedInstances;
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
		_bEventHandlerRegistered = true;
	}

	~AlarmClassObjectEditorController()
	{
		UnregisterEventHandler();
	}

	private void UnregisterEventHandler()
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Expected O, but got Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected O, but got Unknown
		//IL_0067: Unknown result type (might be due to invalid IL or missing references)
		//IL_0071: Expected O, but got Unknown
		if (_bEventHandlerRegistered)
		{
			_undoMgr.ActionRedone -= new UndoEventHandler(OnActionUndoneOrRedone);
			_undoMgr.ActionUndone -= new UndoEventHandler(OnActionUndoneOrRedone);
			DetachFromModels();
			if (_additionalParameterStructureTreeTableModel != null)
			{
				_additionalParameterStructureTreeTableModel.AdditionalParameterStructureChanged -= OnAdditionalParameterStructureChanged;
			}
			((IObjectManager)APEnvironment.ObjectMgr).ObjectModified -= new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
			_bEventHandlerRegistered = false;
		}
	}

	private void OnObjectMgr_ObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(e.ProjectHandle, e.ObjectGuid);
		if (!typeof(IAlarmClassObject).IsAssignableFrom(metaObjectStub.ObjectType) || _metaObject == null || _metaObject.ProjectHandle != e.ProjectHandle || !_metaObject.ObjectGuid.Equals(e.ObjectGuid))
		{
			return;
		}
		int[] array = null;
		if (_selectedNotificationActions != null)
		{
			array = new int[_selectedNotificationActions.Length];
			for (int i = 0; i < array.Length; i++)
			{
				array[i] = _selectedNotificationActions[i];
			}
		}
		Reload();
		if (array != null)
		{
			SelectedNotificationActionsChanged(array);
		}
	}

	public void HandleAlarmNotifableChanged(IAlarmNotifiable alarmNotifiable)
	{
		SubObject subObject = SubObject.SubObjectUndefined;
		foreach (Type item in (IEnumerable<Type>)s_MapIAlarmNotifiableToSubObject.Keys)
		{
			if (null != item && item.IsAssignableFrom(((object)alarmNotifiable).GetType()))
			{
				subObject = s_MapIAlarmNotifiableToSubObject[item];
				break;
			}
		}
		_alarmClassObjectEditorModelListener.ActivateDetailView(subObject, alarmNotifiable);
		switch (subObject)
		{
		case SubObject.MessageNotifiable:
		{
			IMessageNotifiable val4 = (IMessageNotifiable)(object)((alarmNotifiable is IMessageNotifiable) ? alarmNotifiable : null);
			_alarmClassObjectEditorModelListener.MessageChanged(val4.Message);
			break;
		}
		case SubObject.VariableNotifiable:
		{
			IVariableNotifiable val3 = (IVariableNotifiable)(object)((alarmNotifiable is IVariableNotifiable) ? alarmNotifiable : null);
			_alarmClassObjectEditorModelListener.LValueChanged(val3.LValue);
			_alarmClassObjectEditorModelListener.RValueChanged(val3.RValue);
			break;
		}
		case SubObject.ExecuteNotifiable:
		{
			IExecuteNotifiable val2 = (IExecuteNotifiable)(object)((alarmNotifiable is IExecuteNotifiable) ? alarmNotifiable : null);
			_alarmClassObjectEditorModelListener.ExecutableChanged(val2.Executable);
			_alarmClassObjectEditorModelListener.ParametersChanged(ChangeParametersNotifiableAction.ToString(val2.Parameters));
			break;
		}
		case SubObject.CallNotifiable:
		{
			ICallNotifiable val = (ICallNotifiable)(object)((alarmNotifiable is ICallNotifiable) ? alarmNotifiable : null);
			_alarmClassObjectEditorModelListener.FunctionblockInstanceChanged(val.FunctionblockInstance);
			_additionalParameterStructureTreeTableModel.SetStructureComponentAssignments(val.StructureComponents);
			_alarmClassObjectEditorModelListener.AdditionalParameterStructureChanged(val.AdditionalParameterStructure);
			_alarmClassObjectEditorModelListener.SetTableModel(_additionalParameterStructureTreeTableModel);
			break;
		}
		}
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
			if (_selectedNotificationActions != null)
			{
				return _selectedNotificationActions.Length != 0;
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
		base.SetObject(nProjectHandle, objectGuid);
		_alarmClassObjectEditorModelListener.InitializeIntellisenseVariableNotifiable(_nProjectHandle, _applObjectGuid, InputAssistantHelper.VariableNotifiableLValueCategory, InputAssistantHelper.GetVariableNotifiableRValueCategory(this), InputAssistantHelper.GetVariableNotifiableIntelliSenseCategory(this));
		_alarmClassObjectEditorModelListener.InitializeIntellisenseCallNotifiable(_nProjectHandle, _applObjectGuid, _inputAssistantHelper.CallNotifiableFBInstanceCategory, InputAssistantHelper.CallNotifiableFBInstanceIntelliSenseCategory);
	}

	public void PriorityChanged(byte byPriority)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IAlarmClassObject alarmClassObjectToRead = AlarmClassObjectToRead;
		if (alarmClassObjectToRead.Priority != byPriority)
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.PriorityChanged(alarmClassObjectToRead.Priority);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangePriorityAction(alarmClassObjectToModify.Priority, byPriority, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void ArchivingChanged(bool bArchiving)
	{
		if (!CanApplyChange)
		{
			return;
		}
		IAlarmClassObject alarmClassObjectToRead = AlarmClassObjectToRead;
		if (alarmClassObjectToRead.Archiving != bArchiving)
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.ArchivingChanged(alarmClassObjectToRead.Archiving);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeArchiveFlagAction(bArchiving, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void AcknowledgeMethodChanged(AcknowledgeMethod acknowledgeMethod)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		if (!CanApplyChange)
		{
			return;
		}
		AcknowledgeMethod acknowledgeMethod2 = AlarmClassObjectToRead.AcknowledgeMethod;
		if (acknowledgeMethod2 != acknowledgeMethod)
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.AcknowledgeMethodChanged(acknowledgeMethod2);
				return;
			}
			AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = _alarmNotificationTreeTableModel;
			_alarmNotificationTreeTableModel = new AlarmNotificationTreeTableModel(_alarmClassObjectEditorModelListener, _possibleNotifiables, acknowledgeMethod, null, _nProjectHandle, _applObjectGuid, InputAssistantHelper.DeactivationVariableCategory, InputAssistantHelper.DeactivationVariableIntelliSenseCategory, InputAssistantHelper.GeneralExpressionRValueCategory, InputAssistantHelper.GeneralExpressionRValueCategory, _inputAssistantHelper);
			DisplayOptionsTreeTableModel displayOptionsTreeTableModel = _displayOptionsTreeTableModel;
			_displayOptionsTreeTableModel = new DisplayOptionsTreeTableModel(acknowledgeMethod, _nProjectHandle, _applObjectGuid, _objectGuid);
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeAcknowledgeMethodAction(acknowledgeMethod2, acknowledgeMethod, alarmNotificationTreeTableModel, _alarmNotificationTreeTableModel, displayOptionsTreeTableModel, _displayOptionsTreeTableModel, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void AcknowledgeSeparatelyChanged(bool bAcknowledgeSeparately)
	{
		if (!CanApplyChange)
		{
			return;
		}
		bool acknowledgeSeparately = AlarmClassObjectToRead.AcknowledgeSeparately;
		if (acknowledgeSeparately != bAcknowledgeSeparately)
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.AcknowledgeSeparatelyChanged(acknowledgeSeparately);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeAcknowledgeSeparatelyFlagAction(bAcknowledgeSeparately, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void SelectedNotificationActionsChanged(int[] selection)
	{
		_selectedNotificationActions = selection;
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		if (selectedAlarmNotifiable == null)
		{
			_alarmClassObjectEditorModelListener.ActivateDetailView(SubObject.SubObjectUndefined, null);
		}
		else
		{
			HandleAlarmNotifableChanged(selectedAlarmNotifiable);
		}
	}

	public void LValueChanged(string stLValue)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IVariableNotifiable val = (IVariableNotifiable)(object)((selectedAlarmNotifiable is IVariableNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		if (!stLValue.Equals(val.LValue))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.LValueChanged(val.LValue);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeLValueAction(alarmNotificationTreeTableNode, index, stLValue, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void RValueChanged(string stRValue)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IVariableNotifiable val = (IVariableNotifiable)(object)((selectedAlarmNotifiable is IVariableNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		if (!stRValue.Equals(val.RValue))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.RValueChanged(val.RValue);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeRValueAction(alarmNotificationTreeTableNode, index, stRValue, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void MessageChanged(string stMessage)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IMessageNotifiable val = (IMessageNotifiable)(object)((selectedAlarmNotifiable is IMessageNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		if (!stMessage.Equals(val.Message))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.MessageChanged(val.Message);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeMessageNotifiableAction(alarmNotificationTreeTableNode, index, stMessage, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void ExecutableChanged(string stExecutable)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IExecuteNotifiable val = (IExecuteNotifiable)(object)((selectedAlarmNotifiable is IExecuteNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		if (!stExecutable.Equals(val.Executable))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.ExecutableChanged(val.Executable);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeExecutableNotifiableAction(alarmNotificationTreeTableNode, index, stExecutable, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void ParametersChanged(string stParameters)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IExecuteNotifiable val = (IExecuteNotifiable)(object)((selectedAlarmNotifiable is IExecuteNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		string text = ChangeParametersNotifiableAction.ToString(val.Parameters);
		if (!stParameters.Equals(text))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.ParametersChanged(text);
				return;
			}
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeParametersNotifiableAction(alarmNotificationTreeTableNode, index, stParameters, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void SelectExecutable(IWin32Window owner)
	{
		OpenFileDialog openFileDialog = new OpenFileDialog();
		openFileDialog.Filter = Strings.ExecutableFiles_Filter_Exe;
		openFileDialog.Title = Strings.SelectExecutable_Title;
		if (openFileDialog.ShowDialog(owner) == DialogResult.OK)
		{
			ExecutableChanged(openFileDialog.FileName);
		}
	}

	public void FunctionblockInstanceChanged(string stFunctionblockInstance)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		ICallNotifiable val = (ICallNotifiable)(object)((selectedAlarmNotifiable is ICallNotifiable) ? selectedAlarmNotifiable : null);
		if (val == null || !CanApplyChange)
		{
			return;
		}
		AlarmNotificationTreeTableNode alarmNotificationTreeTableNode = SelectedNodes[0];
		int index = alarmNotificationTreeTableNode.GetIndex(alarmNotificationTreeTableNode);
		string functionblockInstance = val.FunctionblockInstance;
		if (!stFunctionblockInstance.Equals(functionblockInstance))
		{
			IAlarmClassObject alarmClassObjectToModify = AlarmClassObjectToModify;
			if (alarmClassObjectToModify == null)
			{
				_alarmClassObjectEditorModelListener.FunctionblockInstanceChanged(functionblockInstance);
				return;
			}
			IStructureComponentAssignment[] structureComponentAssignments = null;
			string stAdditionalParameterStructure = null;
			ShowParameterStructure(val, stFunctionblockInstance, index, out structureComponentAssignments, out stAdditionalParameterStructure);
			IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeFbInstanceNotifiableAction(alarmNotificationTreeTableNode, index, stFunctionblockInstance, stAdditionalParameterStructure, structureComponentAssignments, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	public void FunctionblockInstanceLaunchInputAssistant()
	{
		_inputAssistantHelper.FunctionblockInstanceLaunchInputAssistant();
	}

	public override void PresentationLayerDisposed()
	{
		base.PresentationLayerDisposed();
		UnregisterEventHandler();
	}

	private string DetermineAdditionalParameterStructure(ICallNotifiable callNotifiable, int iRow, string stFbInstance, out IStructureComponentAssignment[] structureComponents)
	{
		//IL_0194: Expected O, but got Unknown
		//IL_019b: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_0201: Unknown result type (might be due to invalid IL or missing references)
		//IL_0206: Unknown result type (might be due to invalid IL or missing references)
		//IL_0207: Unknown result type (might be due to invalid IL or missing references)
		//IL_020b: Unknown result type (might be due to invalid IL or missing references)
		string text = null;
		structureComponents = null;
		IPreCompileContext precompileContext = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetPrecompileContext(_applObjectGuid);
		IIdentifierInfo[] identifierInfo = precompileContext.GetIdentifierInfo(_applObjectGuid, stFbInstance);
		if (identifierInfo != null && identifierInfo.Length != 0 && identifierInfo[0].Type != null)
		{
			string text2 = null;
			ISignature[] array = APEnvironment.LanguageModelMgr.FindSignaturesByName(_nProjectHandle, _applObjectGuid, _applObjectGuid, ((object)identifierInfo[0].Type).ToString());
			if (array != null && array.Length != 0 && array[0].Attributes != null && array[0].Attributes.Length != 0)
			{
				int num = 0;
				while (text == null && num < array[0].Attributes.Length)
				{
					string[] array2 = array[0].Attributes[num].Split(new string[1] { ":=" }, StringSplitOptions.RemoveEmptyEntries);
					if (array2[0].Trim().Equals("AlarmManagerAdditionalData"))
					{
						bool flag = true;
						if (2 == array2.Length)
						{
							text = array2[1].Trim();
						}
						else if (1 == array2.Length)
						{
							text = array[0].GetAttributeValue("AlarmManagerAdditionalData");
							flag = !string.IsNullOrEmpty(text);
						}
						else
						{
							flag = false;
						}
						if (!flag)
						{
							text2 = string.Format(Strings.InvalidAttributeSyntax_Error, "AlarmManagerAdditionalData");
						}
					}
					num++;
				}
			}
			if (text != null)
			{
				identifierInfo = precompileContext.GetIdentifierInfo(_applObjectGuid, text);
				if (identifierInfo != null && identifierInfo.Length != 0 && callNotifiable != null)
				{
					if (identifierInfo[0].Signature == null)
					{
						text2 = string.Format(Strings.TypeNotFound_Error, text);
					}
					else
					{
						try
						{
							structureComponents = callNotifiable.CreateStructureComponentAssignments(identifierInfo[0].Signature);
						}
						catch (InvalidPOUException val)
						{
							InvalidPOUException val2 = val;
							Operator pOUType = val2.Signature.POUType;
							string arg = ((object)(Operator)(ref pOUType)).ToString();
							if (val2.Signature.GetFlag((SignatureFlag)2))
							{
								arg = "Enum";
							}
							text2 = string.Format(Strings.InvalidAdditionalParameterPOUType_Error, val2.Signature.OrgName, arg);
						}
					}
				}
			}
			_alarmClassObjectEditorModelListener.SetAdditionalParameterStructureError(text2);
			if (text2 != null)
			{
				EditorPosition val3 = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, iRow, (byte)0);
				val3 = (EditorPosition)(val3 | 0xA);
				AddErrorMessage(text2, val3);
			}
		}
		return text;
	}

	private void Delete()
	{
		if (GetObjectToModify() != null)
		{
			IUndoableAction undoableAction = (IUndoableAction)(object)new DeleteAlarmNotificationTreeTableNodeAction(_selectedNotificationActions, SelectedNodes, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
		}
	}

	private void SelectAll()
	{
		int rowCount = _alarmNotificationTreeTableModel.RowCount;
		_selectedNotificationActions = new int[rowCount];
		for (int i = 0; i < rowCount; i++)
		{
			_selectedNotificationActions[i] = i;
		}
		_alarmClassObjectEditorModelListener.SelectAll();
	}

	private bool CanPaste()
	{
		return IsClipboardDataOfFormat("AlarmNotificationActions");
	}

	private void CopyToClipboard()
	{
		AlarmNotificationTreeTableNode[] selectedNodes = SelectedNodes;
		if (selectedNodes != null)
		{
			IAlarmNotificationAction[] array = (IAlarmNotificationAction[])(object)new IAlarmNotificationAction[selectedNodes.Length];
			for (int i = 0; i < selectedNodes.Length; i++)
			{
				array[i] = selectedNodes[i].AlarmNotificationAction;
			}
			try
			{
				_alarmClassObjectEditorModelListener.ShowWaitCursor(bWaitCursor: true);
				AlarmNotificationActionClipboardData clipboardData = new AlarmNotificationActionClipboardData(array);
				CopyToClipboard(clipboardData);
			}
			finally
			{
				_alarmClassObjectEditorModelListener.ShowWaitCursor(bWaitCursor: false);
			}
		}
	}

	private void PasteFromClipboard()
	{
		try
		{
			_alarmClassObjectEditorModelListener.ShowWaitCursor(bWaitCursor: true);
			IClipboardData fromClipboard = GetFromClipboard("AlarmNotificationActions");
			if (fromClipboard != null && AlarmClassObjectToModify != null && fromClipboard is AlarmNotificationActionClipboardData { AlarmNotificationActions: not null } alarmNotificationActionClipboardData)
			{
				int iInsertPosition = _alarmNotificationTreeTableModel.RowCount - 1;
				bool bExactlyOneRowSelected = false;
				AlarmNotificationTreeTableNode[] selectedNodes = SelectedNodes;
				if (selectedNodes != null && 1 == selectedNodes.Length)
				{
					bExactlyOneRowSelected = true;
					iInsertPosition = SelectedNodes[0].GetIndex(SelectedNodes[0]);
				}
				IUndoableAction undoableAction = (IUndoableAction)(object)new InsertAlarmNotificationTreeTableNodeAction(alarmNotificationActionClipboardData.AlarmNotificationActions, iInsertPosition, bExactlyOneRowSelected, this, _alarmClassObjectEditorModelListener);
				ExecuteUndoableAction(undoableAction);
			}
		}
		finally
		{
			_alarmClassObjectEditorModelListener.ShowWaitCursor(bWaitCursor: false);
		}
	}

	protected override void LoadObjectForEditing()
	{
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Expected I4, but got Unknown
		//IL_008f: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_011b: Unknown result type (might be due to invalid IL or missing references)
		IAlarmClassObject alarmClassObjectToRead = AlarmClassObjectToRead;
		_alarmClassObjectEditorModelListener.PriorityChanged(alarmClassObjectToRead.Priority);
		_alarmClassObjectEditorModelListener.ArchivingChanged(alarmClassObjectToRead.Archiving);
		Array values = Enum.GetValues(typeof(AcknowledgeMethod));
		AcknowledgeMethod[] array = (AcknowledgeMethod[])(object)new AcknowledgeMethod[values.Length];
		int num = 0;
		foreach (AcknowledgeMethod item in values)
		{
			array[num] = (AcknowledgeMethod)(int)item;
			num++;
		}
		_alarmClassObjectEditorModelListener.SetAcknowledgeMethods(array);
		if ((int)alarmClassObjectToRead.AcknowledgeMethod == 0)
		{
			alarmClassObjectToRead.AcknowledgeMethod = (AcknowledgeMethod)1;
		}
		_alarmClassObjectEditorModelListener.AcknowledgeMethodChanged(alarmClassObjectToRead.AcknowledgeMethod);
		_alarmClassObjectEditorModelListener.AcknowledgeSeparatelyChanged(alarmClassObjectToRead.AcknowledgeSeparately);
		_alarmNotificationTreeTableModel = new AlarmNotificationTreeTableModel(_alarmClassObjectEditorModelListener, _possibleNotifiables, alarmClassObjectToRead.AcknowledgeMethod, alarmClassObjectToRead.NotificationActions, _nProjectHandle, _applObjectGuid, InputAssistantHelper.DeactivationVariableCategory, InputAssistantHelper.DeactivationVariableIntelliSenseCategory, InputAssistantHelper.GeneralExpressionRValueCategory, InputAssistantHelper.GeneralExpressionRValueCategory, _inputAssistantHelper);
		_alarmClassObjectEditorModelListener.SetTableModel(_alarmNotificationTreeTableModel);
		_displayOptionsTreeTableModel = new DisplayOptionsTreeTableModel(alarmClassObjectToRead.AcknowledgeMethod, alarmClassObjectToRead, _nProjectHandle, _applObjectGuid, _objectGuid);
		_alarmClassObjectEditorModelListener.SetTableModel(_displayOptionsTreeTableModel);
		_additionalParameterStructureTreeTableModel = new AdditionalParameterStructureTreeTableModel(_nProjectHandle, _applObjectGuid, InputAssistantHelper.AdditionalParameterStructureAssignmentCategory, InputAssistantHelper.AdditionalParameterStructureAssignmentIntelliSenseCategory, _alarmClassObjectEditorModelListener);
		_additionalParameterStructureTreeTableModel.AdditionalParameterStructureChanged += OnAdditionalParameterStructureChanged;
		_alarmClassObjectEditorModelListener.SetTableModel(_additionalParameterStructureTreeTableModel);
		AttachToModels();
	}

	private void OnActionUndoneOrRedone(object sender, UndoEventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (e.Result is EditorPosition)
		{
			EditorPosition focus = (EditorPosition)e.Result;
			_alarmClassObjectEditorModelListener.SetFocus(focus);
		}
	}

	public override void FocusGot(string stControl, int iCaretPosition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0081: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_008e: Expected I8, but got Unknown
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		EditorPosition val = (EditorPosition)0;
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		IVariableNotifiable val2 = (IVariableNotifiable)(object)((selectedAlarmNotifiable is IVariableNotifiable) ? selectedAlarmNotifiable : null);
		if (val2 != null)
		{
			if (!(stControl == "_LValueControl"))
			{
				if (stControl == "_RValueControl")
				{
					val = (EditorPosition)9;
				}
			}
			else
			{
				val = (EditorPosition)8;
			}
		}
		IAlarmNotifiable selectedAlarmNotifiable2 = SelectedAlarmNotifiable;
		ICallNotifiable val3 = (ICallNotifiable)(object)((selectedAlarmNotifiable2 is ICallNotifiable) ? selectedAlarmNotifiable2 : null);
		if (val3 != null && "_fbInstanceControl".Equals(stControl))
		{
			val = (EditorPosition)10;
		}
		if ((int)val != 0)
		{
			AlarmNotificationTreeTableNode obj = SelectedNodes[0];
			int index = obj.GetIndex(obj);
			int columnIndex = AlarmNotificationActionColumnLookup.GetColumnIndex((AlarmNotificationActionProperty)2);
			EditorPosition val4 = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, index, (byte)columnIndex);
			long nPosition = val | val4;
			_alarmClassObjectEditorModelListener.SetSelection(nPosition, 0);
		}
	}

	public override void FocusGot(EmbeddedSubelement eWhichTable, int iRow, int iColumn, int iCaretPosition)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Invalid comparison between I4 and Unknown
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Invalid comparison between I4 and Unknown
		//IL_00d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00de: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e3: Expected I8, but got Unknown
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Invalid comparison between I4 and Unknown
		IEditorPositionCalculator2 editorPositionCalculator = APEnvironment.EditorPositionCalculator;
		long num = 0L;
		if (4 == (int)eWhichTable)
		{
			AlarmNotificationTreeTableNode obj = SelectedNodes[0];
			num = obj.GetIndex(obj);
		}
		else if (1 == (int)eWhichTable && 2 == (int)AlarmNotificationActionColumnLookup.GetProperty(iColumn) && 0 <= iCaretPosition)
		{
			IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
			IVariableNotifiable val = (IVariableNotifiable)(object)((selectedAlarmNotifiable is IVariableNotifiable) ? selectedAlarmNotifiable : null);
			if (val != null)
			{
				string empty = string.Empty;
				try
				{
					empty = ((IConfigurable)val).Details;
				}
				catch (IncompleteConfigurationException)
				{
					return;
				}
				int iPosStart = 0;
				int iPosEnd = 0;
				if (Utils.FindOperator(empty, out iPosStart, out iPosEnd, " := "))
				{
					if (iPosEnd <= iCaretPosition)
					{
						FocusGot("_RValueControl", iCaretPosition);
						return;
					}
					if (iCaretPosition <= iPosStart)
					{
						FocusGot("_LValueControl", iCaretPosition);
						return;
					}
				}
			}
			IAlarmNotifiable selectedAlarmNotifiable2 = SelectedAlarmNotifiable;
			ICallNotifiable val3 = (ICallNotifiable)(object)((selectedAlarmNotifiable2 is ICallNotifiable) ? selectedAlarmNotifiable2 : null);
			if (val3 != null)
			{
				FocusGot("_fbInstanceControl", iCaretPosition);
				return;
			}
		}
		EditorPosition val4 = ((IEditorPositionCalculator)editorPositionCalculator).CalculateEditorPosition(eWhichTable, iRow, (byte)iColumn);
		long nPosition = num | val4;
		_alarmClassObjectEditorModelListener.SetSelection(nPosition, 0);
	}

	public void SetTableModels(AlarmNotificationTreeTableModel alarmNotificationTreeTableModel, DisplayOptionsTreeTableModel displayOptionsTreeTableModel)
	{
		DetachFromModels();
		_alarmNotificationTreeTableModel = alarmNotificationTreeTableModel;
		_displayOptionsTreeTableModel = displayOptionsTreeTableModel;
		AttachToModels();
	}

	public void ShowParameterStructure(ICallNotifiable callNotifiable, string stFunctionblockInstance, int iRow, out IStructureComponentAssignment[] structureComponentAssignments, out string stAdditionalParameterStructure)
	{
		structureComponentAssignments = null;
		stAdditionalParameterStructure = null;
		if (callNotifiable != null)
		{
			stAdditionalParameterStructure = DetermineAdditionalParameterStructure(callNotifiable, iRow, stFunctionblockInstance, out structureComponentAssignments);
			_additionalParameterStructureTreeTableModel.SetStructureComponentAssignments(structureComponentAssignments);
		}
	}

	private void AttachToModels()
	{
		_alarmNotificationTreeTableModel.AlarmNotificationAdded += OnAlarmNotificationAdded;
		_alarmNotificationTreeTableModel.AlarmNotificationChanged += OnAlarmNotificationChanged;
		_displayOptionsTreeTableModel.DisplayOptionsChanged += OnDisplayOptionsChanged;
	}

	private void DetachFromModels()
	{
		if (_alarmNotificationTreeTableModel != null)
		{
			_alarmNotificationTreeTableModel.AlarmNotificationAdded -= OnAlarmNotificationAdded;
			_alarmNotificationTreeTableModel.AlarmNotificationChanged -= OnAlarmNotificationChanged;
		}
		if (_displayOptionsTreeTableModel != null)
		{
			_displayOptionsTreeTableModel.DisplayOptionsChanged -= OnDisplayOptionsChanged;
		}
	}

	private void OnAlarmNotificationAdded(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value)
	{
		if (AlarmClassObjectToModify != null)
		{
			IUndoableAction undoableAction = (IUndoableAction)(object)new AddAlarmNotificationTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
			ExecuteUndoableAction(undoableAction);
			if (node.IsColumnIndex(iCol, 0) && node.AlarmNotificationAction != null)
			{
				HandleAlarmNotifableChanged(node.AlarmNotificationAction.Executable);
			}
		}
	}

	private void OnAlarmNotificationChanged(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value)
	{
		if (AlarmClassObjectToModify == null)
		{
			return;
		}
		IUndoableAction val = null;
		val = (IUndoableAction)(object)((node.ColDetails != iCol) ? new ChangeAlarmNotificationTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener) : ((ChangeAlarmNotificationTreeTableNodeAction)(object)ChangeAlarmNotificationDetailTreeTableNodeAction.CreateAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener)));
		if (val != null)
		{
			ExecuteUndoableAction(val);
			if (node.IsColumnIndex(iCol, 0))
			{
				HandleAlarmNotifableChanged(node.AlarmNotificationAction.Executable);
			}
		}
	}

	private void OnDisplayOptionsChanged(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value)
	{
		if (AlarmClassObjectToModify != null)
		{
			IUndoableAction val = null;
			switch (iCol)
			{
			case 1:
				val = (IUndoableAction)(object)new ChangeFontTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
				break;
			case 2:
				val = (IUndoableAction)(object)new ChangeBackgroundColorTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
				break;
			case 3:
				val = (IUndoableAction)(object)new ChangeBitmapTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
				break;
			case 4:
				val = (IUndoableAction)(object)new ChangeTransparentTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
				break;
			case 5:
				val = (IUndoableAction)(object)new ChangeTransparentColorTreeTableNodeAction(node, iRow, iCol, value, this, _alarmClassObjectEditorModelListener);
				break;
			}
			if (val != null)
			{
				ExecuteUndoableAction(val);
			}
		}
	}

	private void OnAdditionalParameterStructureChanged(AdditionalParameterStructureTreeTableNode node, int iRow, int iCol, object value)
	{
		IAlarmNotifiable selectedAlarmNotifiable = SelectedAlarmNotifiable;
		ICallNotifiable val = (ICallNotifiable)(object)((selectedAlarmNotifiable is ICallNotifiable) ? selectedAlarmNotifiable : null);
		if (AlarmClassObjectToModify != null && val != null)
		{
			AlarmNotificationTreeTableNode[] selectedNodes = SelectedNodes;
			int index = selectedNodes[0].GetIndex(selectedNodes[0]);
			if (3 == iCol)
			{
				IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeAdditionalParameterStructureTreeTableNodeAction(node, iRow, index, value, this, _alarmClassObjectEditorModelListener);
				ExecuteUndoableAction(undoableAction);
			}
		}
	}
}
