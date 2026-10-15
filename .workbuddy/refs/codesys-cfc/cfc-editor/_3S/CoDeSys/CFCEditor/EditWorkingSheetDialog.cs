using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_working_sheet.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Edit_Working_Sheet.htm")]
public class EditWorkingSheetDialog : Form
{
	private int _nInitialWidth;

	private int _nInitialHeight;

	private Rectangle _boundingRectangle;

	private IContainer components;

	private RadioButton _implicitDimensionsRadioButton;

	private Label _heightLabel2;

	private Label _widthLabel2;

	private Label _heightLabel1;

	private Label _widthLabel1;

	private TextBox _heightTextBox;

	private TextBox _widthTextBox;

	private RadioButton _explicitDimensionsRadioButton;

	private CheckBox _moveCheckBox;

	private TextBox _yOffsetTextBox;

	private TextBox _xOffsetTextBox;

	private Label _yOffsetLabel1;

	private Label _xOffsetLabel1;

	private Label _yOffsetLabel2;

	private Label _xOffsetLabel2;

	private Button _cancelButton;

	private Button _okButton;

	internal bool ExplicitDimensions => _explicitDimensionsRadioButton.Checked;

	internal int CanvasWidth => int.Parse(_widthTextBox.Text);

	internal int CanvasHeight => int.Parse(_heightTextBox.Text);

	internal int XOffset
	{
		get
		{
			if (!_moveCheckBox.Checked)
			{
				return 0;
			}
			return int.Parse(_xOffsetTextBox.Text);
		}
	}

	internal int YOffset
	{
		get
		{
			if (!_moveCheckBox.Checked)
			{
				return 0;
			}
			return int.Parse(_yOffsetTextBox.Text);
		}
	}

	public EditWorkingSheetDialog()
	{
		InitializeComponent();
	}

	internal void Initialize(bool bExplicitDimensions, int nWidth, int nHeight, Rectangle boundingRectangle)
	{
		_nInitialWidth = nWidth;
		_nInitialHeight = nHeight;
		_explicitDimensionsRadioButton.Checked = bExplicitDimensions;
		_implicitDimensionsRadioButton.Checked = !bExplicitDimensions;
		_widthTextBox.Text = nWidth.ToString();
		_heightTextBox.Text = nHeight.ToString();
		_xOffsetTextBox.Text = "0";
		_yOffsetTextBox.Text = "0";
		_boundingRectangle = boundingRectangle;
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		UpdateControlStates();
	}

	private void UpdateControlStates()
	{
		_widthLabel1.Enabled = _explicitDimensionsRadioButton.Checked;
		_widthLabel2.Enabled = _explicitDimensionsRadioButton.Checked;
		_widthTextBox.Enabled = _explicitDimensionsRadioButton.Checked;
		_heightLabel1.Enabled = _explicitDimensionsRadioButton.Checked;
		_heightLabel2.Enabled = _explicitDimensionsRadioButton.Checked;
		_heightTextBox.Enabled = _explicitDimensionsRadioButton.Checked;
		_xOffsetLabel1.Enabled = _moveCheckBox.Checked;
		_xOffsetLabel2.Enabled = _moveCheckBox.Checked;
		_xOffsetTextBox.Enabled = _moveCheckBox.Checked;
		_yOffsetLabel1.Enabled = _moveCheckBox.Checked;
		_yOffsetLabel2.Enabled = _moveCheckBox.Checked;
		_yOffsetTextBox.Enabled = _moveCheckBox.Checked;
	}

	private void _explicitDimensionsRadioButton_CheckedChanged(object sender, EventArgs e)
	{
		UpdateControlStates();
	}

	private void _implicitDimensionsRadioButton_CheckedChanged(object sender, EventArgs e)
	{
		UpdateControlStates();
	}

	private void _moveCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		UpdateControlStates();
	}

	private void _okButton_Click(object sender, EventArgs e)
	{
		Rectangle rectangle = default(Rectangle);
		Rectangle boundingRectangle = _boundingRectangle;
		int result;
		if (_explicitDimensionsRadioButton.Checked)
		{
			if (!int.TryParse(_widthTextBox.Text, out result))
			{
				((IEngine)APEnvironment.Engine).MessageService.Error(Strings.InvalidWidth);
				_widthTextBox.Focus();
				base.DialogResult = DialogResult.None;
				return;
			}
			rectangle.Width = result;
			if (!int.TryParse(_heightTextBox.Text, out result))
			{
				((IEngine)APEnvironment.Engine).MessageService.Error(Strings.InvalidHeight);
				_heightTextBox.Focus();
				base.DialogResult = DialogResult.None;
				return;
			}
			rectangle.Height = result;
		}
		else
		{
			rectangle.Width = 65536;
			rectangle.Height = 65536;
		}
		if (_moveCheckBox.Checked)
		{
			if (!int.TryParse(_xOffsetTextBox.Text, out result))
			{
				((IEngine)APEnvironment.Engine).MessageService.Error(Strings.InvalidXOffset);
				_xOffsetTextBox.Focus();
				base.DialogResult = DialogResult.None;
				return;
			}
			boundingRectangle.Offset(result, 0);
			if (!int.TryParse(_yOffsetTextBox.Text, out result))
			{
				((IEngine)APEnvironment.Engine).MessageService.Error(Strings.InvalidYOffset);
				_yOffsetTextBox.Focus();
				base.DialogResult = DialogResult.None;
				return;
			}
			boundingRectangle.Offset(0, result);
		}
		if (rectangle.Width <= 0 || rectangle.Height <= 0 || rectangle.Width > 65536 || rectangle.Height > 65536)
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.SomeSettingsOutOfRange);
			base.DialogResult = DialogResult.None;
		}
		else if (boundingRectangle.X < int.MaxValue && boundingRectangle.Y < int.MaxValue && (boundingRectangle.X < 0 || boundingRectangle.Y < 0 || !rectangle.Contains(boundingRectangle)))
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.SomeSettingsOutOfRange);
			base.DialogResult = DialogResult.None;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.EditWorkingSheetDialog));
		this._implicitDimensionsRadioButton = new System.Windows.Forms.RadioButton();
		this._heightLabel2 = new System.Windows.Forms.Label();
		this._widthLabel2 = new System.Windows.Forms.Label();
		this._heightLabel1 = new System.Windows.Forms.Label();
		this._widthLabel1 = new System.Windows.Forms.Label();
		this._heightTextBox = new System.Windows.Forms.TextBox();
		this._widthTextBox = new System.Windows.Forms.TextBox();
		this._explicitDimensionsRadioButton = new System.Windows.Forms.RadioButton();
		this._yOffsetLabel1 = new System.Windows.Forms.Label();
		this._xOffsetLabel1 = new System.Windows.Forms.Label();
		this._yOffsetLabel2 = new System.Windows.Forms.Label();
		this._xOffsetLabel2 = new System.Windows.Forms.Label();
		this._yOffsetTextBox = new System.Windows.Forms.TextBox();
		this._xOffsetTextBox = new System.Windows.Forms.TextBox();
		this._moveCheckBox = new System.Windows.Forms.CheckBox();
		this._cancelButton = new System.Windows.Forms.Button();
		this._okButton = new System.Windows.Forms.Button();
		System.Windows.Forms.GroupBox groupBox = new System.Windows.Forms.GroupBox();
		System.Windows.Forms.GroupBox groupBox2 = new System.Windows.Forms.GroupBox();
		System.Windows.Forms.Label label = new System.Windows.Forms.Label();
		groupBox.SuspendLayout();
		groupBox2.SuspendLayout();
		base.SuspendLayout();
		groupBox.Controls.Add(label);
		groupBox.Controls.Add(this._implicitDimensionsRadioButton);
		groupBox.Controls.Add(this._heightLabel2);
		groupBox.Controls.Add(this._widthLabel2);
		groupBox.Controls.Add(this._heightLabel1);
		groupBox.Controls.Add(this._widthLabel1);
		groupBox.Controls.Add(this._heightTextBox);
		groupBox.Controls.Add(this._widthTextBox);
		groupBox.Controls.Add(this._explicitDimensionsRadioButton);
		componentResourceManager.ApplyResources(groupBox, "groupBox1");
		groupBox.Name = "groupBox1";
		groupBox.TabStop = false;
		componentResourceManager.ApplyResources(this._implicitDimensionsRadioButton, "_implicitDimensionsRadioButton");
		this._implicitDimensionsRadioButton.Name = "_implicitDimensionsRadioButton";
		this._implicitDimensionsRadioButton.TabStop = true;
		this._implicitDimensionsRadioButton.UseVisualStyleBackColor = true;
		this._implicitDimensionsRadioButton.CheckedChanged += new System.EventHandler(_implicitDimensionsRadioButton_CheckedChanged);
		componentResourceManager.ApplyResources(this._heightLabel2, "_heightLabel2");
		this._heightLabel2.Name = "_heightLabel2";
		componentResourceManager.ApplyResources(this._widthLabel2, "_widthLabel2");
		this._widthLabel2.Name = "_widthLabel2";
		componentResourceManager.ApplyResources(this._heightLabel1, "_heightLabel1");
		this._heightLabel1.Name = "_heightLabel1";
		componentResourceManager.ApplyResources(this._widthLabel1, "_widthLabel1");
		this._widthLabel1.Name = "_widthLabel1";
		componentResourceManager.ApplyResources(this._heightTextBox, "_heightTextBox");
		this._heightTextBox.Name = "_heightTextBox";
		componentResourceManager.ApplyResources(this._widthTextBox, "_widthTextBox");
		this._widthTextBox.Name = "_widthTextBox";
		componentResourceManager.ApplyResources(this._explicitDimensionsRadioButton, "_explicitDimensionsRadioButton");
		this._explicitDimensionsRadioButton.Name = "_explicitDimensionsRadioButton";
		this._explicitDimensionsRadioButton.TabStop = true;
		this._explicitDimensionsRadioButton.UseVisualStyleBackColor = true;
		this._explicitDimensionsRadioButton.CheckedChanged += new System.EventHandler(_explicitDimensionsRadioButton_CheckedChanged);
		groupBox2.Controls.Add(this._yOffsetLabel1);
		groupBox2.Controls.Add(this._xOffsetLabel1);
		groupBox2.Controls.Add(this._yOffsetLabel2);
		groupBox2.Controls.Add(this._xOffsetLabel2);
		groupBox2.Controls.Add(this._yOffsetTextBox);
		groupBox2.Controls.Add(this._xOffsetTextBox);
		groupBox2.Controls.Add(this._moveCheckBox);
		componentResourceManager.ApplyResources(groupBox2, "groupBox2");
		groupBox2.Name = "groupBox2";
		groupBox2.TabStop = false;
		componentResourceManager.ApplyResources(this._yOffsetLabel1, "_yOffsetLabel1");
		this._yOffsetLabel1.Name = "_yOffsetLabel1";
		componentResourceManager.ApplyResources(this._xOffsetLabel1, "_xOffsetLabel1");
		this._xOffsetLabel1.Name = "_xOffsetLabel1";
		componentResourceManager.ApplyResources(this._yOffsetLabel2, "_yOffsetLabel2");
		this._yOffsetLabel2.Name = "_yOffsetLabel2";
		componentResourceManager.ApplyResources(this._xOffsetLabel2, "_xOffsetLabel2");
		this._xOffsetLabel2.Name = "_xOffsetLabel2";
		componentResourceManager.ApplyResources(this._yOffsetTextBox, "_yOffsetTextBox");
		this._yOffsetTextBox.Name = "_yOffsetTextBox";
		componentResourceManager.ApplyResources(this._xOffsetTextBox, "_xOffsetTextBox");
		this._xOffsetTextBox.Name = "_xOffsetTextBox";
		componentResourceManager.ApplyResources(this._moveCheckBox, "_moveCheckBox");
		this._moveCheckBox.Name = "_moveCheckBox";
		this._moveCheckBox.UseVisualStyleBackColor = true;
		this._moveCheckBox.CheckedChanged += new System.EventHandler(_moveCheckBox_CheckedChanged);
		this._cancelButton.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._cancelButton, "_cancelButton");
		this._cancelButton.Name = "_cancelButton";
		this._cancelButton.UseVisualStyleBackColor = true;
		this._okButton.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._okButton, "_okButton");
		this._okButton.Name = "_okButton";
		this._okButton.UseVisualStyleBackColor = true;
		this._okButton.Click += new System.EventHandler(_okButton_Click);
		componentResourceManager.ApplyResources(label, "label1");
		label.Name = "label1";
		base.AcceptButton = this._okButton;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._cancelButton;
		base.Controls.Add(this._okButton);
		base.Controls.Add(this._cancelButton);
		base.Controls.Add(groupBox2);
		base.Controls.Add(groupBox);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "EditWorkingSheetDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		groupBox.ResumeLayout(false);
		groupBox.PerformLayout();
		groupBox2.ResumeLayout(false);
		groupBox2.PerformLayout();
		base.ResumeLayout(false);
	}
}
