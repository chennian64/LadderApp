using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews;

internal sealed class ChangeDetailView : UserControl
{
	private class ChangeDetailViewLayoutEngine : LayoutEngine
	{
		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			ChangeDetailView obj = (ChangeDetailView)container;
			int digitalViewTextBoxWidth = DetailViewLayoutCommon.GetDigitalViewTextBoxWidth(DetailViewLayoutCommon.GetAvailableWidth(obj.Width));
			int labelWidth = DetailViewLayoutCommon.LabelWidth;
			Rectangle bounds = obj._tbExpression.Bounds;
			bounds.Width = digitalViewTextBoxWidth;
			bounds.X = labelWidth;
			bounds.Height = DetailViewLayoutCommon.TextboxHeight;
			obj._tbExpression.SetBounds(bounds);
			return false;
		}
	}

	private IAlarmGroupObjectEditorViewListener _alarmGroupObjectEditorViewListener;

	private bool _bFromController;

	private ToolTip _toolTip;

	private SingleLineIECTextEditorControl _tbExpression;

	private Label _lbExpression;

	private IContainer components;

	private ChangeDetailViewLayoutEngine _layoutEngine;

	internal SingleLineIECTextEditorControl TextBoxExpression => _tbExpression;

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
				_layoutEngine = new ChangeDetailViewLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public ChangeDetailView()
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews.ChangeDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._tbExpression = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._lbExpression = new System.Windows.Forms.Label();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbExpression, "_tbExpression");
		this._tbExpression.Name = "_tbExpression";
		componentResourceManager.ApplyResources(this._lbExpression, "_lbExpression");
		this._lbExpression.Name = "_lbExpression";
		base.Controls.Add(this._lbExpression);
		base.Controls.Add(this._tbExpression);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "ChangeDetailView";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _tbExpression_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmGroupObjectEditorViewListener.ObservedExpressionChanged((ObservationType)5, _tbExpression.Text);
		}
	}

	public void InitializeIntellisenseAnyTypeObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		_tbExpression.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intellisenseCategories, alarmObjectEditorModelListener);
		_tbExpression.AttachEventHandler(_tbExpression_TextChanged);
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
}
