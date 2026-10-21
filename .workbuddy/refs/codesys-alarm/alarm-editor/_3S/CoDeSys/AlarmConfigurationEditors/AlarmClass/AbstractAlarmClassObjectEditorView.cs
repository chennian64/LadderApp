using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_alarm_class.htm")]
[AssociatedOnlineHelpTopic("CoDeSys.chm::/alarm_classes_editor.htm")]
public abstract class AbstractAlarmClassObjectEditorView : AlarmObjectEditorView, IEditorView, IView, IAlarmClassObjectEditorModelListener, IAlarmObjectEditorModelListener
{
	private const int LOWER_SPLITTE_POSITION = 300;

	private const int UPPER_SPLITTE_POSITION = 110;

	private IAlarmClassObjectEditorViewListener _alarmClassObjectEditorViewListener;

	private IEditor _alarmClassObjectEditor;

	private bool _bFromController;

	private Dictionary<SubObject, IAlarmNotifiable> _mapSubObjectToIAlarmNotifiable = new Dictionary<SubObject, IAlarmNotifiable>();

	private Dictionary<AcknowledgeMethod, Bitmap> _mapAcknowledgeMethodBitmaps = new Dictionary<AcknowledgeMethod, Bitmap>();

	private static Dictionary<AcknowledgeMethod, string> s_mapAcknowledgeMethodBitmapNames;

	private bool _bTableNotificationActionsHasFocus;

	private Panel _panelAll;

	private Label _lbPriority;

	private ImageTooltip _toolTip1;

	private CheckBox _cbArchiving;

	private GroupBox _gbAcknowledgement;

	private ComboBox _cmbAcknownledgement;

	private Label _lbAcknowledgement;

	private CheckBox _cbAcknownledgeSeparately;

	private GroupBox _gbNotificationActions;

	private GroupBox _gbDisplayOptions;

	private ColumnWidthPreservingTreeTable _tblDisplayOptions;

	private ColumnWidthPreservingTreeTable _tblNotificationActions;

	private GroupBox _gbDetails;

	private MessageDetailView _messageDetailView;

	private VariableDetailView _variableDetailView;

	private ExecuteDetailView _executeDetailView;

	private CallDetailView _callDetailView;

	private NumericUpDown _nudPriority;

	private SplitContainer _lowerSplitContainer;

	private SplitContainer _upperSplitContainer;

	public IEditor Editor => _alarmClassObjectEditor;

	public Icon LargeIcon => SmallIcon;

	public string Description => _alarmClassObjectEditorViewListener.Description;

	public string Caption => _alarmClassObjectEditorViewListener.Caption;

	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), SmallIconName);

	protected abstract string SmallIconName { get; }

	static AbstractAlarmClassObjectEditorView()
	{
		s_mapAcknowledgeMethodBitmapNames = new Dictionary<AcknowledgeMethod, string>();
		s_mapAcknowledgeMethodBitmapNames = new Dictionary<AcknowledgeMethod, string>();
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)1, "ACK_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)6, "ACK_REP_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)7, "ACK_REP_ACK_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)2, "REP_tooltip.png");
		s_mapAcknowledgeMethodBitmapNames.Add((AcknowledgeMethod)3, "REP_ACK_tooltip.png");
	}

	public AbstractAlarmClassObjectEditorView()
	{
		AlarmClassObjectEditorController alarmClassObjectEditorViewListener = (AlarmClassObjectEditorController)(object)(_alarmClassObjectEditor = (IEditor)(_alarmClassObjectEditorViewListener = (IAlarmClassObjectEditorViewListener)(base.AlarmObjectEditorViewListener = new AlarmClassObjectEditorController(this))));
		InitializeComponent();
		_messageDetailView.Visible = false;
		_variableDetailView.Visible = false;
		_executeDetailView.Visible = false;
		_callDetailView.Visible = false;
		_variableDetailView.AlarmClassObjectEditorViewListener = alarmClassObjectEditorViewListener;
		_messageDetailView.AlarmClassObjectEditorViewListener = alarmClassObjectEditorViewListener;
		_executeDetailView.AlarmClassObjectEditorViewListener = alarmClassObjectEditorViewListener;
		_callDetailView.AlarmClassObjectEditorViewListener = alarmClassObjectEditorViewListener;
		_callDetailView.TextBoxFBInstance.LaunchInputAssistantButton.Click += _callNofiableFbInstanceLaunchInputAssistantButton_Click;
		_toolTip1 = new ImageTooltip();
		_toolTip1.SetToolTip(_cmbAcknownledgement, Strings.AcknowledgeMethod_Tooltip);
		_toolTip1.ToolTipText = Strings.AcknowledgeMethod_Tooltip;
		base.EnabledChanged += AlarmClassObjectEditorView_EnabledChanged;
		ActivateTreeTableViewContextMenu(_tblNotificationActions);
		_bFromController = true;
		try
		{
			int alarmClassLowerSplitterPosition = LocalOptions.Instance.GetAlarmClassLowerSplitterPosition(300);
			_lowerSplitContainer.SplitterDistance = alarmClassLowerSplitterPosition;
			alarmClassLowerSplitterPosition = LocalOptions.Instance.GetAlarmClassUpperSplitterPosition(110);
			_upperSplitContainer.SplitterDistance = alarmClassLowerSplitterPosition;
		}
		catch (InvalidOperationException)
		{
			_lowerSplitContainer.SplitterDistance = 300;
			_upperSplitContainer.SplitterDistance = 110;
		}
		finally
		{
			_bFromController = false;
		}
	}

	private void AlarmClassObjectEditorView_EnabledChanged(object sender, EventArgs e)
	{
		if (base.Enabled)
		{
			_tblNotificationActions.BackColor = Color.White;
			_tblDisplayOptions.BackColor = Color.White;
			_callDetailView.TableAdditionalParameter.BackColor = Color.White;
		}
		else
		{
			_tblNotificationActions.BackColor = AlarmObjectEditorView.DISABLED_TABLE_BACKGROUND_COLOR;
			_tblDisplayOptions.BackColor = AlarmObjectEditorView.DISABLED_TABLE_BACKGROUND_COLOR;
			_callDetailView.TableAdditionalParameter.BackColor = AlarmObjectEditorView.DISABLED_TABLE_BACKGROUND_COLOR;
		}
	}

	protected override void Select(long nPosition, int nLength, long lPositionId, short sPositionOffset)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Invalid comparison between Unknown and I4
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Invalid comparison between Unknown and I4
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		EmbeddedSubelement val = (EmbeddedSubelement)0;
		int num = -1;
		byte b = byte.MaxValue;
		((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).DetermineEditorPosition((EditorPosition)nPosition, ref val, ref num, ref b);
		if (0 <= num)
		{
			int[] array = null;
			array = new int[1];
			if ((int)val == 1)
			{
				SetFocus((EditorPosition)nPosition);
				array[0] = num;
				_alarmClassObjectEditorViewListener.SelectedNotificationActionsChanged(array);
				SetFocus((EditorPosition)nPosition, sPositionOffset, nLength);
				EditorPosition val2 = (EditorPosition)(lPositionId & 0xFF);
				if ((int)val2 != 0)
				{
					SetFocus(val2, sPositionOffset, nLength);
				}
				return;
			}
			if ((int)val == 4)
			{
				int num2 = (int)(nPosition & 0xFF);
				FocusCell(_tblNotificationActions, num2, 0, 0, 0, bStartEditing: true);
				array[0] = num2;
				_alarmClassObjectEditorViewListener.SelectedNotificationActionsChanged(array);
				SetFocus((EditorPosition)nPosition, sPositionOffset, nLength);
				return;
			}
		}
		SetFocus((EditorPosition)lPositionId, sPositionOffset, nLength);
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		if (_bTableNotificationActionsHasFocus)
		{
			return _alarmClassObjectEditorViewListener.CanExecuteStandardCommand(commandGuid);
		}
		return false;
	}

	public void ExecuteStandardCommand(Guid commandGuid)
	{
		if (_bTableNotificationActionsHasFocus)
		{
			_alarmClassObjectEditorViewListener.ExecuteStandardCommand(commandGuid);
		}
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	public override bool Equals(object obj)
	{
		AbstractAlarmClassObjectEditorView abstractAlarmClassObjectEditorView = obj as AbstractAlarmClassObjectEditorView;
		bool result = false;
		if (abstractAlarmClassObjectEditorView != null)
		{
			result = _alarmClassObjectEditorViewListener.Equals(abstractAlarmClassObjectEditorView._alarmClassObjectEditorViewListener);
		}
		return result;
	}

	public override int GetHashCode()
	{
		return _alarmClassObjectEditorViewListener.GetHashCode();
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.AbstractAlarmClassObjectEditorView));
		this._panelAll = new System.Windows.Forms.Panel();
		this._lowerSplitContainer = new System.Windows.Forms.SplitContainer();
		this._gbNotificationActions = new System.Windows.Forms.GroupBox();
		this._upperSplitContainer = new System.Windows.Forms.SplitContainer();
		this._tblNotificationActions = new _3S.CoDeSys.AlarmConfigurationEditors.Common.ColumnWidthPreservingTreeTable();
		this._gbDetails = new System.Windows.Forms.GroupBox();
		this._callDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.CallDetailView();
		this._executeDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.ExecuteDetailView();
		this._variableDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.VariableDetailView();
		this._messageDetailView = new _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.MessageDetailView();
		this._gbDisplayOptions = new System.Windows.Forms.GroupBox();
		this._tblDisplayOptions = new _3S.CoDeSys.AlarmConfigurationEditors.Common.ColumnWidthPreservingTreeTable();
		this._nudPriority = new System.Windows.Forms.NumericUpDown();
		this._gbAcknowledgement = new System.Windows.Forms.GroupBox();
		this._cbAcknownledgeSeparately = new System.Windows.Forms.CheckBox();
		this._cmbAcknownledgement = new System.Windows.Forms.ComboBox();
		this._lbAcknowledgement = new System.Windows.Forms.Label();
		this._cbArchiving = new System.Windows.Forms.CheckBox();
		this._lbPriority = new System.Windows.Forms.Label();
		this._panelAll.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._lowerSplitContainer).BeginInit();
		this._lowerSplitContainer.Panel1.SuspendLayout();
		this._lowerSplitContainer.Panel2.SuspendLayout();
		this._lowerSplitContainer.SuspendLayout();
		this._gbNotificationActions.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._upperSplitContainer).BeginInit();
		this._upperSplitContainer.Panel1.SuspendLayout();
		this._upperSplitContainer.Panel2.SuspendLayout();
		this._upperSplitContainer.SuspendLayout();
		this._gbDetails.SuspendLayout();
		this._gbDisplayOptions.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._nudPriority).BeginInit();
		this._gbAcknowledgement.SuspendLayout();
		base.SuspendLayout();
		resources.ApplyResources(this._panelAll, "_panelAll");
		this._panelAll.Controls.Add(this._lowerSplitContainer);
		this._panelAll.Controls.Add(this._nudPriority);
		this._panelAll.Controls.Add(this._gbAcknowledgement);
		this._panelAll.Controls.Add(this._cbArchiving);
		this._panelAll.Controls.Add(this._lbPriority);
		this._panelAll.Name = "_panelAll";
		resources.ApplyResources(this._lowerSplitContainer, "_lowerSplitContainer");
		this._lowerSplitContainer.Name = "_lowerSplitContainer";
		this._lowerSplitContainer.Panel1.Controls.Add(this._gbNotificationActions);
		this._lowerSplitContainer.Panel2.Controls.Add(this._gbDisplayOptions);
		this._lowerSplitContainer.SplitterMoved += new System.Windows.Forms.SplitterEventHandler(_lowerSplitContainer_SplitterMoved);
		resources.ApplyResources(this._gbNotificationActions, "_gbNotificationActions");
		this._gbNotificationActions.Controls.Add(this._upperSplitContainer);
		this._gbNotificationActions.Name = "_gbNotificationActions";
		this._gbNotificationActions.TabStop = false;
		resources.ApplyResources(this._upperSplitContainer, "_upperSplitContainer");
		this._upperSplitContainer.Name = "_upperSplitContainer";
		this._upperSplitContainer.Panel1.Controls.Add(this._tblNotificationActions);
		this._upperSplitContainer.Panel2.Controls.Add(this._gbDetails);
		this._upperSplitContainer.SplitterMoved += new System.Windows.Forms.SplitterEventHandler(_upperSplitContainer_SplitterMoved);
		resources.ApplyResources(this._tblNotificationActions, "_tblNotificationActions");
		this._tblNotificationActions.BackColor = System.Drawing.SystemColors.Window;
		this._tblNotificationActions.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._tblNotificationActions.DoNotShrinkColumnsAutomatically = false;
		this._tblNotificationActions.GridLines = true;
		this._tblNotificationActions.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._tblNotificationActions.HideSelection = false;
		this._tblNotificationActions.ImmediateEdit = true;
		this._tblNotificationActions.Indent = 20;
		this._tblNotificationActions.KeepColumnWidthsAdjusted = true;
		this._tblNotificationActions.Model = null;
		this._tblNotificationActions.MultiSelect = true;
		this._tblNotificationActions.Name = "_tblNotificationActions";
		this._tblNotificationActions.OpenEditOnDblClk = true;
		this._tblNotificationActions.ReadOnly = false;
		this._tblNotificationActions.Scrollable = true;
		this._tblNotificationActions.ShowLines = false;
		this._tblNotificationActions.ShowPlusMinus = false;
		this._tblNotificationActions.ShowRootLines = false;
		this._tblNotificationActions.SelectionChanged += new System.EventHandler(_tblNotificationActions_SelectionChanged);
		this._tblNotificationActions.Enter += new System.EventHandler(_tblNotificationActions_Enter);
		this._tblNotificationActions.Leave += new System.EventHandler(_tblNotificationActions_Leave);
		resources.ApplyResources(this._gbDetails, "_gbDetails");
		this._gbDetails.Controls.Add(this._callDetailView);
		this._gbDetails.Controls.Add(this._executeDetailView);
		this._gbDetails.Controls.Add(this._variableDetailView);
		this._gbDetails.Controls.Add(this._messageDetailView);
		this._gbDetails.Name = "_gbDetails";
		this._gbDetails.TabStop = false;
		resources.ApplyResources(this._callDetailView, "_callDetailView");
		this._callDetailView.Name = "_callDetailView";
		resources.ApplyResources(this._executeDetailView, "_executeDetailView");
		this._executeDetailView.Name = "_executeDetailView";
		resources.ApplyResources(this._variableDetailView, "_variableDetailView");
		this._variableDetailView.Name = "_variableDetailView";
		resources.ApplyResources(this._messageDetailView, "_messageDetailView");
		this._messageDetailView.Name = "_messageDetailView";
		resources.ApplyResources(this._gbDisplayOptions, "_gbDisplayOptions");
		this._gbDisplayOptions.Controls.Add(this._tblDisplayOptions);
		this._gbDisplayOptions.Name = "_gbDisplayOptions";
		this._gbDisplayOptions.TabStop = false;
		resources.ApplyResources(this._tblDisplayOptions, "_tblDisplayOptions");
		this._tblDisplayOptions.BackColor = System.Drawing.SystemColors.Window;
		this._tblDisplayOptions.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._tblDisplayOptions.DoNotShrinkColumnsAutomatically = false;
		this._tblDisplayOptions.GridLines = true;
		this._tblDisplayOptions.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._tblDisplayOptions.HideSelection = false;
		this._tblDisplayOptions.ImmediateEdit = true;
		this._tblDisplayOptions.Indent = 20;
		this._tblDisplayOptions.KeepColumnWidthsAdjusted = true;
		this._tblDisplayOptions.Model = null;
		this._tblDisplayOptions.MultiSelect = false;
		this._tblDisplayOptions.Name = "_tblDisplayOptions";
		this._tblDisplayOptions.OpenEditOnDblClk = true;
		this._tblDisplayOptions.ReadOnly = false;
		this._tblDisplayOptions.Scrollable = true;
		this._tblDisplayOptions.ShowLines = false;
		this._tblDisplayOptions.ShowPlusMinus = false;
		this._tblDisplayOptions.ShowRootLines = false;
		resources.ApplyResources(this._nudPriority, "_nudPriority");
		this._nudPriority.Maximum = new decimal(new int[4] { 255, 0, 0, 0 });
		this._nudPriority.Name = "_nudPriority";
		this._nudPriority.ValueChanged += new System.EventHandler(_nudPriority_ValueChanged);
		resources.ApplyResources(this._gbAcknowledgement, "_gbAcknowledgement");
		this._gbAcknowledgement.Controls.Add(this._cbAcknownledgeSeparately);
		this._gbAcknowledgement.Controls.Add(this._cmbAcknownledgement);
		this._gbAcknowledgement.Controls.Add(this._lbAcknowledgement);
		this._gbAcknowledgement.Name = "_gbAcknowledgement";
		this._gbAcknowledgement.TabStop = false;
		resources.ApplyResources(this._cbAcknownledgeSeparately, "_cbAcknownledgeSeparately");
		this._cbAcknownledgeSeparately.Name = "_cbAcknownledgeSeparately";
		this._cbAcknownledgeSeparately.UseVisualStyleBackColor = true;
		this._cbAcknownledgeSeparately.CheckedChanged += new System.EventHandler(_cbAcknownledgeSeparately_CheckedChanged);
		this._cmbAcknownledgement.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbAcknownledgement.FormattingEnabled = true;
		resources.ApplyResources(this._cmbAcknownledgement, "_cmbAcknownledgement");
		this._cmbAcknownledgement.Name = "_cmbAcknownledgement";
		this._cmbAcknownledgement.SelectedIndexChanged += new System.EventHandler(_cmbAcknownledgement_SelectedIndexChanged);
		resources.ApplyResources(this._lbAcknowledgement, "_lbAcknowledgement");
		this._lbAcknowledgement.Name = "_lbAcknowledgement";
		resources.ApplyResources(this._cbArchiving, "_cbArchiving");
		this._cbArchiving.Name = "_cbArchiving";
		this._cbArchiving.UseVisualStyleBackColor = true;
		this._cbArchiving.CheckedChanged += new System.EventHandler(_cbArchiving_CheckedChanged);
		resources.ApplyResources(this._lbPriority, "_lbPriority");
		this._lbPriority.Name = "_lbPriority";
		base.Controls.Add(this._panelAll);
		resources.ApplyResources(this, "$this");
		base.Name = "AlarmClassObjectEditorView";
		this._panelAll.ResumeLayout(false);
		this._panelAll.PerformLayout();
		this._lowerSplitContainer.Panel1.ResumeLayout(false);
		this._lowerSplitContainer.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._lowerSplitContainer).EndInit();
		this._lowerSplitContainer.ResumeLayout(false);
		this._gbNotificationActions.ResumeLayout(false);
		this._upperSplitContainer.Panel1.ResumeLayout(false);
		this._upperSplitContainer.Panel1.PerformLayout();
		this._upperSplitContainer.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._upperSplitContainer).EndInit();
		this._upperSplitContainer.ResumeLayout(false);
		this._gbDetails.ResumeLayout(false);
		this._gbDisplayOptions.ResumeLayout(false);
		this._gbDisplayOptions.PerformLayout();
		((System.ComponentModel.ISupportInitialize)this._nudPriority).EndInit();
		this._gbAcknowledgement.ResumeLayout(false);
		this._gbAcknowledgement.PerformLayout();
		base.ResumeLayout(false);
	}

	private void _nudPriority_ValueChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.PriorityChanged((byte)_nudPriority.Value);
		}
	}

	private void _cbArchiving_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.ArchivingChanged(_cbArchiving.Checked);
		}
	}

	private void _cbAcknownledgeSeparately_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.AcknowledgeSeparatelyChanged(_cbAcknownledgeSeparately.Checked);
		}
	}

	private void _cmbAcknownledgement_SelectedIndexChanged(object sender, EventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			AcknowledgeMethod val = (AcknowledgeMethod)_cmbAcknownledgement.SelectedItem;
			_alarmClassObjectEditorViewListener.AcknowledgeMethodChanged(val);
			SetAcknowledgeMethodTooltip(val);
		}
	}

	private void _tblNotificationActions_SelectionChanged(object sender, EventArgs e)
	{
		AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = (AlarmNotificationTreeTableModel)_tblNotificationActions.Model;
		TreeTableViewNode[] array = new TreeTableViewNode[_tblNotificationActions.SelectedNodes.Count];
		_tblNotificationActions.SelectedNodes.CopyTo(array, 0);
		List<int> list = new List<int>();
		TreeTableViewNode[] array2 = array;
		foreach (TreeTableViewNode viewNode in array2)
		{
			AlarmNotificationTreeTableNode node = (AlarmNotificationTreeTableNode)_tblNotificationActions.GetModelNode(viewNode);
			list.Add(alarmNotificationTreeTableModel.Sentinel.GetIndex(node));
		}
		int[] selection = list.ToArray();
		_alarmClassObjectEditorViewListener.SelectedNotificationActionsChanged(selection);
	}

	private void _lowerSplitContainer_SplitterMoved(object sender, SplitterEventArgs e)
	{
		if (!_bFromController)
		{
			LocalOptions.Instance.SetAlarmClassLowerSplitterPosition(e.Y);
		}
	}

	private void _upperSplitContainer_SplitterMoved(object sender, SplitterEventArgs e)
	{
		if (!_bFromController)
		{
			LocalOptions.Instance.SetAlarmClassUpperSplitterPosition(e.Y);
		}
	}

	private void _callNofiableFbInstanceLaunchInputAssistantButton_Click(object sender, EventArgs e)
	{
		_alarmClassObjectEditorViewListener.FunctionblockInstanceLaunchInputAssistant();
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

	public void InitializeIntellisenseVariableNotifiable(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategoriesLValue, IInputAssistantCategory[] inputAssistantCategoriesRValue, IInputAssistantCategory[] intellisenseCategories)
	{
		_variableDetailView.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategoriesLValue, inputAssistantCategoriesRValue, intellisenseCategories, this);
	}

	public void InitializeIntellisenseCallNotifiable(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories)
	{
		_callDetailView.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, this);
	}

	public void PriorityChanged(byte byPriority)
	{
		_bFromController = true;
		try
		{
			_nudPriority.Value = byPriority;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ArchivingChanged(bool bArchiving)
	{
		_bFromController = true;
		try
		{
			_cbArchiving.Checked = bArchiving;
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
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Invalid comparison between Unknown and I8
		//IL_017f: Unknown result type (might be due to invalid IL or missing references)
		//IL_018d: Unknown result type (might be due to invalid IL or missing references)
		//IL_019d: Unknown result type (might be due to invalid IL or missing references)
		//IL_019f: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b5: Expected I4, but got Unknown
		_tblNotificationActions.SetEditPositionOffset(null, -1, -1L, bCancelEdit: true);
		_tblDisplayOptions.SetEditPositionOffset(null, -1, -1L, bCancelEdit: true);
		_callDetailView.TableAdditionalParameter.SetEditPositionOffset(null, -1, -1L, bCancelEdit: true);
		_003F val = position - 1;
		if ((long)val <= 9L)
		{
			switch ((uint)val)
			{
			case 0u:
				_nudPriority.Focus();
				return;
			case 1u:
				_cbArchiving.Focus();
				return;
			case 2u:
				_cmbAcknownledgement.Focus();
				return;
			case 3u:
				_cbAcknownledgeSeparately.Focus();
				return;
			case 7u:
				ActivateDetailView(SubObject.VariableNotifiable);
				base.SetFocus(_variableDetailView.TextBoxLValue, sPositionOffset, iLength);
				return;
			case 8u:
				ActivateDetailView(SubObject.VariableNotifiable);
				base.SetFocus(_variableDetailView.TextBoxRValue, sPositionOffset, iLength);
				return;
			case 4u:
				ActivateDetailView(SubObject.MessageNotifiable);
				_messageDetailView.TextBoxMessage.Focus();
				_messageDetailView.TextBoxMessage.Select(sPositionOffset, iLength);
				return;
			case 5u:
				ActivateDetailView(SubObject.ExecuteNotifiable);
				_executeDetailView.TextBoxExecutable.Focus();
				_executeDetailView.TextBoxExecutable.Select(sPositionOffset, iLength);
				return;
			case 6u:
				ActivateDetailView(SubObject.ExecuteNotifiable);
				_executeDetailView.TextBoxParameter.Focus();
				_executeDetailView.TextBoxParameter.Select(sPositionOffset, iLength);
				return;
			case 9u:
				ActivateDetailView(SubObject.CallNotifiable);
				base.SetFocus(_callDetailView.TextBoxFBInstance, sPositionOffset, iLength);
				return;
			}
		}
		EmbeddedSubelement val2 = (EmbeddedSubelement)0;
		int num = -1;
		byte iCol = byte.MaxValue;
		if (((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).DetermineEditorPosition(position, ref val2, ref num, ref iCol))
		{
			TreeTableView treeTableView = null;
			switch (val2 - 1)
			{
			case 0:
				treeTableView = _tblNotificationActions;
				break;
			case 1:
				treeTableView = _tblDisplayOptions;
				num = FindRow(num);
				break;
			case 3:
				treeTableView = _callDetailView.TableAdditionalParameter;
				break;
			}
			FocusCell(treeTableView, num, iCol, sPositionOffset, iLength, bStartEditing: true);
		}
	}

	public void FocusCell(int iRow, int iCol)
	{
		FocusCell(_tblNotificationActions, iRow, (byte)iCol, 0, 0, bStartEditing: false);
	}

	public void SetAcknowledgeMethods(AcknowledgeMethod[] acknowledgeMethods)
	{
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		_bFromController = true;
		try
		{
			_mapAcknowledgeMethodBitmaps = new Dictionary<AcknowledgeMethod, Bitmap>();
			_cmbAcknownledgement.Items.Clear();
			foreach (AcknowledgeMethod val in acknowledgeMethods)
			{
				_cmbAcknownledgement.Items.Add(val);
				string value = null;
				if (s_mapAcknowledgeMethodBitmapNames.TryGetValue(val, out value))
				{
					Bitmap bitmap = APEnvironment.Engine.ResourceManager.GetBitmap(GetType(), "_3S.CoDeSys.AlarmConfigurationEditors.Resources." + value);
					if (bitmap != null)
					{
						_mapAcknowledgeMethodBitmaps.Add(val, bitmap);
					}
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void AcknowledgeMethodChanged(AcknowledgeMethod acknowledgeMethod)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		_bFromController = true;
		try
		{
			_cmbAcknownledgement.SelectedItem = acknowledgeMethod;
			SetAcknowledgeMethodTooltip(acknowledgeMethod);
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void AcknowledgeSeparatelyChanged(bool bAcknowledgeSeparately)
	{
		_bFromController = true;
		try
		{
			_cbAcknownledgeSeparately.Checked = bAcknowledgeSeparately;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetTableModel(AlarmNotificationTreeTableModel tableModel)
	{
		_bFromController = true;
		try
		{
			_tblNotificationActions.Model = tableModel;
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
			foreach (TreeTableViewNode node in _tblNotificationActions.Nodes)
			{
				node.Selected = true;
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetTableModel(DisplayOptionsTreeTableModel tableModel)
	{
		_bFromController = true;
		try
		{
			_tblDisplayOptions.Model = tableModel;
		}
		catch
		{
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void BeginUpdate(AlarmNotificationTreeTableModel tableModel)
	{
		_tblNotificationActions.BeginUpdate();
	}

	public void EndUpdate(AlarmNotificationTreeTableModel tableModel)
	{
		_tblNotificationActions.EndUpdate();
	}

	public void ActivateDetailView(SubObject detailView, IAlarmNotifiable alarmNotifiable)
	{
		_messageDetailView.Visible = SubObject.MessageNotifiable == detailView;
		_variableDetailView.Visible = SubObject.VariableNotifiable == detailView;
		_executeDetailView.Visible = SubObject.ExecuteNotifiable == detailView;
		_callDetailView.Visible = SubObject.CallNotifiable == detailView;
		if (alarmNotifiable == null)
		{
			_gbDetails.Text = Strings.NotificationTableDetails_Label;
		}
		else
		{
			_gbDetails.Text = ((IConfigurable)alarmNotifiable).Name;
		}
		if (!_mapSubObjectToIAlarmNotifiable.ContainsKey(detailView))
		{
			_mapSubObjectToIAlarmNotifiable.Add(detailView, alarmNotifiable);
		}
	}

	public void LValueChanged(string stLValue)
	{
		_variableDetailView.LValueChanged(stLValue);
	}

	public void RValueChanged(string stRValue)
	{
		_variableDetailView.RValueChanged(stRValue);
	}

	public void MessageChanged(string stMessage)
	{
		_messageDetailView.MessageChanged(stMessage);
	}

	public void ExecutableChanged(string stExecutable)
	{
		_executeDetailView.ExecutableChanged(stExecutable);
	}

	public void ParametersChanged(string stParameters)
	{
		_executeDetailView.ParametersChanged(stParameters);
	}

	public void FunctionblockInstanceChanged(string stFunctionblockInstance)
	{
		_callDetailView.FunctionblockInstanceChanged(stFunctionblockInstance);
	}

	public void AdditionalParameterStructureChanged(string stStructure)
	{
		string text = null;
		text = ((!string.IsNullOrEmpty(stStructure)) ? string.Format(Strings.AdditionalParameterStructure_Text, stStructure) : Strings.AdditionalParameterStructureEmpty_Text);
		_callDetailView.GroupBox.Text = text;
	}

	public void SetTableModel(AdditionalParameterStructureTreeTableModel tableModel)
	{
		_bFromController = true;
		try
		{
			_callDetailView.TableAdditionalParameter.Model = tableModel;
		}
		catch
		{
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetAdditionalParameterStructureError(string stErrorMsg)
	{
		_callDetailView.InvalidPOUType(stErrorMsg);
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

	public override void FocusLost(Control control, AbstractTreeTableModel treeTableModel)
	{
		SetSelection(0L, 0);
	}

	public override void FocusGot(Control control, AbstractTreeTableModel treeTableModel, int iCaretPosition)
	{
		if (treeTableModel == null)
		{
			_alarmClassObjectEditorViewListener.FocusGot(control.Name, iCaretPosition);
			return;
		}
		int nModelColumnIndex = 0;
		TreeTableViewNode treeTableViewNode = null;
		if (_tblNotificationActions.HasModel(treeTableModel))
		{
			treeTableViewNode = _tblNotificationActions.GetFocusedNode(out nModelColumnIndex);
			_alarmClassObjectEditorViewListener.FocusGot((EmbeddedSubelement)1, treeTableViewNode.Index, nModelColumnIndex, iCaretPosition);
		}
		else if (_callDetailView.TableAdditionalParameter.HasModel(treeTableModel))
		{
			treeTableViewNode = _callDetailView.TableAdditionalParameter.GetFocusedNode(out nModelColumnIndex);
			_alarmClassObjectEditorViewListener.FocusGot((EmbeddedSubelement)4, treeTableViewNode.Index, nModelColumnIndex, iCaretPosition);
		}
	}

	private int FindRow(int iRowIdentifier)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Invalid comparison between I4 and Unknown
		int result = -1;
		if (_tblDisplayOptions.Model is DisplayOptionsTreeTableModel { Nodes: { } nodes })
		{
			bool flag = false;
			int num = 0;
			while (!flag && num < nodes.Length)
			{
				flag = iRowIdentifier == (int)nodes[num].State;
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

	private void ActivateDetailView(SubObject detailView)
	{
		IAlarmNotifiable value = null;
		_mapSubObjectToIAlarmNotifiable.TryGetValue(detailView, out value);
		ActivateDetailView(detailView, value);
	}

	private void SetAcknowledgeMethodTooltip(AcknowledgeMethod acknowledgeMethod)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		Bitmap value = null;
		_mapAcknowledgeMethodBitmaps.TryGetValue(acknowledgeMethod, out value);
		_toolTip1.Bitmap = value;
	}

	private void _tblNotificationActions_Enter(object sender, EventArgs e)
	{
		_bTableNotificationActionsHasFocus = true;
	}

	private void _tblNotificationActions_Leave(object sender, EventArgs e)
	{
		_bTableNotificationActionsHasFocus = false;
	}
}
