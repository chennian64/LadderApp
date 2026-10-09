using System;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.ProjectInfoObject;

namespace _3S.CoDeSys.SFCObject;

public class BuildControl : UserControl
{
	private ErrorProvider _errorProvider;

	private GroupBox _groupBoxSFCLibrary;

	private TextBox _companyTextBox;

	private TextBox _titleTextBox;

	private Label _defaultNamespaceLabel;

	private TextBox _versionTextBox;

	private Label _versionLabel;

	private TextBox _defaultNamespaceTextBox;

	private Label _titleLabel;

	private Label _companyLabel;

	private GroupBox _groupBoxCodeGeneration;

	private bool _bDuringReload;

	private BuildOptionsProvider _provider;

	private CheckBox _checkBoxCalcActiveTransOnly;

	private IContainer components;

	public BuildOptionsProvider Provider
	{
		get
		{
			return _provider;
		}
		set
		{
			_provider = value;
		}
	}

	public BuildControl()
	{
		InitializeComponent();
	}

	public bool GetError(ref string stMessage, ref Control failedControl)
	{
		string error = _errorProvider.GetError(_versionTextBox);
		if (error != null && error.Length > 0)
		{
			stMessage = error;
			failedControl = _versionTextBox;
			return true;
		}
		return false;
	}

	public void Reload()
	{
		try
		{
			_bDuringReload = true;
			_titleTextBox.Text = _provider.LibTitle;
			_companyTextBox.Text = _provider.LibCompany;
			_versionTextBox.Text = _provider.LibVersion;
			_defaultNamespaceTextBox.Text = _provider.LibNamespace;
			_checkBoxCalcActiveTransOnly.Checked = _provider.CalcActiveTransOnly;
			if (Common.UseSimpleLibraryHandling)
			{
				_groupBoxSFCLibrary.Visible = false;
			}
		}
		finally
		{
			_bDuringReload = false;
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

	private void OnTextChanged(object sender, EventArgs e)
	{
		if (_bDuringReload)
		{
			return;
		}
		if (sender == _titleTextBox)
		{
			_provider.LibTitle = _titleTextBox.Text;
		}
		else if (sender == _companyTextBox)
		{
			_provider.LibCompany = _companyTextBox.Text;
		}
		else if (sender == _versionTextBox)
		{
			IVersion val = null;
			try
			{
				val = Common.StringToVersion(_versionTextBox.Text);
				_errorProvider.SetError(_versionTextBox, null);
			}
			catch (Exception ex)
			{
				_errorProvider.SetError(_versionTextBox, ex.Message);
				return;
			}
			_provider.LibVersion = ((object)val).ToString();
		}
		else if (sender == _defaultNamespaceTextBox)
		{
			_provider.LibNamespace = _defaultNamespaceTextBox.Text;
		}
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCObject.BuildControl));
		this._errorProvider = new System.Windows.Forms.ErrorProvider(this.components);
		this._groupBoxSFCLibrary = new System.Windows.Forms.GroupBox();
		this._companyTextBox = new System.Windows.Forms.TextBox();
		this._titleTextBox = new System.Windows.Forms.TextBox();
		this._defaultNamespaceLabel = new System.Windows.Forms.Label();
		this._versionTextBox = new System.Windows.Forms.TextBox();
		this._versionLabel = new System.Windows.Forms.Label();
		this._defaultNamespaceTextBox = new System.Windows.Forms.TextBox();
		this._titleLabel = new System.Windows.Forms.Label();
		this._companyLabel = new System.Windows.Forms.Label();
		this._groupBoxCodeGeneration = new System.Windows.Forms.GroupBox();
		this._checkBoxCalcActiveTransOnly = new System.Windows.Forms.CheckBox();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).BeginInit();
		this._groupBoxSFCLibrary.SuspendLayout();
		this._groupBoxCodeGeneration.SuspendLayout();
		base.SuspendLayout();
		this._errorProvider.ContainerControl = this;
		componentResourceManager.ApplyResources(this._groupBoxSFCLibrary, "_groupBoxSFCLibrary");
		this._groupBoxSFCLibrary.Controls.Add(this._companyTextBox);
		this._groupBoxSFCLibrary.Controls.Add(this._titleTextBox);
		this._groupBoxSFCLibrary.Controls.Add(this._defaultNamespaceLabel);
		this._groupBoxSFCLibrary.Controls.Add(this._versionTextBox);
		this._groupBoxSFCLibrary.Controls.Add(this._versionLabel);
		this._groupBoxSFCLibrary.Controls.Add(this._defaultNamespaceTextBox);
		this._groupBoxSFCLibrary.Controls.Add(this._titleLabel);
		this._groupBoxSFCLibrary.Controls.Add(this._companyLabel);
		this._groupBoxSFCLibrary.FlatStyle = System.Windows.Forms.FlatStyle.System;
		this._groupBoxSFCLibrary.Name = "_groupBoxSFCLibrary";
		this._groupBoxSFCLibrary.TabStop = false;
		componentResourceManager.ApplyResources(this._companyTextBox, "_companyTextBox");
		this._companyTextBox.Name = "_companyTextBox";
		this._companyTextBox.TextChanged += new System.EventHandler(OnTextChanged);
		componentResourceManager.ApplyResources(this._titleTextBox, "_titleTextBox");
		this._titleTextBox.Name = "_titleTextBox";
		this._titleTextBox.TextChanged += new System.EventHandler(OnTextChanged);
		this._defaultNamespaceLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		componentResourceManager.ApplyResources(this._defaultNamespaceLabel, "_defaultNamespaceLabel");
		this._defaultNamespaceLabel.Name = "_defaultNamespaceLabel";
		componentResourceManager.ApplyResources(this._versionTextBox, "_versionTextBox");
		this._versionTextBox.Name = "_versionTextBox";
		this._versionTextBox.TextChanged += new System.EventHandler(OnTextChanged);
		this._versionLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		componentResourceManager.ApplyResources(this._versionLabel, "_versionLabel");
		this._versionLabel.Name = "_versionLabel";
		componentResourceManager.ApplyResources(this._defaultNamespaceTextBox, "_defaultNamespaceTextBox");
		this._defaultNamespaceTextBox.Name = "_defaultNamespaceTextBox";
		this._defaultNamespaceTextBox.TextChanged += new System.EventHandler(OnTextChanged);
		this._titleLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		componentResourceManager.ApplyResources(this._titleLabel, "_titleLabel");
		this._titleLabel.Name = "_titleLabel";
		this._companyLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		componentResourceManager.ApplyResources(this._companyLabel, "_companyLabel");
		this._companyLabel.Name = "_companyLabel";
		componentResourceManager.ApplyResources(this._groupBoxCodeGeneration, "_groupBoxCodeGeneration");
		this._groupBoxCodeGeneration.Controls.Add(this._checkBoxCalcActiveTransOnly);
		this._groupBoxCodeGeneration.FlatStyle = System.Windows.Forms.FlatStyle.System;
		this._groupBoxCodeGeneration.Name = "_groupBoxCodeGeneration";
		this._groupBoxCodeGeneration.TabStop = false;
		componentResourceManager.ApplyResources(this._checkBoxCalcActiveTransOnly, "_checkBoxCalcActiveTransOnly");
		this._checkBoxCalcActiveTransOnly.Name = "_checkBoxCalcActiveTransOnly";
		this._checkBoxCalcActiveTransOnly.CheckedChanged += new System.EventHandler(OnCheckedChanged);
		base.Controls.Add(this._groupBoxCodeGeneration);
		base.Controls.Add(this._groupBoxSFCLibrary);
		base.Name = "BuildControl";
		componentResourceManager.ApplyResources(this, "$this");
		((System.ComponentModel.ISupportInitialize)this._errorProvider).EndInit();
		this._groupBoxSFCLibrary.ResumeLayout(false);
		this._groupBoxSFCLibrary.PerformLayout();
		this._groupBoxCodeGeneration.ResumeLayout(false);
		base.ResumeLayout(false);
	}

	private void OnCheckedChanged(object sender, EventArgs e)
	{
		if (!_bDuringReload && sender == _checkBoxCalcActiveTransOnly)
		{
			_provider.CalcActiveTransOnly = _checkBoxCalcActiveTransOnly.Checked;
		}
	}
}
