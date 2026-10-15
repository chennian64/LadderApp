using System;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_set_execution_order.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Set_Execution_Order.htm")]
public class SetExecutionOrderDialog : Form
{
	private int _currentOrder;

	private int _minimumOrder;

	private int _maximumOrder;

	private int _newOrder;

	private IContainer components;

	private Label _newLabel;

	private TextBox _newTextBox;

	private TextBox _currentTextBox;

	private Button _cancelButton;

	private Button _okButton;

	internal int NewOrder => _newOrder;

	public SetExecutionOrderDialog()
	{
		InitializeComponent();
	}

	internal void Initialize(int currentOrder, int minimumOrder, int maximumOrder)
	{
		_currentOrder = currentOrder;
		_minimumOrder = minimumOrder;
		_maximumOrder = maximumOrder;
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_currentTextBox.Text = _currentOrder.ToString();
		_newLabel.Text = string.Format(_newLabel.Text, _minimumOrder.ToString(), _maximumOrder.ToString());
		_newTextBox.Text = _currentOrder.ToString();
	}

	private void _newTextBox_TextChanged(object sender, EventArgs e)
	{
		_okButton.Enabled = int.TryParse(_newTextBox.Text, out _newOrder) && _newOrder >= _minimumOrder && _newOrder <= _maximumOrder;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.SetExecutionOrderDialog));
		this._newLabel = new System.Windows.Forms.Label();
		this._newTextBox = new System.Windows.Forms.TextBox();
		this._currentTextBox = new System.Windows.Forms.TextBox();
		this._cancelButton = new System.Windows.Forms.Button();
		this._okButton = new System.Windows.Forms.Button();
		System.Windows.Forms.Label label = new System.Windows.Forms.Label();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(label, "label1");
		label.Name = "label1";
		componentResourceManager.ApplyResources(this._newLabel, "_newLabel");
		this._newLabel.Name = "_newLabel";
		componentResourceManager.ApplyResources(this._newTextBox, "_newTextBox");
		this._newTextBox.Name = "_newTextBox";
		this._newTextBox.TextChanged += new System.EventHandler(_newTextBox_TextChanged);
		componentResourceManager.ApplyResources(this._currentTextBox, "_currentTextBox");
		this._currentTextBox.Name = "_currentTextBox";
		this._currentTextBox.ReadOnly = true;
		this._cancelButton.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._cancelButton, "_cancelButton");
		this._cancelButton.Name = "_cancelButton";
		this._cancelButton.UseVisualStyleBackColor = true;
		this._okButton.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._okButton, "_okButton");
		this._okButton.Name = "_okButton";
		this._okButton.UseVisualStyleBackColor = true;
		base.AcceptButton = this._okButton;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._cancelButton;
		base.Controls.Add(this._okButton);
		base.Controls.Add(this._cancelButton);
		base.Controls.Add(label);
		base.Controls.Add(this._currentTextBox);
		base.Controls.Add(this._newTextBox);
		base.Controls.Add(this._newLabel);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "SetExecutionOrderDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
