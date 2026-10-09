#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.MethodObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class Adapter : IAdapter, IAdapterSafetyObjectType, IAdapterObjectUpdateEvents, IAdapterInputAssistant, IAdapterColors, IAdapterSafetyOperand, IAdapterAutodeclare, IAdapterUpdate, IAdapterExceptions, IAdapterDebugBehavior, IAdapterAppearance, IAdapterOnlineHelp, IAdapterStandardCommands, IAdapterEditBehavior, IAdapterClipboardFormat, IAdapterMonitoring, IAdapterVisibility, IAdapterSafetyChange, IAdapterEditorState, IAdapterCommands, IAdapterSTSnippets, IAdapterUpdateSpecificBehavior, IAdapterPaint, IAdapterVanguard, IAdapterLocalization
{
	private int _nProjectHandle;

	private Guid _guidObj;

	private NWLEditor _editor;

	private IEditor _pouEditor;

	private INWLImplementationObjectProvider _implObjProvider;

	private IMetaObject _localizedObject;

	private bool _bLocalizationActive;

	private INWLImplementationObject _neutralImplObj;

	private NetworkEventHandler _nweh;

	private IBP[] _breakPoints;

	private bool _bAllLibsLoaded;

	private INWLImplementationObject ImplementationObject
	{
		get
		{
			if (((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(_nProjectHandle, _guidObj))
			{
				IObject @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nProjectHandle, _guidObj).Object;
				Debug.Assert(@object != null);
				return _implObjProvider.GetNWLImplementationObject(@object);
			}
			return null;
		}
	}

	public bool IsSafetyBasicPOUObject => false;

	public bool IsSafetyExtendedPOUObject => false;

	public bool IsSafetyExternalPOUObject => false;

	public Operator[] InputAssistantTypes => (Operator[])(object)new Operator[4]
	{
		(Operator)88,
		(Operator)119,
		(Operator)118,
		(Operator)60
	};

	public IFBDImplementationKeywordsInputAssistantCategory InputAssistantKeywordsCategory => APEnvironment.CreateFBDImplementationKeywordsInputAssistantCategory();

	public IConversionOperatorsInputAssistantCategory InputAssistantConversionOperatorsCategory => APEnvironment.CreateConversionOperatorsInputAssistantCategory();

	public bool InputAssistantEnableWithNamespace => true;

	public bool InputAssistantAddPOUsCategory => true;

	public bool InputAssistantShowAddressColumn => true;

	public bool InputAssistantSeparateLocalAndGlobalVars => false;

	public AcceptSignatureEventHandler InputAssistantCallbackSignatureOnlyLocal => null;

	public AcceptVariableEventHandler InputAssistantCallbackVariableOnlyLocal => null;

	public AcceptSignatureEventHandler InputAssistantCallbackSignatureOnlyGlobal => null;

	public bool InputAssistantUseKeywordsInVariables => true;

	public Color ColorAdded => Color.Green;

	public Color ColorChanged => Color.Red;

	public Color ColorDeleted => Color.Blue;

	public Color ColorInserted => Color.Green;

	public Icon EditorIcon
	{
		get
		{
			IMetaObject objectToRead = _pouEditor.GetObjectToRead();
			if (objectToRead != null)
			{
				switch (_implObjProvider.GetNWLImplementationObject(objectToRead.Object).DefaultViewMode)
				{
				case "Fbd":
					if (objectToRead.Object is IActionObject)
					{
						return Icons.NWLActionSmall;
					}
					if (objectToRead.Object is IPOUMethodObject)
					{
						return Icons.NWLMethodSmall;
					}
					if (objectToRead.Object is ITransitionObject)
					{
						return Icons.NWLTransitionSmall;
					}
					if (objectToRead.Object is IPropertyAccessorObject)
					{
						return Icons.NWLPropertySmall;
					}
					return Icons.NWLSmall;
				case "Ld":
					if (objectToRead.Object is IActionObject)
					{
						return Icons.LDActionSmall;
					}
					if (objectToRead.Object is IPOUMethodObject)
					{
						return Icons.LDMethodSmall;
					}
					if (objectToRead.Object is ITransitionObject)
					{
						return Icons.LDTransitionSmall;
					}
					if (objectToRead.Object is IPropertyAccessorObject)
					{
						return Icons.LDPropertySmall;
					}
					return Icons.LDSmall;
				case "Il":
					if (objectToRead.Object is IActionObject)
					{
						return Icons.ILActionSmall;
					}
					if (objectToRead.Object is IPOUMethodObject)
					{
						return Icons.ILMethodSmall;
					}
					if (objectToRead.Object is ITransitionObject)
					{
						return Icons.ILTransitionSmall;
					}
					if (objectToRead.Object is IPropertyAccessorObject)
					{
						return Icons.ILPropertySmall;
					}
					return Icons.ILSmall;
				}
			}
			return Icons.NWLSmall;
		}
	}

	public string ClipboardNetworkList => "NWL_NetworkList";

	public string ClipboardNetwork => "NWL_Network";

	public string ClipboardTree => "NWL_Tree";

	public string ClipboardTreeInLine => "NWL_TreeInline";

	public string ClipboardOperand => "NWL_Operand";

	private bool IsSmallPOU
	{
		get
		{
			int num = -1;
			INWLImplementationObject implementationObject = ImplementationObject;
			if (implementationObject != null && implementationObject.NetworkList != null)
			{
				num = implementationObject.NetworkList.Length;
			}
			return num <= 20;
		}
	}

	public bool AllLibrariesLoaded
	{
		get
		{
			return _bAllLibsLoaded;
		}
		set
		{
			_bAllLibsLoaded = value;
		}
	}

	public bool IsLocalizationActive => _bLocalizationActive;

	public void Initialize(NWLEditor editor, object pouEditor, object implObjProvider)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Expected O, but got Unknown
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Expected O, but got Unknown
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Expected O, but got Unknown
		_editor = editor;
		_pouEditor = (IEditor)pouEditor;
		_implObjProvider = (INWLImplementationObjectProvider)implObjProvider;
		_nProjectHandle = _pouEditor.ProjectHandle;
		_guidObj = _pouEditor.ObjectGuid;
		_nweh = new NetworkEventHandler(editor.OnObjectChanged);
	}

	public object GetImplementationObject(bool bToModify)
	{
		IMetaObject val = null;
		if (!_bLocalizationActive)
		{
			val = ((!bToModify) ? _pouEditor.GetObjectToRead() : _pouEditor.GetObjectToModify());
		}
		else
		{
			if (bToModify)
			{
				return null;
			}
			val = _localizedObject;
		}
		INWLImplementationObject val2 = ((val != null) ? _implObjProvider.GetNWLImplementationObject(val.Object) : null);
		if (bToModify && val2 != null)
		{
			val2.Changed -= _nweh;
			val2.Changed += _nweh;
		}
		return val2;
	}

	public object CreateNWLImplementationObject()
	{
		return APEnvironment.CreateNWLImplementationObject();
	}

	public void Save(bool bCommit)
	{
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e3: Expected O, but got Unknown
		IMetaObject objectToRead = _pouEditor.GetObjectToRead();
		long nPosition = 0L;
		int nLength = 0;
		bool flag = false;
		_editor.GetSelection(out nPosition, out nLength);
		if (nPosition > 0)
		{
			PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
			foreach (GfxCell cell in _editor.GfxEdControl.Cells)
			{
				GfxCell gfxCell = FindCell(nPositionId, cell);
				if (gfxCell != null && gfxCell is NWLTextCell && ((NWLTextCell)gfxCell).IsInEditMode && !(gfxCell is NWLSTSnippetCell))
				{
					if (_editor.GfxEdControl.Focused)
					{
						flag = true;
					}
					_editor.GeneralActionsBeforeCommand();
				}
			}
		}
		if (objectToRead != null && objectToRead.IsToModify)
		{
			ImplementationObject.Changed -= new NetworkEventHandler(_editor.OnObjectChanged);
		}
		if (flag)
		{
			_editor.Select(nPosition, nLength, bAlwaysBeginEdit: true);
		}
	}

	public void AttachObjectUpdateEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Expected O, but got Unknown
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectModified);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectRemoved += new ObjectRemovedEventHandler(OnObjectRemoved);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectAdded += new ObjectEventHandler(OnObjectAdded);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectMoved += new ObjectMovedEventHandler(OnObjectMoved);
	}

	public void DetachObjectUpdateEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Expected O, but got Unknown
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified -= new ObjectModifiedEventHandler(OnObjectModified);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectRemoved -= new ObjectRemovedEventHandler(OnObjectRemoved);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectAdded -= new ObjectEventHandler(OnObjectAdded);
		((IObjectManager)APEnvironment.ObjectMgr).ObjectMoved -= new ObjectMovedEventHandler(OnObjectMoved);
	}

	private void OnObjectMoved(object sender, ObjectMovedEventArgs e)
	{
		_editor.InvalidateSymbols();
	}

	private void OnObjectAdded(object sender, ObjectEventArgs e)
	{
		_editor.InvalidateSymbols();
		_editor.InvalidateToolBoxItems();
	}

	private void OnObjectRemoved(object sender, ObjectRemovedEventArgs e)
	{
		if (e.MetaObject.ObjectGuid != _editor.ObjectGuid)
		{
			_editor.InvalidateSymbols();
			_editor.InvalidateToolBoxItems();
		}
	}

	private void OnObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		_editor.InvalidateSymbols();
	}

	public void SetOperandEmptyPin(IOperand iop, bool value)
	{
	}

	public void SetOperandEmptyPinIfParentIsBox(IOperand iop, bool value, INetwork inw)
	{
	}

	public void SetItemSafe(INWLItem item, bool bSafe)
	{
		if (item is ISafetyNWLItem)
		{
			((ISafetyNWLItem)((item is ISafetyNWLItem) ? item : null)).Safe = bSafe;
		}
	}

	public bool GetItemSafe(INWLItem item)
	{
		if (item is ISafetyNWLItem)
		{
			return ((ISafetyNWLItem)((item is ISafetyNWLItem) ? item : null)).Safe;
		}
		return false;
	}

	public IAutoDeclareService CreateAutoDeclareService()
	{
		return (IAutoDeclareService)(object)APEnvironment.CreateAutoDeclareService();
	}

	public string InvokeAutoDeclare(IAutoDeclareService service, string stContent, bool bInvokedByCommand, string stPreselectedType, string stExpression)
	{
		Debug.Assert(service != null);
		service.Invoke(_nProjectHandle, _guidObj, stExpression, bInvokedByCommand, stPreselectedType);
		return string.Empty;
	}

	public void SaveObjectCopy(INWLImplementationObject implObj)
	{
	}

	public void TriggerUpdate(INWLImplementationObject implObj)
	{
	}

	public void AppendNetworkWithoutUpdate(INWLImplementationObject implObj, INetwork inw)
	{
		implObj.AppendNetwork(inw);
	}

	public void InsertNetworkWithoutUpdate(INWLImplementationObject implObj, int nIndex, INetwork inw)
	{
		implObj.InsertNetwork(nIndex, inw);
	}

	public void RemoveNetworkWithoutUpdate(INWLImplementationObject implObj, int nIndex)
	{
		implObj.RemoveNetwork(nIndex);
	}

	public void InvalidateFBD(INetworkWithIL inwil)
	{
		inwil.FBDValid = false;
	}

	public void InvalidateIL(INetworkWithIL inwil)
	{
		inwil.ILValid = false;
	}

	public void SaveItself(bool bCommit)
	{
		_pouEditor.Save(bCommit);
	}

	public bool PresentationConsistencyCheck(INWLImplementationObject implObj)
	{
		return true;
	}

	public Exception EditorNotInitializedException()
	{
		return new InvalidOperationException("This instance has not been initialized yet.");
	}

	public string GetOnlineHelpKeyword()
	{
		_editor.GetSelection(out var nPosition, out var nLength);
		try
		{
			IMetaObject objectToRead = _editor.GetObjectToRead();
			if (objectToRead != null)
			{
				return objectToRead.Object.GetContentString(ref nPosition, ref nLength, true);
			}
			return null;
		}
		catch
		{
			return null;
		}
	}

	public string GetOnlineHelpUrl()
	{
		return null;
	}

	public bool CanPaste(NWLCurrentSelection curSel)
	{
		//IL_00eb: Unknown result type (might be due to invalid IL or missing references)
		//IL_013b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0141: Invalid comparison between Unknown and I4
		//IL_018c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0192: Invalid comparison between Unknown and I4
		if (curSel.CurrentNetwork != null)
		{
			if (curSel.WorkObject is IBoxTreeDemux)
			{
				return true;
			}
			if (curSel.WorkObject is IBoxTreeBox && (curSel.TypeOfFocusedElement == 158329674399744L || curSel.TypeOfFocusedElement == 140737488355328L))
			{
				return false;
			}
			if (curSel.WorkObject is IBoxTreeTerminator)
			{
				return false;
			}
			bool flag = (curSel.WorkObject == null && (curSel.TypeOfFocusedElement == 35184372088832L || curSel.TypeOfFocusedElement == 17592186044416L)) || curSel.TypeOfFocusedElement == 123145302310912L || (curSel.WorkObject is IOperand && curSel.TypeOfFocusedElement == 0);
			if (Clipboard.ContainsText() && flag)
			{
				return true;
			}
			if (flag || curSel.TypeOfFocusedElement == 140737488355328L || curSel.TypeOfFocusedElement == 158329674399744L)
			{
				return false;
			}
			if ((int)_editor.View == 0 && (Common.IsFormatInClipboard(ClipboardTree) || Common.IsFormatInClipboard(ClipboardNetworkList) || Common.IsFormatInClipboard(ClipboardNetwork) || Common.IsFormatInClipboard(ClipboardTreeInLine) || Common.IsFormatInClipboard(ClipboardOperand)))
			{
				return true;
			}
			if ((int)_editor.View == 1 && (Common.IsFormatInClipboard(ClipboardTree) || Common.IsFormatInClipboard(ClipboardNetworkList) || Common.IsFormatInClipboard(ClipboardNetwork) || Common.IsFormatInClipboard(ClipboardTreeInLine) || Common.IsFormatInClipboard(ClipboardOperand)))
			{
				return true;
			}
			if ((int)_editor.View == 2 && (Common.IsFormatInClipboard(ClipboardNetworkList) || Common.IsFormatInClipboard(ClipboardNetwork) || Common.IsFormatInClipboard("NWL_ILStatements")))
			{
				return true;
			}
		}
		else if (Common.IsFormatInClipboard(ClipboardNetworkList) || Common.IsFormatInClipboard(ClipboardNetwork))
		{
			return true;
		}
		return false;
	}

	public int MainInput(IBoxTreeBox ibtb)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		if (!(ibtb is IBoxTreeBox7) || !((IBoxTreeBox7)ibtb).MainInputIndex.HasValue)
		{
			return 0;
		}
		return ((IBoxTreeBox7)ibtb).MainInputIndex.Value;
	}

	public int SmartDelete(IBoxTreeBox ibtb)
	{
		if (ibtb.BoxType.Length > 3 && ibtb.BoxType.Substring(0, 3) == "SF_")
		{
			IBoxTree[] inputItemList = ibtb.InputItemList;
			IOperand[] list = ibtb.Outputs.List;
			int num = 0;
			for (int i = 0; i < 2 && i < ibtb.InputItemList.Length && i < list.Length && list[i] != null && inputItemList[i] != null; i++)
			{
				num++;
			}
			return num;
		}
		return 0;
	}

	public void AppendOrSetTree(NWLCurrentSelection curSel, IBoxTree ibt)
	{
		curSel.CurrentNetwork.AppendTree(ibt);
	}

	public void ReplaceOrSetTree(NWLCurrentSelection curSel, int nIndex, IBoxTree ibt)
	{
		curSel.CurrentNetwork.InsertTree(curSel.IndexNetworkItem, ibt);
		curSel.CurrentNetwork.RemoveNetworkItem(curSel.IndexNetworkItem + 1);
	}

	public IBoxTreeVisitor CreateTreeModificationProcessor(IModification2 modification, IBoxTree ibtToSkip)
	{
		return null;
	}

	public IBoxTreeVisitor CreateSafetySetter(ISignature signature, IPreCompileContext precom, INetwork inw, int i)
	{
		return (IBoxTreeVisitor)(object)new BoxTreeSafetySetter(signature, precom, inw, i);
	}

	public void AcceptModificationProcessor(IBoxTree ibt, IBoxTreeVisitor processor)
	{
	}

	public void InsertExecuteBox()
	{
		InsertExecuteBoxCommand insertExecuteBoxCommand = new InsertExecuteBoxCommand();
		_editor.InsertSTBox(insertExecuteBoxCommand.CreateBatchArguments());
	}

	public void RepairImplementation()
	{
		INWLImplementationObject implementationObject = ImplementationObject;
		try
		{
			_editor.UndoManager.BeginCompoundAction(string.Empty);
			_editor.GfxEdControl.BeginUpdate();
			for (int i = 0; i < implementationObject.NetworkList.Length; i++)
			{
				implementationObject.GetNetwork(i);
				new BoxTreeRepairer(_editor, i);
			}
		}
		finally
		{
			_editor.GfxEdControl.EndUpdate();
			_editor.UndoManager.EndCompoundAction();
		}
	}

	public bool InOnlineMode(OnlineState onlineState)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		return onlineState.OnlineApplication != Guid.Empty;
	}

	public void GoingOnline()
	{
	}

	public void GoingOffline()
	{
	}

	public void StopMonitoring()
	{
	}

	public void ClearTablesAndUnregister(GfxEdControl gfxEdControl)
	{
	}

	public void ReconnectMonitoringEvent(bool bDisconnectOnly)
	{
	}

	public string MonitorValueToDisplay(IOnlineVarRef onlineVarRef, GfxCell cell, IConverterToIEC converter, ulong ulCurrentCycle, ref bool bMonitoredValueShorten)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		NWLMonitoringTextCell nWLMonitoringTextCell = cell as NWLMonitoringTextCell;
		string empty = string.Empty;
		VarRefState state = onlineVarRef.State;
		if ((int)state == 0)
		{
			bMonitoredValueShorten = true;
			return Common.GetTextDisplay(onlineVarRef.Value, onlineVarRef.Expression.Type, nWLMonitoringTextCell.Online, converter, ref bMonitoredValueShorten);
		}
		return (nWLMonitoringTextCell.RelatedContact != null) ? "" : "???";
	}

	public void AttachBreakpointManagerEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		APEnvironment.BPMgr.BreakpointSet += new BPEventHandler(OnBreakpointSet);
		APEnvironment.BPMgr.BreakpointCleared += new BPEventHandler(OnBreakpointCleared);
		APEnvironment.BPMgr.BreakpointChanged += new BPEventHandler(OnBreakpointChanged);
		APEnvironment.BPMgr.CurrentStatementChanged += OnCurrentStatementChanged;
	}

	public void DetachBreakpointManagerEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		APEnvironment.BPMgr.BreakpointSet -= new BPEventHandler(OnBreakpointSet);
		APEnvironment.BPMgr.BreakpointCleared -= new BPEventHandler(OnBreakpointCleared);
		APEnvironment.BPMgr.BreakpointChanged -= new BPEventHandler(OnBreakpointChanged);
		APEnvironment.BPMgr.CurrentStatementChanged -= OnCurrentStatementChanged;
	}

	private void OnBreakpointSet(object sender, BPEventArgs e)
	{
		ChangeBreakPoint(e.Breakpoint, bValue: true);
	}

	private void OnBreakpointCleared(object sender, BPEventArgs e)
	{
		ChangeBreakPoint(e.Breakpoint, bValue: false);
	}

	private void OnBreakpointChanged(object sender, BPEventArgs e)
	{
		ChangeBreakPoint(e.Breakpoint, bValue: true);
	}

	private void OnCurrentStatementChanged(object sender, EventArgs e)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		int num = default(int);
		Guid guid = default(Guid);
		long nPosition = default(long);
		int num2 = default(int);
		string text = default(string);
		string text2 = default(string);
		int num3 = default(int);
		if (APEnvironment.BPMgr.GetCurrentStatement(_editor.OnlineState.OnlineApplication, ref num, ref guid, ref nPosition, ref num2, ref text, ref text2, ref num3) && num == _nProjectHandle && guid == _guidObj && text == _editor.OnlineState.InstancePath)
		{
			PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
			ChangeExecutionPosition(nPositionId, nPositionOffset);
		}
		else
		{
			ChangeExecutionPosition(-1L, -1);
		}
	}

	private void ChangeBreakPoint(IBP breakpoint, bool bValue)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		if (_editor.OnlineState.OnlineApplication == Guid.Empty || !(breakpoint.ObjectGuid == _guidObj))
		{
			return;
		}
		PositionHelper.SplitPosition(breakpoint.Position, out var nPositionId, out var _);
		nPositionId = NWLElementPosition.GetItemId(nPositionId);
		foreach (GfxCell cell in _editor.GfxEdControl.Cells)
		{
			if (!(cell is NWLNetworkCell { OutCommented: false } nWLNetworkCell) || !(nWLNetworkCell.Tag is long))
			{
				continue;
			}
			long itemId = NWLElementPosition.GetItemId((long)nWLNetworkCell.Tag);
			if (itemId == nPositionId)
			{
				ProcessNetworkBreakpoint(breakpoint, bValue, nWLNetworkCell, itemId);
				nWLNetworkCell.Invalidate();
				break;
			}
			foreach (GfxCell cell2 in cell.Cells)
			{
				if (cell2.Tag is long)
				{
					long itemId2 = NWLElementPosition.GetItemId((long)cell2.Tag);
					if (itemId2 == nPositionId)
					{
						ProcessNetworkBreakpoint(breakpoint, bValue, nWLNetworkCell, itemId2);
						nWLNetworkCell.Invalidate();
						break;
					}
				}
			}
		}
	}

	private void ChangeExecutionPosition(long idPosition, short nPositionOffset)
	{
		//IL_0195: Unknown result type (might be due to invalid IL or missing references)
		//IL_019c: Expected O, but got Unknown
		if (_editor.GfxEdControl == null)
		{
			return;
		}
		if (idPosition == -1 && nPositionOffset == -1)
		{
			foreach (GfxCell cell in _editor.GfxEdControl.Cells)
			{
				if (cell is NWLNetworkCell { HasCurrentExecutionPosition: not false } nWLNetworkCell)
				{
					nWLNetworkCell.HasCurrentExecutionPosition = false;
				}
			}
			return;
		}
		NWLNetworkCell nWLNetworkCell2 = null;
		GfxCell gfxCell = null;
		idPosition = NWLElementPosition.GetItemId(idPosition);
		foreach (GfxCell cell2 in _editor.GfxEdControl.Cells)
		{
			if (!(cell2 is NWLNetworkCell))
			{
				continue;
			}
			bool hasCurrentExecutionPosition = false;
			if (nWLNetworkCell2 != null || gfxCell != null)
			{
				((NWLNetworkCell)cell2).HasCurrentExecutionPosition = false;
				continue;
			}
			if (cell2.Tag is long && NWLElementPosition.GetItemId((long)cell2.Tag) == idPosition)
			{
				nWLNetworkCell2 = (NWLNetworkCell)cell2;
				hasCurrentExecutionPosition = true;
			}
			else
			{
				foreach (GfxCell cell3 in cell2.Cells)
				{
					if (cell3 != null && cell3.Tag is long && NWLElementPosition.GetItemId((long)cell3.Tag) == idPosition)
					{
						hasCurrentExecutionPosition = true;
						nWLNetworkCell2 = (NWLNetworkCell)cell2;
						gfxCell = cell3;
						break;
					}
				}
			}
			((NWLNetworkCell)cell2).HasCurrentExecutionPosition = hasCurrentExecutionPosition;
		}
		if (nWLNetworkCell2 != null)
		{
			INetwork3 val = null;
			INWLItem val2 = null;
			INetwork[] networkList = ImplementationObject.NetworkList;
			for (int i = 0; i < networkList.Length; i++)
			{
				INetwork3 val3 = (INetwork3)networkList[i];
				if (gfxCell == null)
				{
					if (((INWLItem)val3).Id == idPosition)
					{
						val = val3;
						break;
					}
					continue;
				}
				val2 = ((INetwork)val3).GetItemById(idPosition);
				if (val2 != null)
				{
					val = val3;
					break;
				}
			}
			if (val != null)
			{
				Rectangle currentExecutionRectangle = ((val2 != null) ? GetRectangleInNetwork(val, nWLNetworkCell2, val2, nPositionOffset) : GetRectangleInNetworkByCodeOffset((INetwork)(object)val, nWLNetworkCell2, nPositionOffset));
				currentExecutionRectangle.Inflate(-1, -1);
				nWLNetworkCell2.CurrentExecutionRectangle = currentExecutionRectangle;
			}
		}
		foreach (NWLSTSnippetCell item in Common.CollectCells<NWLSTSnippetCell>(_editor.GfxEdControl.Cells))
		{
			if (item.ToggledByUser && item.SnippetControlState == STSnippetControlState.Expanded)
			{
				continue;
			}
			if (item.ToggledByUser && item.SnippetControlState != STSnippetControlState.Expanded)
			{
				item.ToggleSnippetControl();
			}
			else if (Common.IsCellAffectedByPosition(item, idPosition))
			{
				if (item.SnippetControlState == STSnippetControlState.Collapsed)
				{
					item.ToggleSnippetControl();
				}
			}
			else if (item.SnippetControlState == STSnippetControlState.Expanded)
			{
				item.ToggleSnippetControl();
			}
		}
	}

	private void OnApplicationStateChanged(object sender, OnlineEventArgs e)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Invalid comparison between Unknown and I4
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		IOnlineApplication application = APEnvironment.OnlineMgr.GetApplication(e.GuidObject);
		if (application != null)
		{
			if ((application.ApplicationState & 1) == 1)
			{
				ChangeExecutionPosition(-1L, -1);
			}
			if ((int)application.ApplicationState == 0)
			{
				_editor.InvalidateEditorContent(bImmediateUpdate: false);
			}
		}
	}

	public void AttachOnlineManagerEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		APEnvironment.OnlineMgr.ApplicationStateChanged += new ApplicationStateChangedEventHandler(OnApplicationStateChanged);
	}

	public void DetachOnlineManagerEvents()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		APEnvironment.OnlineMgr.ApplicationStateChanged -= new ApplicationStateChangedEventHandler(OnApplicationStateChanged);
	}

	private Rectangle GetRectangleInNetwork(INetwork3 inw, NWLNetworkCell cellNetwork, INWLItem inwlitem, short nPositionOffset)
	{
		Rectangle result = new Rectangle(0, 0, 0, 0);
		if (cellNetwork != null)
		{
			string text = "";
			INWLImplementationObject implementationObject = ImplementationObject;
			if (typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)implementationObject).OwnerObject).GetType()))
			{
				text = ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name;
			}
			string title = ((INetwork)inw).Title;
			((INetwork)inw).Title = "@@@" + text;
			long[] idSetByCodeOffset = inw.GetIdSetByCodeOffset(inwlitem, (int)nPositionOffset);
			((INetwork)inw).Title = title;
			foreach (GfxCell cell in cellNetwork.Cells)
			{
				if (cell.Tag == null || !(cell.Tag is long) || NWLElementPosition.GetPositionType((long)cell.Tag) == 193514046488576L || (!(cell is NWLILTextCell) && cell is NWLTextCell && (cell as NWLTextCell).IsILLine))
				{
					continue;
				}
				long itemId = NWLElementPosition.GetItemId((long)cell.Tag);
				long positionType = NWLElementPosition.GetPositionType((long)cell.Tag);
				for (int i = 0; i < idSetByCodeOffset.Length; i++)
				{
					if (itemId != idSetByCodeOffset[i])
					{
						continue;
					}
					if (result.IsEmpty)
					{
						result = cell.Bounds;
					}
					else
					{
						int num = Math.Min(result.Left, cell.Bounds.Left);
						int num2 = Math.Max(result.Right, cell.Bounds.Right);
						int num3 = Math.Min(result.Top, cell.Bounds.Top);
						int num4 = Math.Max(result.Bottom, cell.Bounds.Bottom);
						result.X = num;
						result.Y = num3;
						result.Width = num2 - num;
						result.Height = num4 - num3;
					}
					if (cell is GfxContainerCell)
					{
						bool flag = false;
						bool flag2 = false;
						bool flag3 = false;
						foreach (GfxCell cell2 in cell.Cells)
						{
							if (cell2 is NWLTextCell && cell.Bounds.Top == result.Top && !flag)
							{
								result.Y--;
								result.Height++;
								flag = true;
							}
							if (cell2 is NWLTextCell && cell.Bounds.Bottom == result.Bottom && !flag3)
							{
								result.Height += 3;
								flag3 = true;
							}
							if (cell2 is NWLMonitoringTextCell && cell.Bounds.Right == result.Right && !flag2)
							{
								result.Width += 5;
								flag2 = true;
							}
						}
					}
					if (cell is NWLBoxCell)
					{
						if (cell.Bounds.Top == result.Top)
						{
							result.Y -= 5;
							result.Height += 5;
						}
						if (cell.Bounds.Bottom == result.Bottom)
						{
							result.Height += 7;
						}
						if (cell.Bounds.Right == result.Right && cell.Bounds.Left == result.Left)
						{
							result.Inflate(7, 0);
						}
					}
					if (cell is NWLILTextCell)
					{
						NWLILTextCell operatorCell = ILHelper.GetOperatorCell((INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null), cell as NWLILTextCell);
						if (operatorCell != null)
						{
							int num5 = Math.Min(result.Left, operatorCell.Bounds.Left);
							int num6 = Math.Max(result.Right, operatorCell.Bounds.Right);
							int num7 = Math.Min(result.Top, operatorCell.Bounds.Top);
							int num8 = Math.Max(result.Bottom, operatorCell.Bounds.Bottom);
							result.X = num5;
							result.Y = num7;
							result.Width = num6 - num5;
							result.Height = num8 - num7;
						}
					}
					if (cell is NWLConnectionCell && positionType == 17592186044416L)
					{
						result.Location = new Point(result.X, result.Y - 9);
						result.Size = new Size(18, 18);
					}
				}
			}
		}
		return result;
	}

	private Rectangle GetRectangleInNetworkByCodeOffset(INetwork inw, NWLNetworkCell cellNetwork, short nPositionOffset)
	{
		Rectangle result = new Rectangle(0, 0, 0, 0);
		if (cellNetwork != null)
		{
			string text = "";
			INWLImplementationObject implementationObject = ImplementationObject;
			if (typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)implementationObject).OwnerObject).GetType()))
			{
				text = ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name;
			}
			string title = inw.Title;
			inw.Title = "@@@" + text;
			long[] idSetByCodeOffset = inw.GetIdSetByCodeOffset((int)nPositionOffset);
			inw.Title = title;
			foreach (GfxCell cell in cellNetwork.Cells)
			{
				if (cell.Tag == null || !(cell.Tag is long) || (!(cell is NWLILTextCell) && cell is NWLTextCell && (cell as NWLTextCell).IsILLine) || NWLElementPosition.GetPositionType((long)cell.Tag) == 193514046488576L)
				{
					continue;
				}
				long itemId = NWLElementPosition.GetItemId((long)cell.Tag);
				for (int i = 0; i < idSetByCodeOffset.Length; i++)
				{
					if (itemId != idSetByCodeOffset[i])
					{
						continue;
					}
					if (result.IsEmpty)
					{
						result = cell.Bounds;
					}
					else
					{
						int num = Math.Min(result.Left, cell.Bounds.Left);
						int num2 = Math.Max(result.Right, cell.Bounds.Right);
						int num3 = Math.Min(result.Top, cell.Bounds.Top);
						int num4 = Math.Max(result.Bottom, cell.Bounds.Bottom);
						result.X = num;
						result.Y = num3;
						result.Width = num2 - num;
						result.Height = num4 - num3;
					}
					if (cell is GfxContainerCell)
					{
						bool flag = false;
						bool flag2 = false;
						bool flag3 = false;
						foreach (GfxCell cell2 in cell.Cells)
						{
							if (cell2 is NWLTextCell && cell.Bounds.Top == result.Top && !flag)
							{
								result.Y--;
								result.Height++;
								flag = true;
							}
							if (cell2 is NWLTextCell && cell.Bounds.Bottom == result.Bottom && !flag3)
							{
								result.Height += 3;
								flag3 = true;
							}
							if (cell2 is NWLMonitoringTextCell && cell.Bounds.Right == result.Right && !flag2)
							{
								result.Width += 5;
								flag2 = true;
							}
						}
					}
					if (cell is NWLBoxCell)
					{
						if (cell.Bounds.Top == result.Top)
						{
							result.Y -= 5;
							result.Height += 5;
						}
						if (cell.Bounds.Bottom == result.Bottom)
						{
							result.Height += 7;
						}
						if (cell.Bounds.Right == result.Right && cell.Bounds.Left == result.Left)
						{
							result.Inflate(7, 0);
						}
					}
					if (cell is NWLILTextCell)
					{
						NWLILTextCell operatorCell = ILHelper.GetOperatorCell((INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null), cell as NWLILTextCell);
						if (operatorCell != null)
						{
							int num5 = Math.Min(result.Left, operatorCell.Bounds.Left);
							int num6 = Math.Max(result.Right, operatorCell.Bounds.Right);
							int num7 = Math.Min(result.Top, operatorCell.Bounds.Top);
							int num8 = Math.Max(result.Bottom, operatorCell.Bounds.Bottom);
							result.X = num5;
							result.Y = num7;
							result.Width = num6 - num5;
							result.Height = num8 - num7;
						}
					}
				}
			}
		}
		return result;
	}

	private void ProcessNetworkBreakpoint(IBP breakpoint, bool bValue, NWLNetworkCell cellNetwork, long id)
	{
		//IL_00b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ba: Expected O, but got Unknown
		PositionHelper.SplitPosition(breakpoint.Position, out var nPositionId, out var nPositionOffset);
		nPositionId = NWLElementPosition.GetItemId(nPositionId);
		if (cellNetwork.BreakPointList.GetBreakpoint(nPositionId) == null)
		{
			cellNetwork.BreakPointList.AddBreakpointRect(nPositionId, new BreakpointRect(default(Rectangle), bEnable: false));
		}
		else if (!bValue)
		{
			cellNetwork.BreakPointList.RemoveBreakpointRect(nPositionId);
		}
		else
		{
			cellNetwork.BreakPointList.GetBreakpoint(nPositionId).Enable = bValue;
		}
		if (bValue && cellNetwork.BreakPointList.GetBreakpoint(nPositionId) != null)
		{
			cellNetwork.BreakPointList.GetBreakpoint(nPositionId).Enable = breakpoint.IsEnabled;
		}
		if (cellNetwork.BreakPointList.GetBreakpoint(nPositionId) == null)
		{
			return;
		}
		INWLItem val = null;
		INetwork[] networkList = ImplementationObject.NetworkList;
		for (int i = 0; i < networkList.Length; i++)
		{
			INetwork3 val2 = (INetwork3)networkList[i];
			val = ((INetwork)val2).GetItemById(id);
			if (val != null)
			{
				Rectangle rectangleInNetwork = GetRectangleInNetwork(val2, cellNetwork, val, nPositionOffset);
				cellNetwork.BreakPointList.GetBreakpoint(nPositionId).Rect = rectangleInNetwork;
				break;
			}
		}
	}

	public void PickBreakpoints(OnlineState onlineState)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		_breakPoints = APEnvironment.BPMgr.GetBreakpoints(onlineState.OnlineApplication, _nProjectHandle, _guidObj, onlineState.InstancePath);
	}

	public void ShowBreakpoint(INetwork inw)
	{
		if (_breakPoints == null)
		{
			return;
		}
		IBP[] breakPoints = _breakPoints;
		foreach (IBP val in breakPoints)
		{
			PositionHelper.SplitPosition(val.Position, out var nPositionId, out var _);
			long itemId = NWLElementPosition.GetItemId(nPositionId);
			if (NWLElementPosition.GetItemId(itemId) == ((INWLItem)inw).Id)
			{
				ChangeBreakPoint(val, bValue: true);
			}
			else if (inw.GetItemById(itemId) != null)
			{
				ChangeBreakPoint(val, bValue: true);
			}
		}
	}

	public void ShowCurrentStatement()
	{
		OnCurrentStatementChanged(null, null);
	}

	public void ShowImplicitReturnPosition(GfxCell cell)
	{
		NWLNetworkCell nWLNetworkCell = cell as NWLNetworkCell;
		long num = default(long);
		int num2 = default(int);
		APEnvironment.BPMgr.GetImplicitReturnPosition(_nProjectHandle, _guidObj, ref num, ref num2);
		nWLNetworkCell.Tag = num;
		if (_breakPoints == null)
		{
			return;
		}
		IBP[] breakPoints = _breakPoints;
		foreach (IBP val in breakPoints)
		{
			if (val.Position == num)
			{
				BreakpointRect breakpoint = nWLNetworkCell.BreakPointList.GetBreakpoint(num);
				if (breakpoint != null)
				{
					breakpoint.Enable = val.IsEnabled;
				}
				break;
			}
		}
	}

	public bool AllowUpdate(bool bViewOpened)
	{
		if (!bViewOpened)
		{
			return IsSmallPOU;
		}
		return true;
	}

	public void VisibilityChanged(bool bVisible)
	{
		_editor.ViewVisibilityChanged(bVisible, IsSmallPOU);
	}

	public void MarkEverythingAsChanged()
	{
	}

	public void ClearChangeMarkings()
	{
	}

	public void ExecuteCommandNegate(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDNEGATE, args);
	}

	public void ExecuteCommandSetReset(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDSETRESET, args);
	}

	public void ExecuteCommandTrigger(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDTRIGGER, args);
	}

	public void ExecuteCommandInsertContact(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACT, args);
	}

	public void ExecuteCommandInsertContactParallel(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACTPARALLEL, args);
	}

	public void ExecuteCommandInsertILLine(params string[] args)
	{
		_editor.ExecuteCommand(Common.GUID_COMMANDINSERTILLINE, args);
	}

	public void ApplyOnlineStateForSTSnippets(OnlineState onlineState, bool bVisible)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		_editor.STSnippetsHelper.ApplyOnlineMode(onlineState, bVisible);
	}

	public bool GetSelectionInSTSnippets(out long nPosition, out int nLength)
	{
		return _editor.STSnippetsHelper.GetSelection(out nPosition, out nLength);
	}

	public void SafetySpecificUpdate(GfxEdControl gfxEdControl, INetwork[] inwl, INetwork[] inwlOld, int xNetworkWidth, int iHeight, bool bMarkEverythingAsChanged)
	{
	}

	public GfxCell CreateNetworkCell(GfxEdControl gfxEdControl, INetwork[] inwl, INetwork[] inwlOld, int i, int iNetwork, NetworkOperation nwop, int iHeight, int xNetworkWidth, ref int y)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_007d: Expected I4, but got Unknown
		int num = 8;
		INetwork val = inwl[i];
		NWLNetworkCell nWLNetworkCell = null;
		if (iNetwork != -1 && (int)nwop != 0)
		{
			if (i < gfxEdControl.Cells.Count)
			{
				nWLNetworkCell = gfxEdControl.Cells[i] as NWLNetworkCell;
				nWLNetworkCell.Location = new Point(0, y);
				nWLNetworkCell.Number = i + 1;
			}
			if (iNetwork != i)
			{
				y += nWLNetworkCell.Height;
				return null;
			}
			switch (nwop - 1)
			{
			case 2:
				nWLNetworkCell.Cells.Clear();
				nWLNetworkCell.EmptyNetwork = val.NetworkItemCount == 0;
				break;
			case 1:
				gfxEdControl.Cells.RemoveAt(i);
				nWLNetworkCell = gfxEdControl.Cells[i] as NWLNetworkCell;
				nWLNetworkCell.Location = new Point(0, y);
				nWLNetworkCell.Number = i + 1;
				y += nWLNetworkCell.Height;
				return null;
			case 0:
				nWLNetworkCell = new NWLNetworkCell(((INWLItem)val).Id);
				nWLNetworkCell.Bounds = new Rectangle(0, y, xNetworkWidth, iHeight * num);
				nWLNetworkCell.Number = i + 1;
				nWLNetworkCell.Attributes = Attrs.Network;
				nWLNetworkCell.EmptyNetwork = val.NetworkItemCount == 0;
				gfxEdControl.Cells.Insert(i, nWLNetworkCell);
				break;
			}
		}
		else
		{
			nWLNetworkCell = new NWLNetworkCell(((INWLItem)val).Id);
			nWLNetworkCell.Bounds = new Rectangle(0, y, xNetworkWidth, iHeight * num);
			nWLNetworkCell.Number = i + 1;
			nWLNetworkCell.EmptyNetwork = val.NetworkItemCount == 0;
			gfxEdControl.Cells.Add(nWLNetworkCell);
		}
		nWLNetworkCell.Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 0L);
		return nWLNetworkCell;
	}

	public GfxCell FindCell(long nIdToFind, GfxCell cell)
	{
		if (cell != null)
		{
			if (cell.Tag is long)
			{
				long num = (long)cell.Tag;
				if (num == nIdToFind)
				{
					return cell;
				}
				NWLElementPosition.Split(num, out var idElement, out var positionType);
				if (positionType == 17592186044416L && idElement == nIdToFind)
				{
					return cell;
				}
				if (cell is NWLMainConnectorCell && idElement == nIdToFind)
				{
					return cell;
				}
				if (cell is NWLExecutionControlCell && idElement == NWLElementPosition.GetItemId(nIdToFind))
				{
					return cell;
				}
				if (cell is NWLSTSnippetCell && Common.IsCellAffectedByPosition(cell as NWLSTSnippetCell, nIdToFind))
				{
					return cell;
				}
			}
			else if (cell is AbstractNWLCell && (cell as AbstractNWLCell).GetItemId == nIdToFind)
			{
				return cell;
			}
			GfxCellCollection cells = cell.Cells;
			for (int i = 0; i < cells.Count; i++)
			{
				GfxCell gfxCell = FindCell(nIdToFind, cells[i]);
				if (gfxCell != null)
				{
					return gfxCell;
				}
			}
		}
		return null;
	}

	public string BuildCommentString(string stSource, int iFixedOperandWidth, int iMaxLines)
	{
		if (stSource == null)
		{
			stSource = string.Empty;
		}
		if (iFixedOperandWidth == -1)
		{
			return stSource;
		}
		string text = "";
		string text2 = "\r\n";
		int num = 0;
		int num2 = 0;
		int num3 = 0;
		while (num2 < stSource.Length && num > -1)
		{
			num = stSource.IndexOf(text2, num2);
			if (++num3 > iMaxLines - 1 || num == -1)
			{
				break;
			}
			num2 = num + text2.Length;
		}
		if (num == -1)
		{
			num = stSource.Length;
		}
		text = stSource.Substring(0, num);
		if (iMaxLines == 0)
		{
			text = string.Empty;
			num3 = 0;
		}
		else if (string.IsNullOrEmpty(text))
		{
			text = " ";
			num3 = 1;
		}
		for (int i = num3; i < iMaxLines; i++)
		{
			text = text + text2 + " ";
		}
		return text;
	}

	public bool PaintBoxSafe(IBoxTreeBox ibtb)
	{
		IParamList inputParams = ibtb.InputParams;
		IParamList outputParams = ibtb.OutputParams;
		bool flag = false;
		bool flag2 = false;
		for (int i = 0; i < ibtb.InputItemList.Length; i++)
		{
			string text = string.Empty;
			if (i < inputParams.Names.Length)
			{
				text = inputParams.Types[i];
			}
			if (text.Equals("SAFEBOOL", StringComparison.OrdinalIgnoreCase))
			{
				flag = true;
			}
		}
		for (int j = 0; j < ibtb.Outputs.List.Length; j++)
		{
			string text2 = string.Empty;
			if (j < outputParams.Names.Length)
			{
				text2 = outputParams.Types[j];
			}
			if (text2.Equals("SAFEBOOL", StringComparison.OrdinalIgnoreCase))
			{
				flag2 = true;
			}
		}
		return flag && flag2;
	}

	public bool IsIBoxTreeBox8(IBoxTreeBox ibtb)
	{
		return ibtb is IBoxTreeBox8;
	}

	public bool ContainsExtensibleInputs(IBoxTreeBox ibtb)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (ibtb is IBoxTreeBox8)
		{
			return ((IBoxTreeBox8)ibtb).ContainsExtensibleInputs;
		}
		return false;
	}

	public void SetContainsExtensibleInputs(IBoxTreeBox ibtb, bool bValue)
	{
		if (ibtb is IBoxTreeBox8)
		{
			((IBoxTreeBox8)((ibtb is IBoxTreeBox8) ? ibtb : null)).ContainsExtensibleInputs = bValue;
		}
	}

	public bool ProvidesSTSnippet(IBoxTreeBox ibtb)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (ibtb is IBoxTreeBox8)
		{
			return ((IBoxTreeBox8)ibtb).ProvidesSTSnippet;
		}
		return false;
	}

	public void SetProvidesSTSnippet(IBoxTreeBox ibtb, bool bValue)
	{
		if (ibtb is IBoxTreeBox8)
		{
			((IBoxTreeBox8)((ibtb is IBoxTreeBox8) ? ibtb : null)).ProvidesSTSnippet = bValue;
		}
	}

	public bool IsIFlags3(IFlags flags)
	{
		return flags is IFlags3;
	}

	public bool FlagExtensible(IFlags flags)
	{
		if (flags is IFlags3)
		{
			return ((IFlags3)((flags is IFlags3) ? flags : null)).Extensible;
		}
		return false;
	}

	public void SetFlagExtensible(IFlags flags, bool bValue)
	{
		if (flags is IFlags3)
		{
			((IFlags3)((flags is IFlags3) ? flags : null)).Extensible = bValue;
		}
	}

	public void SetLocalizedObject(IMetaObject obj, bool bLocalizationActive)
	{
		_localizedObject = obj;
		_bLocalizationActive = bLocalizationActive;
		_neutralImplObj = null;
	}

	public void SelectInSTSnippets(long nPosition, int nLength)
	{
		_editor.STSnippetsHelper.Select(nPosition, nLength);
	}

	public void RegisterSTControl(object cell)
	{
		_editor.STSnippetsHelper.RegisterSTSnippetControl(cell as NWLSTSnippetCell);
	}

	public void ReplaceInSTSnippets(long nId, long nPosition, int nLength, string stReplacement)
	{
		try
		{
			_editor.STSnippetsHelper.ReplaceInSTSnippets(nId, nPosition, nLength, stReplacement);
		}
		catch
		{
		}
	}

	public void UnregisterSTControl(object cell)
	{
		_editor.STSnippetsHelper.UnregisterSTSnippetControl(cell);
	}

	private object GetNeutralImplementationObject()
	{
		if (_implObjProvider == null || !_bLocalizationActive)
		{
			return null;
		}
		try
		{
			if (_neutralImplObj != null)
			{
				return _neutralImplObj;
			}
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_editor.ProjectHandle, _editor.ObjectGuid);
			if (objectToRead != null)
			{
				_neutralImplObj = _implObjProvider.GetNWLImplementationObject(objectToRead.Object);
				return _neutralImplObj;
			}
			return null;
		}
		catch
		{
		}
		return null;
	}

	public string GetNeutralString(object item, string stLocalizedString)
	{
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		ref INWLImplementationObject neutralImplObj = ref _neutralImplObj;
		object neutralImplementationObject = GetNeutralImplementationObject();
		neutralImplObj = (INWLImplementationObject)((neutralImplementationObject is INWLImplementationObject) ? neutralImplementationObject : null);
		if (_neutralImplObj == null || !_bLocalizationActive || !(item is INWLItem))
		{
			return stLocalizedString;
		}
		string result = stLocalizedString;
		INWLItem val = (INWLItem)((item is INWLItem) ? item : null);
		INetwork[] networkList = _neutralImplObj.NetworkList;
		for (int i = 0; i < networkList.Length; i++)
		{
			INWLItem itemById = networkList[i].GetItemById(val.Id);
			if (itemById is IOperand)
			{
				result = ((IOperand)itemById).OperandExpr;
			}
			else if (itemById is IBoxTreeBox)
			{
				result = ((IBoxTreeBox)itemById).BoxType;
			}
		}
		return result;
	}

	public string GetNeutralActionName()
	{
		if (_neutralImplObj != null && typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)_neutralImplObj).OwnerObject).GetType()))
		{
			return ((IEmbeddedObject)_neutralImplObj).OwnerObject.MetaObject.Name;
		}
		return null;
	}

	public bool IsComment(long nPositionCombined, string stText)
	{
		PositionHelper.SplitPosition(nPositionCombined, out var nPositionId, out var _);
		long itemId = NWLElementPosition.GetItemId(nPositionId);
		INWLImplementationObject implementationObject = _editor.GetImplementationObject(bToModify: false);
		for (int i = 0; i < implementationObject.NetworkList.Length; i++)
		{
			INetwork val = implementationObject.NetworkList[i];
			if (val == null)
			{
				continue;
			}
			INWLItem itemById = val.GetItemById(itemId);
			if (itemById is INetwork)
			{
				INetwork val2 = (INetwork)(object)((itemById is INetwork) ? itemById : null);
				if (val2.Comment.Trim().Equals(stText.Trim(), StringComparison.InvariantCultureIgnoreCase))
				{
					return true;
				}
				if (val2.Title.Trim().Equals(stText.Trim(), StringComparison.InvariantCultureIgnoreCase))
				{
					return true;
				}
			}
			else if (itemById is IOperand && ((IOperand)((itemById is IOperand) ? itemById : null)).Comment.Trim().Equals(stText.Trim(), StringComparison.InvariantCultureIgnoreCase))
			{
				return true;
			}
		}
		return false;
	}
}
