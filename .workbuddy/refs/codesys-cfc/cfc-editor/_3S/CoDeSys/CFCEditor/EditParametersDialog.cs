using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_parameters.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/Edit_Parameters.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Edit_Parameters....htm")]
public class EditParametersDialog : Form, ICFCParameterView, IDisposable
{
	private ParameterModel _model;

	private ICFCParameterPresenter _presenter;

	private TreeTableView _parameterView;

	private Button _closeButton;

	private Label _lbPreparedParametersText;

	private StatusStrip _statusStrip;

	private ToolStripStatusLabel _lbPreparedParameters;

	private Button _btnClearPreparedParameters;

	private Button _btnSavePreparedParameters;

	private Timer _tmButton;

	private Panel panel1;

	private PictureBox _pbOnlineValue;

	private PictureBox _pbProjectValue;

	private PictureBox _pbPreparedValue;

	private Label label3;

	private Label label2;

	private Label label1;

	private Label label4;

	private IContainer components;

	public IDictionary<long, string> ChangedParameters
	{
		get
		{
			if (_model == null)
			{
				throw new InvalidOperationException("This dialog has not been initialized yet.");
			}
			return _model.GetChangedParameters();
		}
	}

	public event EventHandler<EventArgs> ViewClosing;

	public EditParametersDialog()
	{
		InitializeComponent();
		_btnSavePreparedParameters.Text = Strings.IncurPreparedParametersCommand_Name;
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.EditParametersDialog));
		this._parameterView = new _3S.CoDeSys.Controls.Controls.TreeTableView();
		this._closeButton = new System.Windows.Forms.Button();
		this._lbPreparedParametersText = new System.Windows.Forms.Label();
		this._statusStrip = new System.Windows.Forms.StatusStrip();
		this._lbPreparedParameters = new System.Windows.Forms.ToolStripStatusLabel();
		this._btnClearPreparedParameters = new System.Windows.Forms.Button();
		this._btnSavePreparedParameters = new System.Windows.Forms.Button();
		this._tmButton = new System.Windows.Forms.Timer(this.components);
		this.panel1 = new System.Windows.Forms.Panel();
		this.label4 = new System.Windows.Forms.Label();
		this.label3 = new System.Windows.Forms.Label();
		this.label2 = new System.Windows.Forms.Label();
		this.label1 = new System.Windows.Forms.Label();
		this._pbProjectValue = new System.Windows.Forms.PictureBox();
		this._pbPreparedValue = new System.Windows.Forms.PictureBox();
		this._pbOnlineValue = new System.Windows.Forms.PictureBox();
		this._statusStrip.SuspendLayout();
		this.panel1.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._pbProjectValue).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._pbPreparedValue).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._pbOnlineValue).BeginInit();
		base.SuspendLayout();
		this._parameterView.AllowColumnReorder = false;
		resources.ApplyResources(this._parameterView, "_parameterView");
		this._parameterView.AutoRestoreSelection = false;
		this._parameterView.BackColor = System.Drawing.SystemColors.Window;
		this._parameterView.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._parameterView.DoNotShrinkColumnsAutomatically = false;
		this._parameterView.ForceFocusOnClick = false;
		this._parameterView.GridLines = true;
		this._parameterView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Clickable;
		this._parameterView.HideSelection = false;
		this._parameterView.ImmediateEdit = true;
		this._parameterView.Indent = 20;
		this._parameterView.KeepColumnWidthsAdjusted = true;
		this._parameterView.Model = null;
		this._parameterView.MultiSelect = false;
		this._parameterView.Name = "_parameterView";
		this._parameterView.NoSearchStrings = false;
		this._parameterView.OnlyWhenFocused = false;
		this._parameterView.OpenEditOnDblClk = true;
		this._parameterView.ReadOnly = false;
		this._parameterView.Scrollable = true;
		this._parameterView.ShowLines = true;
		this._parameterView.ShowPlusMinus = true;
		this._parameterView.ShowRootLines = true;
		this._parameterView.ToggleOnDblClk = false;
		this._parameterView.ColumnClick += new System.Windows.Forms.ColumnClickEventHandler(_parameterView_ColumnClick);
		resources.ApplyResources(this._closeButton, "_closeButton");
		this._closeButton.DialogResult = System.Windows.Forms.DialogResult.OK;
		this._closeButton.Name = "_closeButton";
		this._closeButton.Click += new System.EventHandler(OnCloseButtonClick);
		resources.ApplyResources(this._lbPreparedParametersText, "_lbPreparedParametersText");
		this._lbPreparedParametersText.Name = "_lbPreparedParametersText";
		this._statusStrip.Items.AddRange(new System.Windows.Forms.ToolStripItem[1] { this._lbPreparedParameters });
		resources.ApplyResources(this._statusStrip, "_statusStrip");
		this._statusStrip.Name = "_statusStrip";
		this._statusStrip.SizingGrip = false;
		this._lbPreparedParameters.Name = "_lbPreparedParameters";
		resources.ApplyResources(this._lbPreparedParameters, "_lbPreparedParameters");
		resources.ApplyResources(this._btnClearPreparedParameters, "_btnClearPreparedParameters");
		this._btnClearPreparedParameters.Name = "_btnClearPreparedParameters";
		this._btnClearPreparedParameters.UseVisualStyleBackColor = true;
		this._btnClearPreparedParameters.Click += new System.EventHandler(OnBtnClearPreparedParametersClick);
		resources.ApplyResources(this._btnSavePreparedParameters, "_btnSavePreparedParameters");
		this._btnSavePreparedParameters.Name = "_btnSavePreparedParameters";
		this._btnSavePreparedParameters.UseVisualStyleBackColor = true;
		this._btnSavePreparedParameters.Click += new System.EventHandler(OnBtnSavePreparedParametersClick);
		this._tmButton.Enabled = true;
		this._tmButton.Interval = 500;
		this._tmButton.Tick += new System.EventHandler(OnTmButtonTick);
		resources.ApplyResources(this.panel1, "panel1");
		this.panel1.BackColor = System.Drawing.SystemColors.Info;
		this.panel1.BorderStyle = System.Windows.Forms.BorderStyle.FixedSingle;
		this.panel1.Controls.Add(this.label4);
		this.panel1.Controls.Add(this.label3);
		this.panel1.Controls.Add(this.label2);
		this.panel1.Controls.Add(this.label1);
		this.panel1.Controls.Add(this._pbProjectValue);
		this.panel1.Controls.Add(this._pbPreparedValue);
		this.panel1.Controls.Add(this._pbOnlineValue);
		this.panel1.Name = "panel1";
		resources.ApplyResources(this.label4, "label4");
		this.label4.Name = "label4";
		resources.ApplyResources(this.label3, "label3");
		this.label3.Name = "label3";
		resources.ApplyResources(this.label2, "label2");
		this.label2.Name = "label2";
		resources.ApplyResources(this.label1, "label1");
		this.label1.Name = "label1";
		resources.ApplyResources(this._pbProjectValue, "_pbProjectValue");
		this._pbProjectValue.Name = "_pbProjectValue";
		this._pbProjectValue.TabStop = false;
		resources.ApplyResources(this._pbPreparedValue, "_pbPreparedValue");
		this._pbPreparedValue.Name = "_pbPreparedValue";
		this._pbPreparedValue.TabStop = false;
		resources.ApplyResources(this._pbOnlineValue, "_pbOnlineValue");
		this._pbOnlineValue.Name = "_pbOnlineValue";
		this._pbOnlineValue.TabStop = false;
		base.AcceptButton = this._closeButton;
		resources.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._closeButton;
		base.Controls.Add(this.panel1);
		base.Controls.Add(this._btnSavePreparedParameters);
		base.Controls.Add(this._btnClearPreparedParameters);
		base.Controls.Add(this._statusStrip);
		base.Controls.Add(this._lbPreparedParametersText);
		base.Controls.Add(this._closeButton);
		base.Controls.Add(this._parameterView);
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "EditParametersDialog";
		base.ShowInTaskbar = false;
		base.FormClosing += new System.Windows.Forms.FormClosingEventHandler(OnFormClosing);
		this._statusStrip.ResumeLayout(false);
		this._statusStrip.PerformLayout();
		this.panel1.ResumeLayout(false);
		this.panel1.PerformLayout();
		((System.ComponentModel.ISupportInitialize)this._pbProjectValue).EndInit();
		((System.ComponentModel.ISupportInitialize)this._pbPreparedValue).EndInit();
		((System.ComponentModel.ISupportInitialize)this._pbOnlineValue).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	public void Initialize(ICFCParameterPresenter presenter)
	{
		if (presenter == null)
		{
			throw new ArgumentNullException("presenter");
		}
		_presenter = presenter;
		_parameterView.MouseUp += OnParameterViewMouseUp;
		_parameterView.AfterEditCancelled += OnParameterViewAfterEditCancelled;
		UpdateButtonStates();
	}

	private void OnParameterViewAfterEditCancelled(object sender, TreeTableViewEditEventArgs e)
	{
		e.Node.BeginEdit(e.ColumnIndex);
	}

	private void OnParameterViewMouseUp(object sender, MouseEventArgs e)
	{
		TreeTableViewNode nodeAt = _parameterView.GetNodeAt(e.X, e.Y);
		if (nodeAt != null && nodeAt.View.GetModelNode(nodeAt) is ParameterNode { WatchBox: not null } parameterNode && parameterNode.WatchBox.Bounds.Contains(e.Location))
		{
			parameterNode.WatchBox.PrepareValue();
			_parameterView.AdjustColumnWidth(2, bConsiderHeaderText: true);
		}
	}

	public void SetParameters(IDictionary<ICFCParameter2, ICFCWatchBox> parameters)
	{
		if (_presenter == null)
		{
			throw new Exception("View has not been initialized yet.");
		}
		if (parameters == null)
		{
			throw new ArgumentNullException("parameters");
		}
		if (!base.IsDisposed)
		{
			_model = new ParameterModel(parameters, _presenter);
			_model.SetObject(_presenter.ProjectHandle, _presenter.ObjectGuid);
			_parameterView.Model = _model;
			_parameterView.ExpandAll();
		}
	}

	protected virtual void OnViewClosing()
	{
		if (this.ViewClosing != null)
		{
			this.ViewClosing(this, EventArgs.Empty);
		}
	}

	private void OnFormClosing(object sender, FormClosingEventArgs e)
	{
		CleanUp();
		OnViewClosing();
	}

	private void CleanUp()
	{
		int nModelColumnIndex;
		TreeTableViewNode focusedNode = _parameterView.GetFocusedNode(out nModelColumnIndex);
		if (focusedNode != null && focusedNode.IsEditing(nModelColumnIndex))
		{
			focusedNode.EndEdit(nModelColumnIndex, bCancel: true);
		}
		_parameterView.MouseUp -= OnParameterViewMouseUp;
		_parameterView.AfterEditCancelled -= OnParameterViewAfterEditCancelled;
		_tmButton.Stop();
	}

	private void OnCloseButtonClick(object sender, EventArgs e)
	{
		base.DialogResult = DialogResult.OK;
		Close();
	}

	private void _parameterView_ColumnClick(object sender, ColumnClickEventArgs e)
	{
		if (_model == null)
		{
			return;
		}
		_parameterView.StoreExpandedNodes();
		_ = e.Column;
		try
		{
			_parameterView.BeginUpdate();
			if (e.Column == _model.SortColumn)
			{
				if (_model.SortOrder == SortOrder.Ascending)
				{
					_model.Sort(e.Column, SortOrder.Descending);
				}
				else if (_model.SortOrder == SortOrder.Descending)
				{
					_model.Sort(e.Column, SortOrder.None);
				}
				else
				{
					_model.Sort(e.Column, SortOrder.Ascending);
				}
				_parameterView.SetColumnHeaderSortOrderIcon(e.Column, _model.SortOrder);
			}
			else
			{
				_parameterView.SetColumnHeaderSortOrderIcon(_model.SortColumn, SortOrder.None);
				_model.Sort(e.Column, SortOrder.Ascending);
				_parameterView.SetColumnHeaderSortOrderIcon(e.Column, _model.SortOrder);
			}
		}
		finally
		{
			_parameterView.RestoreExpandedNodes();
			_parameterView.EndUpdate();
		}
	}

	public void Execute()
	{
		this.CenterForm((IWin32Window)APEnvironment.FrameForm);
		Show((IWin32Window)APEnvironment.FrameForm);
	}

	private void OnBtnClearPreparedParametersClick(object sender, EventArgs e)
	{
		_presenter.ClearPreparedParameters();
	}

	private void OnBtnSavePreparedParametersClick(object sender, EventArgs e)
	{
		_presenter.SavePreparedParameters();
		UpdateButtonStates();
	}

	private void OnTmButtonTick(object sender, EventArgs e)
	{
		UpdateButtonStates();
	}

	private void UpdateButtonStates()
	{
		_btnSavePreparedParameters.Enabled = _presenter.CanSavePreparedParameters;
		int num = _presenter.PreparedParameters?.Count() ?? 0;
		if (num > 0)
		{
			_lbPreparedParameters.Text = string.Format(Strings.ParameterValuesPreparedInfoText, num);
			_btnClearPreparedParameters.Enabled = true;
		}
		else
		{
			_lbPreparedParameters.Text = string.Empty;
			_btnClearPreparedParameters.Enabled = false;
		}
	}

	void ICFCParameterView.Refresh()
	{
		Refresh();
		_parameterView.AdjustColumnWidth(2, bConsiderHeaderText: false);
	}

	[SpecialName]
	DialogResult ICFCParameterView.get_DialogResult()
	{
		return base.DialogResult;
	}

	void ICFCParameterView.Close()
	{
		Close();
	}
}
