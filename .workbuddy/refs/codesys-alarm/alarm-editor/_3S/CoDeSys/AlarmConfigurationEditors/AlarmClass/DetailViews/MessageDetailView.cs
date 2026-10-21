using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews;

internal sealed class MessageDetailView : UserControl
{
	private IAlarmClassObjectEditorViewListener _alarmClassObjectEditorViewListener;

	private bool _bFromController;

	private ToolTip _toolTip;

	private TextBox _tbMessage;

	private IContainer components;

	internal TextBox TextBoxMessage => _tbMessage;

	internal IAlarmClassObjectEditorViewListener AlarmClassObjectEditorViewListener
	{
		set
		{
			_alarmClassObjectEditorViewListener = value;
		}
	}

	public MessageDetailView()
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.MessageDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._tbMessage = new System.Windows.Forms.TextBox();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbMessage, "_tbMessage");
		this._tbMessage.Name = "_tbMessage";
		this._tbMessage.TextChanged += new System.EventHandler(_tbMessage_TextChanged);
		base.Controls.Add(this._tbMessage);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "MessageDetailView";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _tbMessage_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.MessageChanged(_tbMessage.Text);
		}
	}

	internal void MessageChanged(string stMessage)
	{
		_bFromController = true;
		try
		{
			_tbMessage.Text = stMessage;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
