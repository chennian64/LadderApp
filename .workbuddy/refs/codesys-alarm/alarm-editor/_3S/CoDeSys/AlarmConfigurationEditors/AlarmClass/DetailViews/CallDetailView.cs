using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews;

public class CallDetailView : UserControl
{
	private class CallDetailViewLayoutEngine : LayoutEngine
	{
		private float _fScaleFactorX;

		private float _fScaleFactorY;

		internal CallDetailViewLayoutEngine()
		{
			SizeF scalingFactors = ScalingMeasuringForm.ScalingFactors;
			_fScaleFactorX = scalingFactors.Width;
			_fScaleFactorY = scalingFactors.Height;
		}

		private int ScaleHorizontally(int iWidth)
		{
			return (int)((float)iWidth * _fScaleFactorX);
		}

		private int ScaleVertically(int iHeight)
		{
			return (int)((float)iHeight * _fScaleFactorY);
		}

		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			CallDetailView callDetailView = (CallDetailView)container;
			int width = TextRenderer.MeasureText(callDetailView._lbFbInstance.Text, callDetailView._lbFbInstance.Font).Width;
			int num = ScaleHorizontally(15);
			int num2 = 0;
			int num3 = ScaleHorizontally(5);
			int width2 = callDetailView.Width - num2 - num3 - width - num;
			int x = num2 + width + num;
			Rectangle bounds = callDetailView._fbInstanceControl.Bounds;
			bounds.Width = width2;
			bounds.X = x;
			bounds.Height = ScaleVertically(25);
			callDetailView._fbInstanceControl.SetBounds(bounds);
			bounds = callDetailView._gbAdditionalParameter.Bounds;
			bounds.Width = callDetailView.Width - num2 - num3;
			bounds.X = num2;
			bounds.Y = ScaleVertically(40);
			bounds.Height = callDetailView.Height - ScaleVertically(40);
			callDetailView._gbAdditionalParameter.Bounds = bounds;
			bounds = callDetailView._lbFbInstance.Bounds;
			bounds.Width = width;
			callDetailView._lbFbInstance.Bounds = bounds;
			return false;
		}
	}

	private IAlarmClassObjectEditorViewListener _alarmClassObjectEditorViewListener;

	private bool _bFromController;

	private ToolTip _toolTip;

	private Label _lbFbInstance;

	private GroupBox _gbAdditionalParameter;

	private ColumnWidthPreservingTreeTable _tblAdditionalParameter;

	private SingleLineIECTextEditorControl _fbInstanceControl;

	private IContainer components;

	private ErrorProvider _errorProvider;

	private CallDetailViewLayoutEngine _layoutEngine;

	internal SingleLineIECTextEditorControl TextBoxFBInstance => _fbInstanceControl;

	internal GroupBox GroupBox => _gbAdditionalParameter;

	internal ColumnWidthPreservingTreeTable TableAdditionalParameter => _tblAdditionalParameter;

	internal IAlarmClassObjectEditorViewListener AlarmClassObjectEditorViewListener
	{
		set
		{
			_alarmClassObjectEditorViewListener = value;
		}
	}

	public override LayoutEngine LayoutEngine
	{
		get
		{
			if (_layoutEngine == null)
			{
				_layoutEngine = new CallDetailViewLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public CallDetailView()
	{
		InitializeComponent();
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

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.CallDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._lbFbInstance = new System.Windows.Forms.Label();
		this._gbAdditionalParameter = new System.Windows.Forms.GroupBox();
		this._errorProvider = new System.Windows.Forms.ErrorProvider(this.components);
		this._fbInstanceControl = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._tblAdditionalParameter = new _3S.CoDeSys.AlarmConfigurationEditors.Common.ColumnWidthPreservingTreeTable();
		this._gbAdditionalParameter.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).BeginInit();
		base.SuspendLayout();
		resources.ApplyResources(this._lbFbInstance, "_lbFbInstance");
		this._lbFbInstance.Name = "_lbFbInstance";
		resources.ApplyResources(this._gbAdditionalParameter, "_gbAdditionalParameter");
		this._gbAdditionalParameter.Controls.Add(this._tblAdditionalParameter);
		this._errorProvider.SetIconAlignment(this._gbAdditionalParameter, (System.Windows.Forms.ErrorIconAlignment)resources.GetObject("_gbAdditionalParameter.IconAlignment"));
		this._errorProvider.SetIconPadding(this._gbAdditionalParameter, (int)resources.GetObject("_gbAdditionalParameter.IconPadding"));
		this._gbAdditionalParameter.Name = "_gbAdditionalParameter";
		this._gbAdditionalParameter.TabStop = false;
		this._errorProvider.BlinkStyle = System.Windows.Forms.ErrorBlinkStyle.NeverBlink;
		this._errorProvider.ContainerControl = this;
		resources.ApplyResources(this._fbInstanceControl, "_fbInstanceControl");
		this._fbInstanceControl.Name = "_fbInstanceControl";
		resources.ApplyResources(this._tblAdditionalParameter, "_tblAdditionalParameter");
		this._tblAdditionalParameter.BackColor = System.Drawing.SystemColors.Window;
		this._tblAdditionalParameter.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._tblAdditionalParameter.DoNotShrinkColumnsAutomatically = false;
		this._tblAdditionalParameter.ForceFocusOnClick = false;
		this._tblAdditionalParameter.GridLines = true;
		this._tblAdditionalParameter.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._tblAdditionalParameter.HideSelection = false;
		this._tblAdditionalParameter.ImmediateEdit = true;
		this._tblAdditionalParameter.Indent = 20;
		this._tblAdditionalParameter.KeepColumnWidthsAdjusted = true;
		this._tblAdditionalParameter.Model = null;
		this._tblAdditionalParameter.MultiSelect = true;
		this._tblAdditionalParameter.Name = "_tblAdditionalParameter";
		this._tblAdditionalParameter.OpenEditOnDblClk = true;
		this._tblAdditionalParameter.ReadOnly = false;
		this._tblAdditionalParameter.Scrollable = true;
		this._tblAdditionalParameter.ShowLines = false;
		this._tblAdditionalParameter.ShowPlusMinus = false;
		this._tblAdditionalParameter.ShowRootLines = false;
		base.Controls.Add(this._fbInstanceControl);
		base.Controls.Add(this._gbAdditionalParameter);
		base.Controls.Add(this._lbFbInstance);
		resources.ApplyResources(this, "$this");
		base.Name = "CallDetailView";
		this._gbAdditionalParameter.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._errorProvider).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	internal void InitializeIntellisense(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		_fbInstanceControl.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_fbInstanceControl.AttachEventHandler(_tbFbInstance_TextChanged);
	}

	internal void InvalidPOUType(string stErrMsg)
	{
		_errorProvider.SetError(_gbAdditionalParameter, stErrMsg);
	}

	private void _tbFbInstance_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.FunctionblockInstanceChanged(_fbInstanceControl.Text);
		}
	}

	internal void FunctionblockInstanceChanged(string stFunctionblockInstance)
	{
		_bFromController = true;
		try
		{
			_fbInstanceControl.Text = stFunctionblockInstance;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
