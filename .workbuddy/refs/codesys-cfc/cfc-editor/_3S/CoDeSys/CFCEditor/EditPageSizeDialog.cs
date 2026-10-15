using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_page_size.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/edit_page_size.htm")]
public class EditPageSizeDialog : Form
{
	private IContainer components;

	private TextBox _widthTextBox;

	private TextBox _heightTextBox;

	private Button _cancelButton;

	private Button _okButton;

	private CheckBox _setAsDefaultCheckBox;

	private TextBox _marginWidthTextBox;

	internal Size PageSize => new Size(int.Parse(_widthTextBox.Text), int.Parse(_heightTextBox.Text));

	internal int MarginWidth => int.Parse(_marginWidthTextBox.Text);

	internal bool SetAsDefault => _setAsDefaultCheckBox.Checked;

	public EditPageSizeDialog()
	{
		InitializeComponent();
	}

	internal void Initialize(Size pageSize, int marginWidth)
	{
		_widthTextBox.Text = pageSize.Width.ToString();
		_heightTextBox.Text = pageSize.Height.ToString();
		_marginWidthTextBox.Text = marginWidth.ToString();
	}

	private void OnOkButtonClick(object sender, EventArgs e)
	{
		if (!int.TryParse(_widthTextBox.Text, out var result) || result < 24 || result > 1024)
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.PageSizeWidthRange);
			_widthTextBox.Focus();
			base.DialogResult = DialogResult.None;
			return;
		}
		if (!int.TryParse(_heightTextBox.Text, out var result2) || result2 < 24 || result2 > 1024)
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.PageSizeHeightRange);
			_heightTextBox.Focus();
			base.DialogResult = DialogResult.None;
			return;
		}
		int num = Math.Min(6, result / 4);
		int num2 = Math.Max(6, result / 4);
		if (!int.TryParse(_marginWidthTextBox.Text, out var result3) || result3 < num || result3 > num2)
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(string.Format(Strings.PageSizeMarginRange, num, num2));
			_marginWidthTextBox.Focus();
			base.DialogResult = DialogResult.None;
		}
		else
		{
			base.DialogResult = DialogResult.OK;
		}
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.EditPageSizeDialog));
		this._widthTextBox = new System.Windows.Forms.TextBox();
		this._heightTextBox = new System.Windows.Forms.TextBox();
		this._cancelButton = new System.Windows.Forms.Button();
		this._okButton = new System.Windows.Forms.Button();
		this._setAsDefaultCheckBox = new System.Windows.Forms.CheckBox();
		this._marginWidthTextBox = new System.Windows.Forms.TextBox();
		System.Windows.Forms.Label label = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label2 = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label3 = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label4 = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label5 = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label6 = new System.Windows.Forms.Label();
		System.Windows.Forms.Label label7 = new System.Windows.Forms.Label();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(label, "label1");
		label.Name = "label1";
		componentResourceManager.ApplyResources(label2, "label2");
		label2.Name = "label2";
		componentResourceManager.ApplyResources(label3, "label3");
		label3.Name = "label3";
		componentResourceManager.ApplyResources(label4, "label4");
		label4.Name = "label4";
		componentResourceManager.ApplyResources(label5, "label8");
		label5.Name = "label8";
		componentResourceManager.ApplyResources(label6, "label5");
		label6.Name = "label5";
		componentResourceManager.ApplyResources(label7, "label6");
		label7.Name = "label6";
		componentResourceManager.ApplyResources(this._widthTextBox, "_widthTextBox");
		this._widthTextBox.Name = "_widthTextBox";
		componentResourceManager.ApplyResources(this._heightTextBox, "_heightTextBox");
		this._heightTextBox.Name = "_heightTextBox";
		this._cancelButton.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._cancelButton, "_cancelButton");
		this._cancelButton.Name = "_cancelButton";
		this._cancelButton.UseVisualStyleBackColor = true;
		this._okButton.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._okButton, "_okButton");
		this._okButton.Name = "_okButton";
		this._okButton.UseVisualStyleBackColor = true;
		this._okButton.Click += new System.EventHandler(OnOkButtonClick);
		componentResourceManager.ApplyResources(this._setAsDefaultCheckBox, "_setAsDefaultCheckBox");
		this._setAsDefaultCheckBox.Name = "_setAsDefaultCheckBox";
		this._setAsDefaultCheckBox.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._marginWidthTextBox, "_marginWidthTextBox");
		this._marginWidthTextBox.Name = "_marginWidthTextBox";
		base.AcceptButton = this._okButton;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._cancelButton;
		base.Controls.Add(label7);
		base.Controls.Add(label6);
		base.Controls.Add(this._marginWidthTextBox);
		base.Controls.Add(this._setAsDefaultCheckBox);
		base.Controls.Add(this._okButton);
		base.Controls.Add(this._cancelButton);
		base.Controls.Add(label5);
		base.Controls.Add(label4);
		base.Controls.Add(label3);
		base.Controls.Add(label2);
		base.Controls.Add(this._heightTextBox);
		base.Controls.Add(label);
		base.Controls.Add(this._widthTextBox);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "EditPageSizeDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
