using System;
using System.ComponentModel;
using System.Resources;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

public class AlarmConfigurationWizardPage : UserControl, IValidateableControl
{
	private ResourceManager _resourceMgr = new ResourceManager(typeof(Strings));

	private Label _nameLabel;

	private TextBox _nameTextBox;

	private Container components;

	internal Control ObjectNameControl => _nameTextBox;

	public AlarmConfigurationWizardPage()
	{
		InitializeComponent();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationObjects.AlarmConfigurationWizardPage));
		this._nameLabel = new System.Windows.Forms.Label();
		this._nameTextBox = new System.Windows.Forms.TextBox();
		base.SuspendLayout();
		this._nameLabel.AccessibleDescription = null;
		this._nameLabel.AccessibleName = null;
		componentResourceManager.ApplyResources(this._nameLabel, "_nameLabel");
		this._nameLabel.Font = null;
		this._nameLabel.Name = "_nameLabel";
		this._nameTextBox.AccessibleDescription = null;
		this._nameTextBox.AccessibleName = null;
		componentResourceManager.ApplyResources(this._nameTextBox, "_nameTextBox");
		this._nameTextBox.BackgroundImage = null;
		this._nameTextBox.Font = null;
		this._nameTextBox.Name = "_nameTextBox";
		this._nameTextBox.ReadOnly = true;
		base.AccessibleDescription = null;
		base.AccessibleName = null;
		componentResourceManager.ApplyResources(this, "$this");
		this.BackgroundImage = null;
		base.Controls.Add(this._nameTextBox);
		base.Controls.Add(this._nameLabel);
		base.Name = "AlarmConfigurationWizardPage";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	public bool Validate(ref string stMessage, ref Control failedControl)
	{
		return true;
	}
}
