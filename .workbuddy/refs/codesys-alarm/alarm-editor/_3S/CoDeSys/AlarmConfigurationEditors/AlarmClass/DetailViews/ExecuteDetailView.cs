using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews;

internal sealed class ExecuteDetailView : UserControl
{
	private IAlarmClassObjectEditorViewListener _alarmClassObjectEditorViewListener;

	private bool _bFromController;

	private ToolTip _toolTip;

	private Button _btSelectExecutable;

	private Label _lbExecutable;

	private TextBox _tbExecutable;

	private Label _lbParameter;

	private TextBox _tbParameter;

	private IContainer components;

	internal TextBox TextBoxExecutable => _tbExecutable;

	internal TextBox TextBoxParameter => _tbParameter;

	internal IAlarmClassObjectEditorViewListener AlarmClassObjectEditorViewListener
	{
		set
		{
			_alarmClassObjectEditorViewListener = value;
		}
	}

	public ExecuteDetailView()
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.ExecuteDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._btSelectExecutable = new System.Windows.Forms.Button();
		this._lbExecutable = new System.Windows.Forms.Label();
		this._tbExecutable = new System.Windows.Forms.TextBox();
		this._lbParameter = new System.Windows.Forms.Label();
		this._tbParameter = new System.Windows.Forms.TextBox();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._btSelectExecutable, "_btSelectExecutable");
		this._btSelectExecutable.Name = "_btSelectExecutable";
		this._btSelectExecutable.UseVisualStyleBackColor = true;
		this._btSelectExecutable.Click += new System.EventHandler(_btSelectExecutable_Click);
		componentResourceManager.ApplyResources(this._lbExecutable, "_lbExecutable");
		this._lbExecutable.Name = "_lbExecutable";
		componentResourceManager.ApplyResources(this._tbExecutable, "_tbExecutable");
		this._tbExecutable.Name = "_tbExecutable";
		this._tbExecutable.TextChanged += new System.EventHandler(_tbExecutable_TextChanged);
		componentResourceManager.ApplyResources(this._lbParameter, "_lbParameter");
		this._lbParameter.Name = "_lbParameter";
		componentResourceManager.ApplyResources(this._tbParameter, "_tbParameter");
		this._tbParameter.Name = "_tbParameter";
		this._tbParameter.TextChanged += new System.EventHandler(_tbParameter_TextChanged);
		base.Controls.Add(this._tbParameter);
		base.Controls.Add(this._lbParameter);
		base.Controls.Add(this._btSelectExecutable);
		base.Controls.Add(this._lbExecutable);
		base.Controls.Add(this._tbExecutable);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "ExecuteDetailView";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _tbExecutable_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.ExecutableChanged(_tbExecutable.Text);
		}
	}

	private void _tbParameter_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.ParametersChanged(_tbParameter.Text);
		}
	}

	private void _btSelectExecutable_Click(object sender, EventArgs e)
	{
		_alarmClassObjectEditorViewListener.SelectExecutable(this);
	}

	internal void ExecutableChanged(string stExecutable)
	{
		_bFromController = true;
		try
		{
			_tbExecutable.Text = stExecutable;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ParametersChanged(string stParameters)
	{
		_bFromController = true;
		try
		{
			_tbParameter.Text = stParameters;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
