using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews;

internal sealed class HysteresisDetailView : UserControl
{
	private class HysteresisDetailViewLayoutEngine : LayoutEngine
	{
		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			HysteresisDetailView obj = (HysteresisDetailView)container;
			int digitalViewTextBoxWidth = DetailViewLayoutCommon.GetDigitalViewTextBoxWidth(DetailViewLayoutCommon.GetAvailableWidth(obj.Width));
			int labelWidth = DetailViewLayoutCommon.LabelWidth;
			Rectangle bounds = obj._tbExpression.Bounds;
			bounds.Width = digitalViewTextBoxWidth;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbExpression.SetBounds(bounds);
			bounds = obj._tbHysteresis.Bounds;
			bounds.Width = digitalViewTextBoxWidth;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbHysteresis.SetBounds(bounds);
			labelWidth += digitalViewTextBoxWidth + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._cmbOperator.Bounds;
			bounds.Width = DetailViewLayoutCommon.ComboboxWidth;
			bounds.X = labelWidth;
			obj._cmbOperator.Bounds = bounds;
			labelWidth += DetailViewLayoutCommon.ComboboxWidth + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._tbCompareWith.Bounds;
			bounds.Width = digitalViewTextBoxWidth;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbCompareWith.SetBounds(bounds);
			return false;
		}
	}

	private IAlarmGroupObjectEditorViewListener _alarmGroupObjectEditorViewListener;

	private bool _bFromController;

	private ObservationType _observationType;

	private ToolTip _toolTip;

	private SingleLineIECTextEditorControl _tbExpression;

	private Label _lbExpression;

	private Label _lbHysteresis;

	private ComboBox _cmbOperator;

	private SingleLineIECTextEditorControl _tbCompareWith;

	private SingleLineIECTextEditorControl _tbHysteresis;

	private IContainer components;

	private HysteresisDetailViewLayoutEngine _layoutEngine;

	internal ObservationType ObservationType
	{
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_observationType = value;
		}
	}

	internal SingleLineIECTextEditorControl TextBoxExpression => _tbExpression;

	internal SingleLineIECTextEditorControl TextBoxExpressionToCompareWith => _tbCompareWith;

	internal Control ComboBoxOperator => _cmbOperator;

	internal SingleLineIECTextEditorControl TextBoxHysteresis => _tbHysteresis;

	internal IAlarmGroupObjectEditorViewListener AlarmGroupObjectEditorViewListener
	{
		set
		{
			_alarmGroupObjectEditorViewListener = value;
		}
	}

	public override LayoutEngine LayoutEngine
	{
		get
		{
			if (_layoutEngine == null)
			{
				_layoutEngine = new HysteresisDetailViewLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public HysteresisDetailView()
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.HysteresisDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._tbExpression = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._lbExpression = new System.Windows.Forms.Label();
		this._lbHysteresis = new System.Windows.Forms.Label();
		this._cmbOperator = new System.Windows.Forms.ComboBox();
		this._tbCompareWith = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._tbHysteresis = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbExpression, "_tbExpression");
		this._tbExpression.Name = "_tbExpression";
		componentResourceManager.ApplyResources(this._lbExpression, "_lbExpression");
		this._lbExpression.Name = "_lbExpression";
		componentResourceManager.ApplyResources(this._lbHysteresis, "_lbHysteresis");
		this._lbHysteresis.Name = "_lbHysteresis";
		this._cmbOperator.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbOperator.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._cmbOperator, "_cmbOperator");
		this._cmbOperator.Name = "_cmbOperator";
		this._cmbOperator.SelectedIndexChanged += new System.EventHandler(_cmbOperator_SelectedIndexChanged);
		componentResourceManager.ApplyResources(this._tbCompareWith, "_tbCompareWith");
		this._tbCompareWith.Name = "_tbCompareWith";
		componentResourceManager.ApplyResources(this._tbHysteresis, "_tbHysteresis");
		this._tbHysteresis.Name = "_tbHysteresis";
		base.Controls.Add(this._tbHysteresis);
		base.Controls.Add(this._tbCompareWith);
		base.Controls.Add(this._cmbOperator);
		base.Controls.Add(this._lbHysteresis);
		base.Controls.Add(this._lbExpression);
		base.Controls.Add(this._tbExpression);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "HysteresisDetailView";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _tbExpression_TextChanged(object sender, EventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.ObservedExpressionChanged(_observationType, _tbExpression.Text);
		}
	}

	private void _cmbOperator_SelectedIndexChanged(object sender, EventArgs e)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			OperatorAdapter operatorAdapter = (OperatorAdapter)_cmbOperator.SelectedItem;
			_alarmGroupObjectEditorViewListener.CompareOperatorChanged(_observationType, operatorAdapter);
		}
	}

	private void _tbCompareWith_TextChanged(object sender, EventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.CompareExpressionChanged(_observationType, _tbCompareWith.Text);
		}
	}

	private void _tbHysteresis_TextChanged(object sender, EventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.HysteresisExpressionChanged(_observationType, _tbHysteresis.Text);
		}
	}

	internal void InitializeIntellisenseNumericObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		_tbExpression.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbCompareWith.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbHysteresis.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbExpression.AttachEventHandler(_tbExpression_TextChanged);
		_tbCompareWith.AttachEventHandler(_tbCompareWith_TextChanged);
		_tbHysteresis.AttachEventHandler(_tbHysteresis_TextChanged);
	}

	internal void SetSupportedOperators(OperatorAdapter[] operatorAdapter)
	{
		_bFromController = true;
		try
		{
			_cmbOperator.Items.Clear();
			if (operatorAdapter != null)
			{
				for (int i = 0; i < operatorAdapter.Length; i++)
				{
					_cmbOperator.Items.Add(operatorAdapter[i]);
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void ObservedExpressionChanged(string stExpression)
	{
		_bFromController = true;
		try
		{
			_tbExpression.Text = stExpression;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void SetOperator(OperatorAdapter operatorAdapter)
	{
		_bFromController = true;
		try
		{
			_cmbOperator.SelectedItem = operatorAdapter;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void CompareExpressionChanged(string stExpression)
	{
		_bFromController = true;
		try
		{
			_tbCompareWith.Text = stExpression;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void HysteresisExpressionChanged(string stExpression)
	{
		_bFromController = true;
		try
		{
			_tbHysteresis.Text = stExpression;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
