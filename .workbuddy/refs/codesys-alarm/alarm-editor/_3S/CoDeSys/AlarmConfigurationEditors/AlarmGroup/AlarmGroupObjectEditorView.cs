using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

[TypeGuid("{9EE9D364-7C51-4153-ABD5-BD9A0C9B29ED}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_alarm_group.htm")]
[AssociatedOnlineHelpTopic("CoDeSys.chm::/alarm_groups_editor.htm")]
public class AlarmGroupObjectEditorView : AlarmObjectEditorView, IEditorView, IView, IAlarmGroupObjectEditorModelListener, IAlarmObjectEditorModelListener
{
	private IAlarmGroupObjectEditorViewListener _alarmGroupObjectEditorViewListener;

	private IEditor _alarmGroupObjectEditor;

	private bool _bFromController;

	private Dictionary<SubObject, IObservationType> _mapSubObjectToIObservationType = new Dictionary<SubObject, IObservationType>();

	private int _iFocussedTableColumnIndex;

	private Dictionary<AcknowledgeMethod, Bitmap> _mapAcknowledgeMethodBitmaps = new Dictionary<AcknowledgeMethod, Bitmap>();

	private SplitContainer _splitContainer;

	private SingleLineIECTextEditorControl _deactivationControl;

	private Label _lbDeactivation;

	private ColumnWidthPreservingTreeTable _tblAlarms;

	private Label _lbTextlist;

	private IconComboBox _cmbArchiving;

	private Label _lbArchiving;

	private IconComboBox _cmbTextlist;

	private ErrorProvider _errorProvider;

	private static Dictionary<AcknowledgeMethod, string> s_mapAcknowledgeMethodBitmapNames;

	private Panel _panelAll;

	private ImageTooltip _toolTip1;

	private GroupBox _gbDetails;

	private AreaDetailView _areaDetailView;

	private ChangeDetailView _changeDetailView;

	private DigitalDetailView _digitalDetailView;

	private HysteresisDetailView _hysteresisDetailView;

	private IContainer components;

	internal int FocussedTableColumnIndex => _iFocussedTableColumnIndex;

	public IEditor Editor => _alarmGroupObjectEditor;

	public Icon LargeIcon => SmallIcon;

	public string Description => _alarmGroupObjectEditorViewListener.Description;

	public string Caption => _alarmGroupObjectEditorViewListener.Caption;

	public Icon SmallIcon => Utils.GetIcon("AlarmGroupSmall");

	static AlarmGroupObjectEditorView()
	{
		s_mapAcknowledgeMethodBitmapNames = new Dictionary<AcknowledgeMethod, string>();
		s_mapAcknowledgeMethodBitmapNames = new Dictionary<AcknowledgeMethod, string>();
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)1, "ACK_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)6, "ACK_REP_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)7, "ACK_REP_ACK_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)2, "REP_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)3, "REP_ACK_tooltip.png");
	}

	public AlarmGroupObjectEditorView()
	{
		AlarmGroupObjectEditorController alarmGroupObjectEditorViewListener = (AlarmGroupObjectEditorController)(object)(_alarmGroupObjectEditor = (IEditor)(_alarmGroupObjectEditorViewListener = (IAlarmGroupObjectEditorViewListener)(base.AlarmObjectEditorViewListener = new AlarmGroupObjectEditorController(this))));
		InitializeComponent();
		_areaDetailView.Visible = false;
		_changeDetailView.Visible = false;
		_digitalDetailView.Visible = false;
		_hysteresisDetailView.Visible = false;
		_areaDetailView.AlarmGroupObjectEditorViewListener = alarmGroupObjectEditorViewListener;
		_changeDetailView.AlarmGroupObjectEditorViewListener = alarmGroupObjectEditorViewListener;
		_digitalDetailView.AlarmGroupObjectEditorViewListener = alarmGroupObjectEditorViewListener;
		_hysteresisDetailView.AlarmGroupObjectEditorViewListener = alarmGroupObjectEditorViewListener;
		base.EnabledChanged += AlarmGroupObjectEditorView_EnabledChanged;
		ActivateTreeTableViewContextMenu(_tblAlarms);
		_toolTip1 = new ImageTooltip();
		_bFromController = true;
		try
		{
			int alarmGroupSplitterPosition = LocalOptions.Instance.GetAlarmGroupSplitterPosition(200);
			_splitContainer.SplitterDistance = alarmGroupSplitterPosition;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal AlarmGroupObjectEditorController GetController()
	{
		return _alarmGroupObjectEditorViewListener as AlarmGroupObjectEditorController;
	}

	private void AlarmGroupObjectEditorView_EnabledChanged(object sender, EventArgs e)
	{
		if (base.Enabled)
		{
			_tblAlarms.BackColor = Color.White;
		}
		else
		{
			_tblAlarms.BackColor = AlarmObjectEditorView.DISABLED_TABLE_BACKGROUND_COLOR;
		}
	}

	protected override void Select(long nPosition, int nLength, long lPositionId, short sPositionOffset)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Invalid comparison between I4 and Unknown
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int iRowIdentifier = -1;
		byte b = byte.MaxValue;
		((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).DetermineEditorPosition((EditorPosition)nPosition, ref val, ref iRowIdentifier, ref b);
		if (3 == (int)val)
		{
			int num = FindRow(iRowIdentifier);
			if (0 <= num)
			{
				int[] selection = new int[1] { num };
				_alarmGroupObjectEditorViewListener.SelectedAlarmsChanged(selection);
				SetFocus((EditorPosition)nPosition, sPositionOffset, nLength);
				EditorPosition val2 = (EditorPosition)(lPositionId & 0xFF);
				if ((int)val2 != 0)
				{
					SetFocus(val2, sPositionOffset, nLength);
				}
				return;
			}
		}
		SetFocus((EditorPosition)lPositionId, sPositionOffset, nLength);
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		return _alarmGroupObjectEditorViewListener.CanExecuteStandardCommand(commandGuid);
	}

	public void ExecuteStandardCommand(Guid commandGuid)
	{
		_alarmGroupObjectEditorViewListener.ExecuteStandardCommand(commandGuid);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	public override bool Equals(object obj)
	{
		AlarmGroupObjectEditorView alarmGroupObjectEditorView = obj as AlarmGroupObjectEditorView;
		bool result = false;
		if (alarmGroupObjectEditorView != null)
		{
			result = _alarmGroupObjectEditorViewListener.Equals(alarmGroupObjectEditorView._alarmGroupObjectEditorViewListener);
		}
		return result;
	}

	public override int GetHashCode()
	{
		return _alarmGroupObjectEditorViewListener.GetHashCode();
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.AlarmGroupObjectEditorView));
		this._panelAll = new System.Windows.Forms.Panel();
		this._splitContainer = new System.Windows.Forms.SplitContainer();
		this._cmbTextlist = new _3S.CoDeSys.Controls.Controls.IconComboBox();
		this._deactivationControl = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._lbDeactivation = new System.Windows.Forms.Label();
		this._tblAlarms = new _3S.CoDeSys.AlarmConfigurationEditors.Common.ColumnWidthPreservingTreeTable();
		this._lbTextlist = new System.Windows.Forms.Label();
		this._cmbArchiving = new _3S.CoDeSys.Controls.Controls.IconComboBox();
		this._lbArchiving = new System.Windows.Forms.Label();
		this._gbDetails = new System.Windows.Forms.GroupBox();
		this._changeDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.ChangeDetailView();
		this._hysteresisDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.HysteresisDetailView();
		this._digitalDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.DigitalDetailView();
		this._areaDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.AreaDetailView();
		this._errorProvider = new System.Windows.Forms.ErrorProvider(this.components);
		this._panelAll.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._splitContainer).BeginInit();
		this._splitContainer.Panel1.SuspendLayout();
		this._splitContainer.Panel2.SuspendLayout();
		this._splitContainer.SuspendLayout();
		this._gbDetails.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).BeginInit();
		base.SuspendLayout();
		resources.ApplyResources(this._panelAll, "_panelAll");
		this._panelAll.Controls.Add(this._splitContainer);
		this._panelAll.Name = "_panelAll";
		resources.ApplyResources(this._splitContainer, "_splitContainer");
		this._splitContainer.Name = "_splitContainer";
		this._splitContainer.Panel1.Controls.Add(this._cmbTextlist);
		this._splitContainer.Panel1.Controls.Add(this._deactivationControl);
		this._splitContainer.Panel1.Controls.Add(this._lbDeactivation);
		this._splitContainer.Panel1.Controls.Add(this._tblAlarms);
		this._splitContainer.Panel1.Controls.Add(this._lbTextlist);
		this._splitContainer.Panel1.Controls.Add(this._cmbArchiving);
		this._splitContainer.Panel1.Controls.Add(this._lbArchiving);
		this._splitContainer.Panel1.Resize += new System.EventHandler(_splitContainer_Panel1_Resize);
		this._splitContainer.Panel2.Controls.Add(this._gbDetails);
		this._splitContainer.SplitterMoved += new System.Windows.Forms.SplitterEventHandler(_splitContainer_SplitterMoved);
		this._cmbTextlist.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawFixed;
		this._cmbTextlist.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbTextlist.FormattingEnabled = true;
		this._errorProvider.SetIconPadding(this._cmbTextlist, (int)resources.GetObject("_cmbTextlist.IconPadding"));
		resources.ApplyResources(this._cmbTextlist, "_cmbTextlist");
		this._cmbTextlist.Name = "_cmbTextlist";
		this._cmbTextlist.SelectedIndexChanged += new System.EventHandler(_cmbTextlist_SelectedIndexChanged);
		resources.ApplyResources(this._deactivationControl, "_deactivationControl");
		this._deactivationControl.Name = "_deactivationControl";
		resources.ApplyResources(this._lbDeactivation, "_lbDeactivation");
		this._lbDeactivation.Name = "_lbDeactivation";
		resources.ApplyResources(this._tblAlarms, "_tblAlarms");
		this._tblAlarms.BackColor = System.Drawing.SystemColors.Window;
		this._tblAlarms.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._tblAlarms.DoNotShrinkColumnsAutomatically = false;
		this._tblAlarms.ForceFocusOnClick = false;
		this._tblAlarms.GridLines = true;
		this._tblAlarms.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Clickable;
		this._tblAlarms.HideSelection = false;
		this._errorProvider.SetIconPadding(this._tblAlarms, (int)resources.GetObject("_tblAlarms.IconPadding"));
		this._tblAlarms.ImmediateEdit = true;
		this._tblAlarms.Indent = 20;
		this._tblAlarms.KeepColumnWidthsAdjusted = true;
		this._tblAlarms.Model = null;
		this._tblAlarms.MultiSelect = true;
		this._tblAlarms.Name = "_tblAlarms";
		this._tblAlarms.OpenEditOnDblClk = true;
		this._tblAlarms.ReadOnly = false;
		this._tblAlarms.Scrollable = true;
		this._tblAlarms.ShowLines = false;
		this._tblAlarms.ShowPlusMinus = false;
		this._tblAlarms.ShowRootLines = false;
		this._tblAlarms.ColumnClick += new System.Windows.Forms.ColumnClickEventHandler(OnColumnClicked);
		this._tblAlarms.SelectionChanged += new System.EventHandler(_tblAlarms_SelectionChanged);
		resources.ApplyResources(this._lbTextlist, "_lbTextlist");
		this._lbTextlist.Name = "_lbTextlist";
		this._cmbArchiving.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawFixed;
		this._cmbArchiving.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbArchiving.FormattingEnabled = true;
		this._errorProvider.SetIconPadding(this._cmbArchiving, (int)resources.GetObject("_cmbArchiving.IconPadding"));
		resources.ApplyResources(this._cmbArchiving, "_cmbArchiving");
		this._cmbArchiving.Name = "_cmbArchiving";
		this._cmbArchiving.SelectedIndexChanged += new System.EventHandler(_cmbArchiving_SelectedIndexChanged);
		resources.ApplyResources(this._lbArchiving, "_lbArchiving");
		this._lbArchiving.Name = "_lbArchiving";
		resources.ApplyResources(this._gbDetails, "_gbDetails");
		this._gbDetails.Controls.Add(this._changeDetailView);
		this._gbDetails.Controls.Add(this._hysteresisDetailView);
		this._gbDetails.Controls.Add(this._digitalDetailView);
		this._gbDetails.Controls.Add(this._areaDetailView);
		this._gbDetails.Name = "_gbDetails";
		this._gbDetails.TabStop = false;
		resources.ApplyResources(this._changeDetailView, "_changeDetailView");
		this._changeDetailView.Name = "_changeDetailView";
		resources.ApplyResources(this._hysteresisDetailView, "_hysteresisDetailView");
		this._hysteresisDetailView.Name = "_hysteresisDetailView";
		resources.ApplyResources(this._digitalDetailView, "_digitalDetailView");
		this._digitalDetailView.Name = "_digitalDetailView";
		resources.ApplyResources(this._areaDetailView, "_areaDetailView");
		this._areaDetailView.Name = "_areaDetailView";
		this._errorProvider.BlinkStyle = System.Windows.Forms.ErrorBlinkStyle.NeverBlink;
		this._errorProvider.ContainerControl = this;
		base.Controls.Add(this._panelAll);
		resources.ApplyResources(this, "$this");
		base.Name = "AlarmGroupObjectEditorView";
		this._panelAll.ResumeLayout(false);
		this._splitContainer.Panel1.ResumeLayout(false);
		this._splitContainer.Panel1.PerformLayout();
		this._splitContainer.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._splitContainer).EndInit();
		this._splitContainer.ResumeLayout(false);
		this._gbDetails.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._errorProvider).EndInit();
		base.ResumeLayout(false);
	}

	private void OnColumnClicked(object sender, ColumnClickEventArgs e)
	{
		_alarmGroupObjectEditorViewListener.SortingChanged(e.Column);
	}

	private void _tbDeactivation_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.DeactivationChanged(_deactivationControl.Text);
		}
	}

	private void _tblAlarms_SelectionChanged(object sender, EventArgs e)
	{
		AlarmTreeTableModel alarmTreeTableModel = (AlarmTreeTableModel)_tblAlarms.Model;
		TreeTableViewNode[] array = new TreeTableViewNode[_tblAlarms.SelectedNodes.Count];
		_tblAlarms.SelectedNodes.CopyTo(array, 0);
		_iFocussedTableColumnIndex = -1;
		if (array != null && array.Length != 0)
		{
			_tblAlarms.GetFocusedNode(out _iFocussedTableColumnIndex);
		}
		List<int> list = new List<int>();
		TreeTableViewNode[] array2 = array;
		foreach (TreeTableViewNode viewNode in array2)
		{
			AlarmTreeTableNode node = (AlarmTreeTableNode)_tblAlarms.GetModelNode(viewNode);
			list.Add(alarmTreeTableModel.Sentinel.GetIndex(node));
		}
		int[] selection = list.ToArray();
		_alarmGroupObjectEditorViewListener.SelectedAlarmsChanged(selection);
	}

	private void _cmbArchiving_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _cmbArchiving.SelectedItem is IconComboBoxItem iconComboBoxItem)
		{
			object tag = iconComboBoxItem.Tag;
			IAlarmStorageObject storageObject = (IAlarmStorageObject)((tag is IAlarmStorageObject) ? tag : null);
			_alarmGroupObjectEditorViewListener.StorageObjectChanged(storageObject);
		}
	}

	private void _cmbTextlist_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _cmbTextlist.SelectedItem is IconComboBoxItem iconComboBoxItem)
		{
			ITextListAdapter textListAdapter = iconComboBoxItem.Tag as ITextListAdapter;
			_alarmGroupObjectEditorViewListener.TextListChanged(textListAdapter);
		}
	}

	private void _splitContainer_SplitterMoved(object sender, SplitterEventArgs e)
	{
		if (!_bFromController)
		{
			LocalOptions.Instance.SetAlarmGroupSplitterPosition(e.Y);
		}
	}

	protected override void OnResize(EventArgs e)
	{
		_bFromController = true;
		try
		{
			base.OnResize(e);
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void InitializeIntellisenseDeactivationAlarmGroup(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories)
	{
		_deactivationControl.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
		_deactivationControl.AttachEventHandler(_tbDeactivation_TextChanged);
	}

	public void InitializeIntellisenseDigitalObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories)
	{
		_digitalDetailView.InitializeIntellisenseDigitalObservation(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
	}

	public void InitializeIntellisenseNumericObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories)
	{
		_hysteresisDetailView.InitializeIntellisenseNumericObservation(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
		_areaDetailView.InitializeIntellisenseNumericObservation(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
	}

	public void InitializeIntellisenseAnyTypeObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories)
	{
		_changeDetailView.InitializeIntellisenseAnyTypeObservation(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
	}

	public void DeactivationChanged(string stDeactivation)
	{
		_bFromController = true;
		try
		{
			_deactivationControl.Text = stDeactivation;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetFocus(EditorPosition position)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		SetFocus(position, 0, 0);
	}

	public void SetFocus(EditorPosition position, short sPositionOffset, int iLength)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Invalid comparison between Unknown and I8
		//IL_0218: Unknown result type (might be due to invalid IL or missing references)
		//IL_0228: Unknown result type (might be due to invalid IL or missing references)
		//IL_0239: Unknown result type (might be due to invalid IL or missing references)
		//IL_023b: Invalid comparison between Unknown and I4
		_tblAlarms.SetEditPositionOffset(null, -1, -1L, bCancelEdit: true);
		DeselectLastFocussedIECTextEditorControl();
		_003F val = position - 101;
		if ((long)val <= 24L)
		{
			switch ((uint)val)
			{
			case 0u:
				base.SetFocus(_deactivationControl, sPositionOffset, iLength);
				return;
			case 1u:
				ActivateDetailView(SubObject.ObservationTypeDigital);
				base.SetFocus(_digitalDetailView.TextBoxExpression, sPositionOffset, iLength);
				return;
			case 2u:
				ActivateDetailView(SubObject.ObservationTypeDigital);
				_digitalDetailView.ComboBoxOperator.Focus();
				return;
			case 3u:
				ActivateDetailView(SubObject.ObservationTypeDigital);
				base.SetFocus(_digitalDetailView.TextBoxExpressionToCompareWith, sPositionOffset, iLength);
				return;
			case 4u:
			case 8u:
				ActivateDetailView(SubObject.ObservationTypeUpperLimit);
				base.SetFocus(_hysteresisDetailView.TextBoxExpression, sPositionOffset, iLength);
				return;
			case 5u:
			case 9u:
				ActivateDetailView(SubObject.ObservationTypeUpperLimit);
				_hysteresisDetailView.ComboBoxOperator.Focus();
				return;
			case 6u:
			case 10u:
				ActivateDetailView(SubObject.ObservationTypeUpperLimit);
				base.SetFocus(_hysteresisDetailView.TextBoxExpressionToCompareWith, sPositionOffset, iLength);
				return;
			case 7u:
			case 11u:
				ActivateDetailView(SubObject.ObservationTypeUpperLimit);
				base.SetFocus(_hysteresisDetailView.TextBoxHysteresis, sPositionOffset, iLength);
				return;
			case 12u:
			case 18u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				base.SetFocus(_areaDetailView.TextBoxExpression, sPositionOffset, iLength);
				return;
			case 13u:
			case 19u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				_areaDetailView.ComboBoxLowerBoundOperator.Focus();
				return;
			case 14u:
			case 20u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				base.SetFocus(_areaDetailView.TextBoxLowerBoundExpression, sPositionOffset, iLength);
				return;
			case 15u:
			case 21u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				_areaDetailView.ComboBoxUpperBoundOperator.Focus();
				return;
			case 16u:
			case 22u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				base.SetFocus(_areaDetailView.TextBoxUpperBoundExpression, sPositionOffset, iLength);
				return;
			case 17u:
			case 23u:
				ActivateDetailView(SubObject.ObservationTypeOutOfArea);
				base.SetFocus(_areaDetailView.TextBoxHysteresis, sPositionOffset, iLength);
				return;
			case 24u:
				ActivateDetailView(SubObject.ObservationTypeChange);
				base.SetFocus(_changeDetailView.TextBoxExpression, sPositionOffset, iLength);
				return;
			}
		}
		EmbeddedSubelement val2 = (EmbeddedSubelement)0;
		int iRowIdentifier = -1;
		int num = -1;
		byte iCol = byte.MaxValue;
		if (!((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).DetermineEditorPosition(position, ref val2, ref iRowIdentifier, ref iCol))
		{
			return;
		}
		TreeTableView treeTableView = null;
		if ((int)val2 == 3)
		{
			num = FindRow(iRowIdentifier);
			if (0 <= num)
			{
				treeTableView = _tblAlarms;
			}
		}
		FocusCell(treeTableView, num, iCol, sPositionOffset, iLength, bStartEditing: true);
	}

	public void FocusCell(int iRow, int iCol)
	{
		FocusCell(_tblAlarms, iRow, (byte)iCol, 0, 0, bStartEditing: false);
	}

	public void SetTableModel(AlarmTreeTableModel tableModel)
	{
		_bFromController = true;
		try
		{
			_tblAlarms.Model = tableModel;
		}
		catch
		{
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SelectAll()
	{
		_bFromController = true;
		try
		{
			foreach (TreeTableViewNode node in _tblAlarms.Nodes)
			{
				node.Selected = true;
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ActivateDetailView(SubObject detailView, IObservationType observationType)
	{
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		_digitalDetailView.Visible = SubObject.ObservationTypeDigital == detailView;
		_hysteresisDetailView.Visible = SubObject.ObservationTypeUpperLimit == detailView || SubObject.ObservationTypeLowerLimit == detailView;
		_areaDetailView.Visible = SubObject.ObservationTypeOutOfArea == detailView || SubObject.ObservationTypeForbiddenArea == detailView;
		_changeDetailView.Visible = SubObject.ObservationTypeChange == detailView;
		if (observationType == null)
		{
			_gbDetails.Text = Strings.AlarmTableDetails_Title;
		}
		else
		{
			_gbDetails.Text = ((IConfigurable)observationType).Name;
			_hysteresisDetailView.ObservationType = observationType.Type;
			_areaDetailView.ObservationType = observationType.Type;
		}
		if (!_mapSubObjectToIObservationType.ContainsKey(detailView))
		{
			_mapSubObjectToIObservationType.Add(detailView, observationType);
		}
	}

	public void SetTextListNames(ITextListAdapter[] textListAdapter)
	{
		_bFromController = true;
		try
		{
			_cmbTextlist.Items.Clear();
			if (textListAdapter != null)
			{
				Icon icon = Utils.GetIcon("TextListSmall");
				for (int i = 0; i < textListAdapter.Length; i++)
				{
					IconComboBoxItem item = new IconComboBoxItem(textListAdapter[i].Name, icon, textListAdapter[i]);
					_cmbTextlist.Items.Add(item);
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetTextListName(ITextListAdapter textListAdapter)
	{
		_bFromController = true;
		try
		{
			string value = null;
			if (textListAdapter.Available)
			{
				bool flag = false;
				int num = 0;
				while (!flag && num < _cmbTextlist.Items.Count)
				{
					if (!(_cmbTextlist.Items[num] is IconComboBoxItem iconComboBoxItem))
					{
						num++;
						continue;
					}
					if (!(iconComboBoxItem.Tag is ITextListAdapter textListAdapter2))
					{
						num++;
						continue;
					}
					if (((IObject)textListAdapter2.TextListObject).MetaObject != null)
					{
						flag = ((IObject)textListAdapter2.TextListObject).MetaObject.ObjectGuid.Equals(((IObject)textListAdapter.TextListObject).MetaObject.ObjectGuid);
					}
					if (!flag)
					{
						num++;
					}
				}
				if (flag)
				{
					_cmbTextlist.SelectedIndex = num;
				}
			}
			else
			{
				value = textListAdapter.Name;
			}
			_errorProvider.SetError(_cmbTextlist, value);
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void BeginUpdate(AlarmTreeTableModel tableModel)
	{
		_tblAlarms.BeginUpdate();
	}

	public void EndUpdate(AlarmTreeTableModel tableModel)
	{
		_tblAlarms.EndUpdate();
	}

	public void SetStorageObjects(IAlarmStorageObject[] storageObjects)
	{
		_bFromController = true;
		try
		{
			_cmbArchiving.Items.Clear();
			Icon icon = Utils.GetIcon("NoStorage");
			IconComboBoxItem item = new IconComboBoxItem(Strings.AlarmStorageNone_Text, icon, string.Empty);
			_cmbArchiving.Items.Add(item);
			if (storageObjects != null)
			{
				Icon icon2 = Utils.GetIcon("AlarmStorageFilesystemSmall");
				for (int i = 0; i < storageObjects.Length; i++)
				{
					item = new IconComboBoxItem(((IObject)storageObjects[i]).MetaObject.Name, icon2, storageObjects[i]);
					_cmbArchiving.Items.Add(item);
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void StorageObjectChanged(IAlarmStorageObject storageObject)
	{
		_bFromController = true;
		try
		{
			int num = 0;
			if (storageObject != null)
			{
				num = FindItem(storageObject, bCompareName: false);
				if (0 > num)
				{
					num = FindItem(storageObject, bCompareName: true);
				}
			}
			_cmbArchiving.SelectedIndex = num;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void StorageObjectNotFound(string stErrMsg)
	{
		_errorProvider.SetError(_cmbArchiving, stErrMsg);
	}

	public void SetSupportedOperators(IExpressionObservation expressionObservation, OperatorAdapter[] operatorAdapter)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Expected I4, but got Unknown
		ObservationType type = ((IObservationType)expressionObservation).Type;
		switch ((int)type)
		{
		case 0:
			_digitalDetailView.SetSupportedOperators(operatorAdapter);
			break;
		case 1:
		case 2:
			_hysteresisDetailView.SetSupportedOperators(operatorAdapter);
			break;
		}
	}

	public void ObservedExpressionChanged(ObservationType observationType, string stExpression)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Expected I4, but got Unknown
		switch ((int)observationType)
		{
		case 0:
			_digitalDetailView.ObservedExpressionChanged(stExpression);
			break;
		case 1:
		case 2:
			_hysteresisDetailView.ObservedExpressionChanged(stExpression);
			break;
		case 3:
		case 4:
			_areaDetailView.ObservedExpressionChanged(stExpression);
			break;
		case 5:
			_changeDetailView.ObservedExpressionChanged(stExpression);
			break;
		}
	}

	public void CompareOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected I4, but got Unknown
		switch ((int)observationType)
		{
		case 0:
			_digitalDetailView.SetOperator(operatorAdapter);
			break;
		case 1:
		case 2:
			_hysteresisDetailView.SetOperator(operatorAdapter);
			break;
		}
	}

	public void CompareExpressionChanged(ObservationType observationType, string stExpression)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected I4, but got Unknown
		switch ((int)observationType)
		{
		case 0:
			_digitalDetailView.CompareExpressionChanged(stExpression);
			break;
		case 1:
		case 2:
			_hysteresisDetailView.CompareExpressionChanged(stExpression);
			break;
		}
	}

	public void HysteresisExpressionChanged(ObservationType observationType, string stExpression)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Expected I4, but got Unknown
		switch (observationType - 1)
		{
		case 0:
		case 1:
			_hysteresisDetailView.HysteresisExpressionChanged(stExpression);
			break;
		case 2:
		case 3:
			_areaDetailView.HysteresisExpressionChanged(stExpression);
			break;
		}
	}

	public void SetSupportedOperators(IAreaObservation areaObservation, OperatorAdapter[] lowerBoundsOperators, OperatorAdapter[] upperBoundsOperators)
	{
		_areaDetailView.SetSupportedOperators(areaObservation, lowerBoundsOperators, upperBoundsOperators);
	}

	public void LowerBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_areaDetailView.LowerBoundOperatorChanged(observationType, operatorAdapter);
	}

	public void LowerBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_areaDetailView.LowerBoundExpressionChanged(observationType, stExpression);
	}

	public void UpperBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_areaDetailView.UpperBoundOperatorChanged(observationType, operatorAdapter);
	}

	public void UpperBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_areaDetailView.UpperBoundExpressionChanged(observationType, stExpression);
	}

	public void ShowWaitCursor(bool bWaitCursor)
	{
		if (bWaitCursor)
		{
			base.Cursor = Cursors.WaitCursor;
		}
		else
		{
			base.Cursor = Cursors.Default;
		}
	}

	public void SetUserInputCallback(UserInputCallback callback)
	{
		_deactivationControl.SetUserInputCallback(callback);
	}

	public override void FocusLost(Control control, AbstractTreeTableModel treeTableModel)
	{
		SetSelection(0L, 0);
	}

	public override void FocusGot(Control control, AbstractTreeTableModel treeTableModel, int iCaretPosition)
	{
		if (treeTableModel == null)
		{
			_alarmGroupObjectEditorViewListener.FocusGot(control.Name, iCaretPosition);
		}
		else if (_tblAlarms.HasModel(treeTableModel))
		{
			int nModelColumnIndex = 0;
			TreeTableViewNode focusedNode = _tblAlarms.GetFocusedNode(out nModelColumnIndex);
			_alarmGroupObjectEditorViewListener.FocusGot((EmbeddedSubelement)3, focusedNode.Index, nModelColumnIndex, iCaretPosition);
		}
	}

	private void ActivateDetailView(SubObject detailView)
	{
		IObservationType value = null;
		_mapSubObjectToIObservationType.TryGetValue(detailView, out value);
		ActivateDetailView(detailView, value);
	}

	private int FindItem(IAlarmStorageObject storageObject, bool bCompareName)
	{
		bool flag = false;
		int num = 0;
		while (!flag && num < _cmbArchiving.Items.Count)
		{
			if (!(_cmbArchiving.Items[num] is IconComboBoxItem iconComboBoxItem))
			{
				num++;
				continue;
			}
			object tag = iconComboBoxItem.Tag;
			IAlarmStorageObject val = (IAlarmStorageObject)((tag is IAlarmStorageObject) ? tag : null);
			if (val == null)
			{
				num++;
				continue;
			}
			flag = ((!bCompareName) ? ((IObject)val).MetaObject.ObjectGuid.Equals(((IObject)storageObject).MetaObject.ObjectGuid) : ((IObject)val).MetaObject.Name.Equals(((IObject)storageObject).MetaObject.Name));
			if (!flag)
			{
				num++;
			}
		}
		if (!flag)
		{
			return -1;
		}
		return num;
	}

	private int FindRow(int iRowIdentifier)
	{
		int result = -1;
		if (_tblAlarms.Model is AlarmTreeTableModel { Nodes: { } nodes })
		{
			bool flag = false;
			int num = 0;
			while (!flag && num < nodes.Length)
			{
				if (nodes[num].Alarm != null && nodes[num].Alarm.ID != null)
				{
					flag = iRowIdentifier == nodes[num].Alarm.ID.GetHashCode();
				}
				if (flag)
				{
					result = num;
				}
				else
				{
					num++;
				}
			}
		}
		return result;
	}

	private void _splitContainer_Panel1_Resize(object sender, EventArgs e)
	{
		int num = 0;
		int num2 = 0;
		int num3 = 0;
		int num4 = 15;
		int num5 = 10;
		int num6 = 0;
		int num7 = 0;
		int num8 = ((Control)sender).Width - num6 - num7;
		num = TextRenderer.MeasureText(_lbDeactivation.Text, _lbDeactivation.Font).Width;
		num2 = TextRenderer.MeasureText(_lbTextlist.Text, _lbTextlist.Font).Width;
		num3 = TextRenderer.MeasureText(_lbArchiving.Text, _lbArchiving.Font).Width;
		int num9 = (num8 - (num + num2 + num3) - 3 * num5 - 2 * num4) / 3;
		int num10 = num6;
		Rectangle bounds = _lbTextlist.Bounds;
		bounds.Width = num2;
		bounds.X = num10;
		bounds.Height = 25;
		_lbTextlist.Bounds = bounds;
		num10 += num2 + num5;
		bounds = _cmbTextlist.Bounds;
		bounds.Width = num9;
		bounds.X = num10;
		bounds.Height = 25;
		_cmbTextlist.Bounds = bounds;
		num10 += num9 + num4;
		bounds = _lbArchiving.Bounds;
		bounds.Width = num3;
		bounds.X = num10;
		bounds.Height = 25;
		_lbArchiving.Bounds = bounds;
		num10 += num3 + num5;
		bounds = _cmbArchiving.Bounds;
		bounds.Width = num9;
		bounds.X = num10;
		bounds.Height = 25;
		_cmbArchiving.Bounds = bounds;
		num10 += num9 + num4;
		bounds = _lbDeactivation.Bounds;
		bounds.Width = num;
		bounds.X = num10;
		bounds.Height = 25;
		_lbDeactivation.Bounds = bounds;
		num10 += num + num5;
		bounds = _deactivationControl.Bounds;
		bounds.Width = num9;
		bounds.X = num10;
		bounds.Height = 25;
		_deactivationControl.SetBounds(bounds);
	}
}
