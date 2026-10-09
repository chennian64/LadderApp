#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

public class AddEmbeddedActionDialog : Form
{
	private IContainer components;

	private Panel _panelPage;

	private Button _btnOK;

	private Button _btnCancel;

	public AddEmbeddedActionDialog()
	{
		InitializeComponent();
		Control value = new EmbeddedActionWizard();
		_panelPage.Controls.Add(value);
	}

	public string[] CreateBatchArguments()
	{
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(_panelPage.Controls.Count == 1);
		if (_panelPage.Controls[0] is EmbeddedActionWizard)
		{
			object[] customAttributes = ((object)(_panelPage.Controls[0] as EmbeddedActionWizard).ImplementationObjectFactory).GetType().GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false);
			if (customAttributes.Length == 0)
			{
				throw new ArgumentException("obj is no public type because there is no typeguid attribute", "obj");
			}
			return new string[1] { ((TypeGuidAttribute)customAttributes[0]).Guid.ToString() };
		}
		return null;
	}

	public void Initialize(string stDialogTitle)
	{
		if (stDialogTitle != null)
		{
			Text = stDialogTitle;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.AddEmbeddedActionDialog));
		this._panelPage = new System.Windows.Forms.Panel();
		this._btnOK = new System.Windows.Forms.Button();
		this._btnCancel = new System.Windows.Forms.Button();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._panelPage, "_panelPage");
		this._panelPage.Name = "_panelPage";
		this._btnOK.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._btnOK, "_btnOK");
		this._btnOK.Name = "_btnOK";
		this._btnOK.UseVisualStyleBackColor = true;
		this._btnCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._btnCancel, "_btnCancel");
		this._btnCancel.Name = "_btnCancel";
		this._btnCancel.UseVisualStyleBackColor = true;
		base.AcceptButton = this._btnOK;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btnCancel;
		base.Controls.Add(this._btnCancel);
		base.Controls.Add(this._btnOK);
		base.Controls.Add(this._panelPage);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "AddEmbeddedActionDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
	}
}
