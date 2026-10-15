using System;
using System.ComponentModel;
using System.Diagnostics.CodeAnalysis;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

[SuppressMessage("AP.Patterns", "Pat002", Justification = "No F1 help available")]
public class LanguageModelDialog : Form
{
	private ICFCImplementationObject _implObj;

	private Label _declarationsLabel;

	private TextBox _declarationsTextBox;

	private Label _implementationLabel;

	private TextBox _implementationTextBox;

	private Button _closeButton;

	private CheckBox _structuredLanguageModelCheckBox;

	private Container components;

	public LanguageModelDialog()
	{
		InitializeComponent();
	}

	public void Initialize(ICFCImplementationObject implObj)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		_implObj = implObj;
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		UpdateContents();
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.LanguageModelDialog));
		this._declarationsLabel = new System.Windows.Forms.Label();
		this._declarationsTextBox = new System.Windows.Forms.TextBox();
		this._implementationLabel = new System.Windows.Forms.Label();
		this._implementationTextBox = new System.Windows.Forms.TextBox();
		this._closeButton = new System.Windows.Forms.Button();
		this._structuredLanguageModelCheckBox = new System.Windows.Forms.CheckBox();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._declarationsLabel, "_declarationsLabel");
		this._declarationsLabel.Name = "_declarationsLabel";
		componentResourceManager.ApplyResources(this._declarationsTextBox, "_declarationsTextBox");
		this._declarationsTextBox.Name = "_declarationsTextBox";
		this._declarationsTextBox.ReadOnly = true;
		componentResourceManager.ApplyResources(this._implementationLabel, "_implementationLabel");
		this._implementationLabel.Name = "_implementationLabel";
		componentResourceManager.ApplyResources(this._implementationTextBox, "_implementationTextBox");
		this._implementationTextBox.Name = "_implementationTextBox";
		this._implementationTextBox.ReadOnly = true;
		componentResourceManager.ApplyResources(this._closeButton, "_closeButton");
		this._closeButton.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		this._closeButton.Name = "_closeButton";
		componentResourceManager.ApplyResources(this._structuredLanguageModelCheckBox, "_structuredLanguageModelCheckBox");
		this._structuredLanguageModelCheckBox.Checked = true;
		this._structuredLanguageModelCheckBox.CheckState = System.Windows.Forms.CheckState.Checked;
		this._structuredLanguageModelCheckBox.Name = "_structuredLanguageModelCheckBox";
		this._structuredLanguageModelCheckBox.UseVisualStyleBackColor = true;
		this._structuredLanguageModelCheckBox.CheckedChanged += new System.EventHandler(_structuredLanguageModelCheckBox_CheckedChanged);
		componentResourceManager.ApplyResources(this, "$this");
		base.CancelButton = this._closeButton;
		base.Controls.Add(this._structuredLanguageModelCheckBox);
		base.Controls.Add(this._closeButton);
		base.Controls.Add(this._implementationTextBox);
		base.Controls.Add(this._implementationLabel);
		base.Controls.Add(this._declarationsTextBox);
		base.Controls.Add(this._declarationsLabel);
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "LanguageModelDialog";
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _structuredLanguageModelCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		UpdateContents();
	}

	private void UpdateContents()
	{
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		if (_structuredLanguageModelCheckBox.Checked)
		{
			if (_implObj is IStructuredLanguageModelSnippetProvider)
			{
				ILanguageModelBuilder val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateLanguageModelBuilder();
				Operator val2 = default(Operator);
				string text = default(string);
				ISequenceStatement structuredDeclarationSnippet = ((IStructuredLanguageModelSnippetProvider)_implObj).GetStructuredDeclarationSnippet(val, ref val2, ref text);
				if (structuredDeclarationSnippet != null)
				{
					_declarationsTextBox.Text = ((IExprement)structuredDeclarationSnippet).ToString();
				}
				else
				{
					_declarationsTextBox.Text = string.Empty;
				}
				ISequenceStatement structuredImplementationSnippet = ((IStructuredLanguageModelSnippetProvider)_implObj).GetStructuredImplementationSnippet(val);
				if (structuredImplementationSnippet != null)
				{
					_implementationTextBox.Text = ((IExprement)structuredImplementationSnippet).ToString();
				}
				else
				{
					_implementationTextBox.Text = string.Empty;
				}
			}
			else
			{
				_declarationsTextBox.Text = "Structured language model provision not supported.";
				_implementationTextBox.Text = string.Empty;
			}
		}
		else
		{
			_declarationsTextBox.Text = ((ILanguageModelSnippetProvider)_implObj).GetDeclarationSnippet();
			_implementationTextBox.Text = ((ILanguageModelSnippetProvider)_implObj).GetImplementationSnippet();
		}
	}
}
