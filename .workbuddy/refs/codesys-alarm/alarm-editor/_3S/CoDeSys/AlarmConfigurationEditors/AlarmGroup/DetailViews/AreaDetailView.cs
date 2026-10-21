using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews;

internal sealed class AreaDetailView : UserControl
{
	private class AreaDetailViewLayoutEngine : LayoutEngine
	{
		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			AreaDetailView obj = (AreaDetailView)container;
			int num = (DetailViewLayoutCommon.GetAvailableWidth(obj.Width) - 2 * DetailViewLayoutCommon.ComboboxWidth - 4 * DetailViewLayoutCommon.FillerWidth - 58) / 3;
			int labelWidth = DetailViewLayoutCommon.LabelWidth;
			int num2 = num + 23 + 6;
			Rectangle bounds = obj._tbExpression.Bounds;
			bounds.Width = num2;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbExpression.SetBounds(bounds);
			bounds = obj._tbLowerBound.Bounds;
			bounds.Width = num2;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbLowerBound.SetBounds(bounds);
			bounds = obj._tbHysteresis.Bounds;
			bounds.Width = num2;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbHysteresis.SetBounds(bounds);
			labelWidth += num2 + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._cmbOperatorLowerBound.Bounds;
			bounds.Width = DetailViewLayoutCommon.ComboboxWidth;
			bounds.X = labelWidth;
			obj._cmbOperatorLowerBound.Bounds = bounds;
			labelWidth += DetailViewLayoutCommon.ComboboxWidth + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._tbExpressionReadonly.Bounds;
			bounds.Width = num;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbExpressionReadonly.Bounds = bounds;
			labelWidth += num + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._cmbOperatorUpperBound.Bounds;
			bounds.Width = DetailViewLayoutCommon.ComboboxWidth;
			bounds.X = labelWidth;
			obj._cmbOperatorUpperBound.Bounds = bounds;
			labelWidth += DetailViewLayoutCommon.ComboboxWidth + DetailViewLayoutCommon.FillerWidth;
			bounds = obj._tbUpperBound.Bounds;
			bounds.Width = num2;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbUpperBound.SetBounds(bounds);
			int width = DetailViewLayoutCommon.LabelWidth - DetailViewLayoutCommon.ScaleHorizontally(3);
			bounds = obj._lbExpression.Bounds;
			bounds.Width = width;
			obj._lbExpression.Bounds = bounds;
			bounds = obj._lbArea.Bounds;
			bounds.Width = width;
			obj._lbArea.Bounds = bounds;
			bounds = obj._lbHysteresis.Bounds;
			bounds.Width = width;
			obj._lbHysteresis.Bounds = bounds;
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

	private ComboBox _cmbOperatorLowerBound;

	private SingleLineIECTextEditorControl _tbUpperBound;

	private Label _lbArea;

	private SingleLineIECTextEditorControl _tbLowerBound;

	private TextBox _tbExpressionReadonly;

	private ComboBox _cmbOperatorUpperBound;

	private SingleLineIECTextEditorControl _tbHysteresis;

	private IContainer components;

	private AreaDetailViewLayoutEngine _layoutEngine;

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

	internal SingleLineIECTextEditorControl TextBoxLowerBoundExpression => _tbLowerBound;

	internal Control ComboBoxLowerBoundOperator => _cmbOperatorLowerBound;

	internal SingleLineIECTextEditorControl TextBoxUpperBoundExpression => _tbUpperBound;

	internal Control ComboBoxUpperBoundOperator => _cmbOperatorUpperBound;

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
				_layoutEngine = new AreaDetailViewLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public AreaDetailView()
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.AreaDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._tbExpression = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._lbExpression = new System.Windows.Forms.Label();
		this._lbHysteresis = new System.Windows.Forms.Label();
		this._cmbOperatorLowerBound = new System.Windows.Forms.ComboBox();
		this._tbUpperBound = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._lbArea = new System.Windows.Forms.Label();
		this._tbLowerBound = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._tbExpressionReadonly = new System.Windows.Forms.TextBox();
		this._cmbOperatorUpperBound = new System.Windows.Forms.ComboBox();
		this._tbHysteresis = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbExpression, "_tbExpression");
		this._tbExpression.Name = "_tbExpression";
		componentResourceManager.ApplyResources(this._lbExpression, "_lbExpression");
		this._lbExpression.Name = "_lbExpression";
		componentResourceManager.ApplyResources(this._lbHysteresis, "_lbHysteresis");
		this._lbHysteresis.Name = "_lbHysteresis";
		this._cmbOperatorLowerBound.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbOperatorLowerBound.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._cmbOperatorLowerBound, "_cmbOperatorLowerBound");
		this._cmbOperatorLowerBound.Name = "_cmbOperatorLowerBound";
		this._cmbOperatorLowerBound.SelectedIndexChanged += new System.EventHandler(_cmbOperatorLowerBound_SelectedIndexChanged);
		componentResourceManager.ApplyResources(this._tbUpperBound, "_tbUpperBound");
		this._tbUpperBound.Name = "_tbUpperBound";
		componentResourceManager.ApplyResources(this._lbArea, "_lbArea");
		this._lbArea.Name = "_lbArea";
		componentResourceManager.ApplyResources(this._tbLowerBound, "_tbLowerBound");
		this._tbLowerBound.Name = "_tbLowerBound";
		componentResourceManager.ApplyResources(this._tbExpressionReadonly, "_tbExpressionReadonly");
		this._tbExpressionReadonly.Name = "_tbExpressionReadonly";
		this._tbExpressionReadonly.ReadOnly = true;
		this._cmbOperatorUpperBound.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbOperatorUpperBound.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._cmbOperatorUpperBound, "_cmbOperatorUpperBound");
		this._cmbOperatorUpperBound.Name = "_cmbOperatorUpperBound";
		this._cmbOperatorUpperBound.SelectedIndexChanged += new System.EventHandler(_cmbOperatorUpperBound_SelectedIndexChanged);
		componentResourceManager.ApplyResources(this._tbHysteresis, "_tbHysteresis");
		this._tbHysteresis.Name = "_tbHysteresis";
		base.Controls.Add(this._tbHysteresis);
		base.Controls.Add(this._cmbOperatorUpperBound);
		base.Controls.Add(this._tbExpressionReadonly);
		base.Controls.Add(this._tbLowerBound);
		base.Controls.Add(this._lbArea);
		base.Controls.Add(this._tbUpperBound);
		base.Controls.Add(this._cmbOperatorLowerBound);
		base.Controls.Add(this._lbHysteresis);
		base.Controls.Add(this._lbExpression);
		base.Controls.Add(this._tbExpression);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "AreaDetailView";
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

	private void _cmbOperatorLowerBound_SelectedIndexChanged(object sender, EventArgs e)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			OperatorAdapter operatorAdapter = (OperatorAdapter)_cmbOperatorLowerBound.SelectedItem;
			_alarmGroupObjectEditorViewListener.LowerBoundOperatorChanged(_observationType, operatorAdapter);
		}
	}

	private void _tbLowerBound_TextChanged(object sender, EventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.LowerBoundExpressionChanged(_observationType, _tbLowerBound.Text);
		}
	}

	private void _cmbOperatorUpperBound_SelectedIndexChanged(object sender, EventArgs e)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			OperatorAdapter operatorAdapter = (OperatorAdapter)_cmbOperatorUpperBound.SelectedItem;
			_alarmGroupObjectEditorViewListener.UpperBoundOperatorChanged(_observationType, operatorAdapter);
		}
	}

	private void _tbUpperBound_TextChanged(object sender, EventArgs e)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.UpperBoundExpressionChanged(_observationType, _tbUpperBound.Text);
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
		_tbLowerBound.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbUpperBound.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbHysteresis.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbExpression.AttachEventHandler(_tbExpression_TextChanged);
		_tbLowerBound.AttachEventHandler(_tbLowerBound_TextChanged);
		_tbUpperBound.AttachEventHandler(_tbUpperBound_TextChanged);
		_tbHysteresis.AttachEventHandler(_tbHysteresis_TextChanged);
	}

	internal void SetSupportedOperators(IAreaObservation areaObservation, OperatorAdapter[] lowerBoundsOperators, OperatorAdapter[] upperBoundsOperators)
	{
		_bFromController = true;
		try
		{
			FillComboBox(_cmbOperatorLowerBound, lowerBoundsOperators);
			FillComboBox(_cmbOperatorUpperBound, upperBoundsOperators);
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
			_tbExpressionReadonly.Text = stExpression;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void LowerBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		_bFromController = true;
		try
		{
			_cmbOperatorLowerBound.SelectedItem = operatorAdapter;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void LowerBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		_bFromController = true;
		try
		{
			_tbLowerBound.Text = stExpression;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void UpperBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter)
	{
		_bFromController = true;
		try
		{
			_cmbOperatorUpperBound.SelectedItem = operatorAdapter;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void UpperBoundExpressionChanged(ObservationType observationType, string stExpression)
	{
		_bFromController = true;
		try
		{
			_tbUpperBound.Text = stExpression;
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

	private void FillComboBox(ComboBox comboBox, OperatorAdapter[] operators)
	{
		comboBox.Items.Clear();
		if (operators != null)
		{
			for (int i = 0; i < operators.Length; i++)
			{
				comboBox.Items.Add(operators[i]);
			}
		}
	}
}
