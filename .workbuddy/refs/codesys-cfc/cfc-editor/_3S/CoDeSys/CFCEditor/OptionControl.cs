using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

public class OptionControl : UserControl
{
	private bool _bAutoConnectTouched;

	private bool _bDisplayGridTouched;

	private bool _bPrepareValuesTouched;

	private bool _bShowBoxIconTouched;

	private LDictionary<TypeClass, Color> _types;

	private IContainer components;

	private CheckBox _enableAutoConnectCheckBox;

	private TabControl _tabControl;

	private TabPage tabPageGeneral;

	private TabPage tabPagePrint;

	private GroupBox groupBox1;

	private IconComboBox _fitMethodIconComboBox;

	private Label _fitMethodLabel;

	private Label _lbScale;

	private CustomNumericUpDown _numericScale;

	private CheckBox _preparedValueCheckBox;

	private FontDialog _fontDialog;

	private TabPage tabPageView;

	private Button _fontButton;

	private Label _fontLabel;

	private Button _btnEditLineColors;

	private CheckBox _displayGridPointsCheckBox;

	private CheckBox _showBoxIconCheckBox;

	public OptionControl()
	{
		InitializeComponent();
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_displayGridPointsCheckBox.CheckedChanged += _displayGridPointsCheckBox_CheckedChanged;
		switch (OptionsHelper.AutoConnect)
		{
		default:
			_enableAutoConnectCheckBox.Checked = true;
			break;
		case 2:
			_enableAutoConnectCheckBox.Checked = false;
			break;
		}
		_displayGridPointsCheckBox.Checked = OptionsHelper.DisplayGrid;
		_showBoxIconCheckBox.Checked = OptionsHelper.ShowBoxIcon;
		_preparedValueCheckBox.Checked = OptionsHelper.PrepareValuesOnline;
		_fitMethodIconComboBox.Items.Add(new IconComboBoxItem(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "PrintPoster"), ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PrintPoster.ico"), null));
		_fitMethodIconComboBox.Items.Add(new IconComboBoxItem(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "PrintPage"), ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PrintPage.ico"), null));
		_fitMethodIconComboBox.SelectedIndex = OptionsHelper.PrintFitMethod;
		_numericScale.Value = (decimal.TryParse(OptionsHelper.PrintScale.ToString(), out var result) ? ((int)Math.Round(result * 100m)) : 100);
		_numericScale.KeyDown += OnNumericScaleKeyDown;
		_fontButton.Font = CombineFont(OptionsHelper.Font, OptionsHelper.FontSize, FontStyle.Regular);
		_bAutoConnectTouched = false;
		_bDisplayGridTouched = false;
		_bPrepareValuesTouched = false;
		_bShowBoxIconTouched = false;
	}

	protected override void DestroyHandle()
	{
		_numericScale.KeyDown -= OnNumericScaleKeyDown;
		_displayGridPointsCheckBox.CheckedChanged -= _displayGridPointsCheckBox_CheckedChanged;
	}

	private void OnNumericScaleKeyDown(object sender, KeyEventArgs e)
	{
		e.SuppressKeyPress = true;
	}

	internal void Save()
	{
		if (_bAutoConnectTouched)
		{
			OptionsHelper.AutoConnect = (_enableAutoConnectCheckBox.Checked ? 1 : 2);
		}
		if (_bDisplayGridTouched)
		{
			OptionsHelper.DisplayGrid = _displayGridPointsCheckBox.Checked;
		}
		if (_bPrepareValuesTouched)
		{
			OptionsHelper.PrepareValuesOnline = _preparedValueCheckBox.Checked;
		}
		if (_bShowBoxIconTouched)
		{
			OptionsHelper.ShowBoxIcon = _showBoxIconCheckBox.Checked;
		}
		SaveColors();
		OptionsHelper.PrintFitMethod = _fitMethodIconComboBox.SelectedIndex;
		if (float.TryParse((_numericScale.Value / 100m).ToString(), out var result))
		{
			OptionsHelper.PrintScale = result;
		}
	}

	private void SaveColors()
	{
		if (_types != null)
		{
			OptionsHelper.LineColors = _types;
		}
	}

	private void _enableAutoConnectCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		_bAutoConnectTouched = true;
	}

	private void _displayGridPointsCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		_bDisplayGridTouched = true;
	}

	private void _preparedValueCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		_bPrepareValuesTouched = true;
	}

	private Font CombineFont(string stFontName, float fFontSize, FontStyle fontStyle)
	{
		return new Font(stFontName, fFontSize, fontStyle);
	}

	private void SplitFont(Font font, out string stFontName, out float fFontSize, out FontStyle fontStyle)
	{
		stFontName = font.Name;
		fFontSize = font.Size;
		fontStyle = font.Style;
	}

	private void _fontButton_Click(object sender, EventArgs e)
	{
		string stFontName = OptionsHelper.Font;
		float fFontSize = OptionsHelper.FontSize;
		FontStyle fontStyle = FontStyle.Regular;
		_fontDialog.Font = CombineFont(stFontName, fFontSize, fontStyle);
		if (_fontDialog.ShowDialog(this) == DialogResult.OK)
		{
			SplitFont(_fontDialog.Font, out stFontName, out fFontSize, out fontStyle);
			if (!_fontDialog.Font.FontFamily.IsStyleAvailable(FontStyle.Regular))
			{
				string text = string.Format(Strings.WrongFont, stFontName);
				((IEngine)APEnvironment.Engine).MessageService.Error(text);
			}
			else
			{
				OptionsHelper.Font = stFontName;
				OptionsHelper.FontSize = fFontSize;
				_fontButton.Font = CombineFont(stFontName, fFontSize, FontStyle.Regular);
			}
		}
	}

	private void _showBoxIconCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		_bShowBoxIconTouched = true;
	}

	private void _btnEditLineColors_Click(object sender, EventArgs e)
	{
		EditLineColorsDialog editLineColorsDialog = new EditLineColorsDialog();
		editLineColorsDialog.Initialize(OptionsHelper.LineColors);
		if (editLineColorsDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) == DialogResult.OK)
		{
			_types = editLineColorsDialog.GetDefinedColors();
			SaveColors();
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
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.OptionControl));
		this._enableAutoConnectCheckBox = new System.Windows.Forms.CheckBox();
		this._tabControl = new System.Windows.Forms.TabControl();
		this.tabPageGeneral = new System.Windows.Forms.TabPage();
		this._preparedValueCheckBox = new System.Windows.Forms.CheckBox();
		this.tabPageView = new System.Windows.Forms.TabPage();
		this._showBoxIconCheckBox = new System.Windows.Forms.CheckBox();
		this._fontButton = new System.Windows.Forms.Button();
		this._fontLabel = new System.Windows.Forms.Label();
		this._btnEditLineColors = new System.Windows.Forms.Button();
		this._displayGridPointsCheckBox = new System.Windows.Forms.CheckBox();
		this.tabPagePrint = new System.Windows.Forms.TabPage();
		this.groupBox1 = new System.Windows.Forms.GroupBox();
		this._numericScale = new _3S.CoDeSys.CFCEditor.CustomNumericUpDown();
		this._lbScale = new System.Windows.Forms.Label();
		this._fitMethodIconComboBox = new _3S.CoDeSys.Controls.Controls.IconComboBox();
		this._fitMethodLabel = new System.Windows.Forms.Label();
		this._fontDialog = new System.Windows.Forms.FontDialog();
		System.Windows.Forms.Label label = new System.Windows.Forms.Label();
		this._tabControl.SuspendLayout();
		this.tabPageGeneral.SuspendLayout();
		this.tabPageView.SuspendLayout();
		this.tabPagePrint.SuspendLayout();
		this.groupBox1.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._numericScale).BeginInit();
		base.SuspendLayout();
		resources.ApplyResources(label, "label1");
		label.Name = "label1";
		resources.ApplyResources(this._enableAutoConnectCheckBox, "_enableAutoConnectCheckBox");
		this._enableAutoConnectCheckBox.Name = "_enableAutoConnectCheckBox";
		this._enableAutoConnectCheckBox.UseVisualStyleBackColor = true;
		this._enableAutoConnectCheckBox.CheckedChanged += new System.EventHandler(_enableAutoConnectCheckBox_CheckedChanged);
		this._tabControl.Controls.Add(this.tabPageGeneral);
		this._tabControl.Controls.Add(this.tabPageView);
		this._tabControl.Controls.Add(this.tabPagePrint);
		resources.ApplyResources(this._tabControl, "_tabControl");
		this._tabControl.Name = "_tabControl";
		this._tabControl.SelectedIndex = 0;
		this.tabPageGeneral.Controls.Add(this._preparedValueCheckBox);
		this.tabPageGeneral.Controls.Add(label);
		this.tabPageGeneral.Controls.Add(this._enableAutoConnectCheckBox);
		resources.ApplyResources(this.tabPageGeneral, "tabPageGeneral");
		this.tabPageGeneral.Name = "tabPageGeneral";
		this.tabPageGeneral.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._preparedValueCheckBox, "_preparedValueCheckBox");
		this._preparedValueCheckBox.Name = "_preparedValueCheckBox";
		this._preparedValueCheckBox.UseVisualStyleBackColor = true;
		this._preparedValueCheckBox.CheckedChanged += new System.EventHandler(_preparedValueCheckBox_CheckedChanged);
		this.tabPageView.Controls.Add(this._showBoxIconCheckBox);
		this.tabPageView.Controls.Add(this._fontButton);
		this.tabPageView.Controls.Add(this._fontLabel);
		this.tabPageView.Controls.Add(this._btnEditLineColors);
		this.tabPageView.Controls.Add(this._displayGridPointsCheckBox);
		resources.ApplyResources(this.tabPageView, "tabPageView");
		this.tabPageView.Name = "tabPageView";
		this.tabPageView.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showBoxIconCheckBox, "_showBoxIconCheckBox");
		this._showBoxIconCheckBox.Name = "_showBoxIconCheckBox";
		this._showBoxIconCheckBox.UseVisualStyleBackColor = true;
		this._showBoxIconCheckBox.CheckedChanged += new System.EventHandler(_showBoxIconCheckBox_CheckedChanged);
		this._fontButton.BackColor = System.Drawing.Color.White;
		resources.ApplyResources(this._fontButton, "_fontButton");
		this._fontButton.ForeColor = System.Drawing.Color.Black;
		this._fontButton.Name = "_fontButton";
		this._fontButton.UseVisualStyleBackColor = false;
		this._fontButton.Click += new System.EventHandler(_fontButton_Click);
		resources.ApplyResources(this._fontLabel, "_fontLabel");
		this._fontLabel.Name = "_fontLabel";
		resources.ApplyResources(this._btnEditLineColors, "_btnEditLineColors");
		this._btnEditLineColors.Name = "_btnEditLineColors";
		this._btnEditLineColors.UseVisualStyleBackColor = true;
		this._btnEditLineColors.Click += new System.EventHandler(_btnEditLineColors_Click);
		resources.ApplyResources(this._displayGridPointsCheckBox, "_displayGridPointsCheckBox");
		this._displayGridPointsCheckBox.Name = "_displayGridPointsCheckBox";
		this._displayGridPointsCheckBox.UseVisualStyleBackColor = true;
		this.tabPagePrint.Controls.Add(this.groupBox1);
		resources.ApplyResources(this.tabPagePrint, "tabPagePrint");
		this.tabPagePrint.Name = "tabPagePrint";
		this.tabPagePrint.UseVisualStyleBackColor = true;
		this.groupBox1.Controls.Add(this._numericScale);
		this.groupBox1.Controls.Add(this._lbScale);
		this.groupBox1.Controls.Add(this._fitMethodIconComboBox);
		this.groupBox1.Controls.Add(this._fitMethodLabel);
		resources.ApplyResources(this.groupBox1, "groupBox1");
		this.groupBox1.Name = "groupBox1";
		this.groupBox1.TabStop = false;
		this._numericScale.AdditionalUnit = "%";
		this._numericScale.Increment = new decimal(new int[4] { 5, 0, 0, 0 });
		resources.ApplyResources(this._numericScale, "_numericScale");
		this._numericScale.Maximum = new decimal(new int[4] { 200, 0, 0, 0 });
		this._numericScale.Minimum = new decimal(new int[4] { 20, 0, 0, 0 });
		this._numericScale.Name = "_numericScale";
		this._numericScale.Value = new decimal(new int[4] { 100, 0, 0, 0 });
		resources.ApplyResources(this._lbScale, "_lbScale");
		this._lbScale.Name = "_lbScale";
		this._fitMethodIconComboBox.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawFixed;
		this._fitMethodIconComboBox.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._fitMethodIconComboBox.FormattingEnabled = true;
		resources.ApplyResources(this._fitMethodIconComboBox, "_fitMethodIconComboBox");
		this._fitMethodIconComboBox.Name = "_fitMethodIconComboBox";
		resources.ApplyResources(this._fitMethodLabel, "_fitMethodLabel");
		this._fitMethodLabel.Name = "_fitMethodLabel";
		this._fontDialog.ShowColor = true;
		this._fontDialog.ShowEffects = false;
		resources.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._tabControl);
		base.Name = "OptionControl";
		this._tabControl.ResumeLayout(false);
		this.tabPageGeneral.ResumeLayout(false);
		this.tabPageGeneral.PerformLayout();
		this.tabPageView.ResumeLayout(false);
		this.tabPageView.PerformLayout();
		this.tabPagePrint.ResumeLayout(false);
		this.groupBox1.ResumeLayout(false);
		this.groupBox1.PerformLayout();
		((System.ComponentModel.ISupportInitialize)this._numericScale).EndInit();
		base.ResumeLayout(false);
	}
}
