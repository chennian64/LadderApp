using System;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.NWLEditor;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.BasicNWLEditor;

public class GoToDialog : Form
{
	private int _nMaxNetworkNum = 1;

	private LDictionary<string, int> _networkLabels;

	private IContainer components;

	private Label _labelNetwork;

	private Button _btnOK;

	private Button _btnCancel;

	private ErrorProvider _errorProvider;

	private ComboBox _comboBoxNetworks;

	public string TargetNetwork => _comboBoxNetworks.Text;

	public GoToDialog(int nMaxNetworkNum, LDictionary<string, int> networkLabels)
	{
		_nMaxNetworkNum = nMaxNetworkNum;
		_networkLabels = networkLabels;
		LList<string> lList = new LList<string>(networkLabels.Keys);
		InitializeComponent();
		_labelNetwork.Text = string.Format(Strings.GoToNetworkNumberOrLabel, _nMaxNetworkNum);
		_comboBoxNetworks.Items.AddRange(lList.ToArray());
	}

	private void OnTextChanged(object sender, EventArgs e)
	{
		string text = null;
		int value = -1;
		if (!_networkLabels.TryGetValue(_comboBoxNetworks.Text, out value))
		{
			if (int.TryParse(_comboBoxNetworks.Text, out value))
			{
				if (value > _nMaxNetworkNum || value < 1)
				{
					text = string.Format(Strings.GoToNetwork_NetworkNumberOutOfRange, _nMaxNetworkNum);
				}
			}
			else
			{
				text = Strings.GoToNetwork_InvalidNetworkNumberOrLabel;
			}
		}
		if (text != null)
		{
			_errorProvider.SetError(_comboBoxNetworks, text);
			_btnOK.Enabled = false;
		}
		else
		{
			_errorProvider.SetError(_comboBoxNetworks, null);
			_btnOK.Enabled = true;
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
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.BasicNWLEditor.GoToDialog));
		this._labelNetwork = new System.Windows.Forms.Label();
		this._btnOK = new System.Windows.Forms.Button();
		this._btnCancel = new System.Windows.Forms.Button();
		this._errorProvider = new System.Windows.Forms.ErrorProvider(this.components);
		this._comboBoxNetworks = new System.Windows.Forms.ComboBox();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).BeginInit();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._labelNetwork, "_labelNetwork");
		this._labelNetwork.Name = "_labelNetwork";
		this._btnOK.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._btnOK, "_btnOK");
		this._btnOK.Name = "_btnOK";
		this._btnOK.UseVisualStyleBackColor = true;
		this._btnCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._btnCancel, "_btnCancel");
		this._btnCancel.Name = "_btnCancel";
		this._btnCancel.UseVisualStyleBackColor = true;
		this._errorProvider.BlinkStyle = System.Windows.Forms.ErrorBlinkStyle.NeverBlink;
		this._errorProvider.ContainerControl = this;
		this._comboBoxNetworks.AutoCompleteMode = System.Windows.Forms.AutoCompleteMode.SuggestAppend;
		this._comboBoxNetworks.AutoCompleteSource = System.Windows.Forms.AutoCompleteSource.ListItems;
		this._comboBoxNetworks.Cursor = System.Windows.Forms.Cursors.Arrow;
		this._comboBoxNetworks.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._comboBoxNetworks, "_comboBoxNetworks");
		this._comboBoxNetworks.Name = "_comboBoxNetworks";
		this._comboBoxNetworks.TextChanged += new System.EventHandler(OnTextChanged);
		base.AcceptButton = this._btnOK;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btnCancel;
		base.Controls.Add(this._comboBoxNetworks);
		base.Controls.Add(this._btnCancel);
		base.Controls.Add(this._btnOK);
		base.Controls.Add(this._labelNetwork);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "GoToDialog";
		base.SizeGripStyle = System.Windows.Forms.SizeGripStyle.Hide;
		((System.ComponentModel.ISupportInitialize)this._errorProvider).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
