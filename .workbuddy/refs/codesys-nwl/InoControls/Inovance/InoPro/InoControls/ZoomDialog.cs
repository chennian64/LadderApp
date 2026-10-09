using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ZoomDialog : Form
{
	private float _fZoomFactor;

	private IContainer components;

	private Button _cancelButton;

	private Button _okButton;

	private TextBox _textBox;

	private Label label1;

	public float ZoomFactor
	{
		get
		{
			return _fZoomFactor;
		}
		set
		{
			_fZoomFactor = value;
		}
	}

	public ZoomDialog()
	{
		InitializeComponent();
	}

	private void _textBox_TextChanged(object sender, EventArgs e)
	{
		_okButton.Enabled = float.TryParse(_textBox.Text, out _fZoomFactor) && _fZoomFactor >= 10f && _fZoomFactor <= 400f;
		_fZoomFactor /= 100f;
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_textBox.Text = (100f * _fZoomFactor).ToString();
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(Inovance.InoPro.InoControls.ZoomDialog));
		this._textBox = new System.Windows.Forms.TextBox();
		this._cancelButton = new System.Windows.Forms.Button();
		this._okButton = new System.Windows.Forms.Button();
		this.label1 = new System.Windows.Forms.Label();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._textBox, "_textBox");
		this._textBox.Name = "_textBox";
		this._textBox.TextChanged += new System.EventHandler(_textBox_TextChanged);
		this._cancelButton.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._cancelButton, "_cancelButton");
		this._cancelButton.Name = "_cancelButton";
		this._cancelButton.UseVisualStyleBackColor = true;
		this._okButton.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._okButton, "_okButton");
		this._okButton.Name = "_okButton";
		this._okButton.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this.label1, "label1");
		this.label1.Name = "label1";
		base.AcceptButton = this._okButton;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._cancelButton;
		base.Controls.Add(this.label1);
		base.Controls.Add(this._okButton);
		base.Controls.Add(this._cancelButton);
		base.Controls.Add(this._textBox);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "ZoomDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
